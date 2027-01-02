#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "filesystem.hpp"
#include "ui_scripting.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace ui_scripting
{
	namespace
	{
		utils::hook::detour lui_load_lui_init_file_hook;

		std::unordered_set<std::string> preloaded_files;

		const auto lua_globals_index = -10002;

		const auto* enable_globals_script = R"(
			local globals = getmetatable(_G)
			if globals then
				globals.__newindex = nil
			end
		)";

		const auto* forget_module_script = R"(
			local name = ...
			package.preload[name] = nil
			package.loaded[name] = nil
		)";

		const auto* create_table_script = R"(
			local name = ...
			if rawget(_G, name) == nil then
				rawset(_G, name, {})
			end
		)";

		const auto scripts_folder = "ui_scripts/"s;
		const auto init_script = "__init__"s;

		struct script
		{
			std::string name;
			std::string path;
			std::string code;
		};

		struct binding
		{
			std::string table;
			std::string name;
			function callback;
		};

		using script_folder = std::vector<script>;

		std::vector<binding>& get_bindings()
		{
			static std::vector<binding> bindings{};
			return bindings;
		}

		void print_error(const uintptr_t state)
		{
			const auto* error = game::lua_tolstring(state, -1, nullptr);
			game::Com_Printf(0, "[LUI] script error: %s\n", error ? error : "unknown");
			game::lua_settop(state, -2);
		}

		bool load_chunk(const uintptr_t state, const std::string& code, const std::string& name)
		{
			if (game::luaL_loadbuffer(state, code.data(), code.size(), ("@" + name).data()) != 0)
			{
				print_error(state);
				return false;
			}

			return true;
		}

		void call_chunk(const uintptr_t state, const int argument_count)
		{
			if (game::LuaShared_PCall(state, argument_count, 0) != 0)
			{
				print_error(state);
			}
		}

		void run_script(const uintptr_t state, const std::string& code, const std::string& name)
		{
			if (load_chunk(state, code, name))
			{
				call_chunk(state, 0);
			}
		}

		void run_script_with_name(const uintptr_t state, const char* code, const std::string& chunk_name, const std::string& name)
		{
			if (load_chunk(state, code, chunk_name))
			{
				game::lua_pushstring(state, name.data());
				call_chunk(state, 1);
			}
		}

		void register_function(const uintptr_t state, const binding& function)
		{
			const auto top = game::lua_gettop(state);

			run_script_with_name(state, create_table_script, "create_table", function.table);
			game::lua_getfield(state, lua_globals_index, function.table.data());
			game::lua_pushcclosure(state, function.callback, 0);
			game::lua_setfield(state, -2, function.name.data());

			game::lua_settop(state, top);
		}

		void preload_module(const uintptr_t state, const script& module)
		{
			const auto top = game::lua_gettop(state);

			game::lua_getfield(state, lua_globals_index, "package");
			game::lua_getfield(state, -1, "preload");

			if (load_chunk(state, module.code, module.path))
			{
				game::lua_setfield(state, -2, module.name.data());
				preloaded_files.emplace(module.name + ".lua");
			}

			game::lua_settop(state, top);
		}

		script_folder read_script_folder(const std::string& folder)
		{
			script_folder scripts{};
			if (!utils::io::directory_exists(folder))
			{
				return scripts;
			}

			for (const auto& file : utils::io::list_files(folder))
			{
				const std::filesystem::path path = file;
				if (path.extension() == ".lua")
				{
					scripts.emplace_back(path.stem().string(), file, utils::io::read_file(file));
				}
			}

			return scripts;
		}

		std::string read_raw_file(const game::RawFile* file)
		{
			std::string data(file->len + 1, '\0');
			if (!game::DB_ReadRawFile(file->name, data.data(), static_cast<int>(data.size())))
			{
				return {};
			}

			data.resize(file->len);
			return data;
		}

		std::map<std::string, script_folder> read_zone_scripts()
		{
			std::map<std::string, script_folder> folders{};
			game::DB_EnumXAssets_FastFile(game::ASSET_TYPE_RAWFILE, [](const game::XAssetHeader header, void* data)
			{
				const std::filesystem::path path = header.rawfile->name;
				const auto name = path.generic_string();
				if (!name.starts_with(scripts_folder) || path.extension() != ".lua")
				{
					return;
				}

				const auto folder = utils::string::to_lower(path.parent_path().filename().string());
				auto& folders = *static_cast<std::map<std::string, script_folder>*>(data);
				folders[folder].emplace_back(path.stem().string(), name, read_raw_file(header.rawfile));
			}, &folders, false);

			return folders;
		}

		void load_script_folder(const uintptr_t state, const script_folder& scripts)
		{
			const auto init = std::ranges::find(scripts, init_script, &script::name);
			if (init == scripts.end())
			{
				return;
			}

			for (const auto& module : scripts)
			{
				if (module.name != init_script)
				{
					preload_module(state, module);
				}
			}

			run_script(state, init->code, init->path);

			for (const auto& module : scripts)
			{
				run_script_with_name(state, forget_module_script, "forget_module", module.name);
			}

			preloaded_files.clear();
		}

		void load_scripts()
		{
			const auto state = *game::luaVM;
			run_script(state, enable_globals_script, "enable_globals");

			for (const auto& function : get_bindings())
			{
				register_function(state, function);
			}

			auto folders = read_zone_scripts();
			for (const auto& folder : filesystem::list_files(scripts_folder, true))
			{
				const auto name = std::filesystem::path(folder).filename().string();
				folders[utils::string::to_lower(name)] = read_script_folder(folder);
			}

			for (const auto& entry : folders)
			{
				load_script_folder(state, entry.second);
			}
		}

		game::XAssetHeader find_lua_file_stub(const game::XAssetType type, const char* name, const int allow_create_default)
		{
			if (preloaded_files.contains(name))
			{
				return {};
			}

			return game::DB_FindXAssetHeader(type, name, allow_create_default);
		}

		void skip_zone_lookup_for_preloaded_files()
		{
			utils::hook::call(0x1419BAE8A, find_lua_file_stub);
		}

		bool lui_load_lui_init_file_stub()
		{
			if (!lui_load_lui_init_file_hook.invoke<bool>())
			{
				return false;
			}

			load_scripts();
			return true;
		}
	}

	void add_function(const std::string& table, const std::string& name, const function callback)
	{
		get_bindings().emplace_back(table, name, callback);
	}

	void push_list(const uintptr_t state, const std::vector<std::string>& values)
	{
		game::hks::lua_createtable(state, static_cast<int>(values.size()), 0);
		for (auto i = 0u; i < values.size(); ++i)
		{
			game::lua_pushinteger(state, i + 1);
			game::lua_pushstring(state, values[i].data());
			game::hks::lua_settable(state, -3);
		}
	}

	std::string get_string(const uintptr_t state, const int index)
	{
		const auto* value = game::lua_tolstring(state, index, nullptr);
		return value ? value : "";
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (!game::environment::is_dedi())
			{
				lui_load_lui_init_file_hook.create(game::LUI_LoadLUIInitFile, lui_load_lui_init_file_stub);
				skip_zone_lookup_for_preloaded_files();
			}
		}
	};
}

REGISTER_COMPONENT(ui_scripting::component)
