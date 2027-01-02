#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "filesystem.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/io.hpp>

namespace ui_scripting
{
	namespace
	{
		utils::hook::detour lui_load_lui_init_file_hook;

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

		using modules = std::vector<std::pair<std::string, std::string>>;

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

		void preload_module(const uintptr_t state, const std::string& name, const std::string& path)
		{
			const auto top = game::lua_gettop(state);

			game::lua_getfield(state, lua_globals_index, "package");
			game::lua_getfield(state, -1, "preload");

			if (load_chunk(state, utils::io::read_file(path), path))
			{
				game::lua_setfield(state, -2, name.data());
			}

			game::lua_settop(state, top);
		}

		void forget_module(const uintptr_t state, const std::string& name)
		{
			if (load_chunk(state, forget_module_script, "forget_module"))
			{
				game::lua_pushstring(state, name.data());
				call_chunk(state, 1);
			}
		}

		modules get_modules(const std::string& folder)
		{
			modules result;
			for (const auto& file : utils::io::list_files(folder))
			{
				const std::filesystem::path path = file;
				if (path.extension() == ".lua" && path.stem() != "__init__")
				{
					result.emplace_back(path.stem().string(), file);
				}
			}

			return result;
		}

		void load_script_folder(const uintptr_t state, const std::string& folder)
		{
			const auto init_file = folder + "/__init__.lua";
			if (!utils::io::file_exists(init_file))
			{
				return;
			}

			const auto folder_modules = get_modules(folder);
			for (const auto& [name, path] : folder_modules)
			{
				preload_module(state, name, path);
			}

			run_script(state, utils::io::read_file(init_file), init_file);

			for (const auto& [name, path] : folder_modules)
			{
				forget_module(state, name);
			}
		}

		void load_scripts()
		{
			const auto state = *game::luaVM;
			run_script(state, enable_globals_script, "enable_globals");

			for (const auto& folder : filesystem::list_files("ui_scripts", true))
			{
				load_script_folder(state, folder);
			}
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

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (!game::environment::is_dedi())
			{
				lui_load_lui_init_file_hook.create(game::LUI_LoadLUIInitFile, lui_load_lui_init_file_stub);
			}
		}
	};
}

REGISTER_COMPONENT(ui_scripting::component)
