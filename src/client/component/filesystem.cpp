#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "filesystem.hpp"

#include "auth.hpp"
#include "dvars.hpp"
#include "mods.hpp"
#include "optimization.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/properties.hpp>
#include "command.hpp"
#include "console.hpp"

namespace filesystem
{
	namespace
	{
		utils::hook::detour fs_startup_hook;
		utils::hook::detour fs_build_os_path_hook;

		// The first game instance keeps the data caches (main/*.dcache) locked, so a second
		// instance on the same PC uses its own copies (toc0-2.dcache, ...)
		std::wstring get_instance_cache_path(const wchar_t* name)
		{
			static const auto suffix = utils::string::convert(auth::get_player_suffix());
			if (suffix.empty() || !name)
			{
				return {};
			}

			const std::wstring path = name;
			static constexpr std::wstring_view extension = L".dcache";
			if (path.size() <= extension.size() || _wcsicmp(path.data() + path.size() - extension.size(), extension.data()))
			{
				return {};
			}

			auto instance_path = path.substr(0, path.size() - extension.size()) + suffix + std::wstring{ extension };
			if (GetFileAttributesW(instance_path.data()) == INVALID_FILE_ATTRIBUTES)
			{
				// start from the first instance's cache when it can be read, otherwise the game builds a new one
				CopyFileW(path.data(), instance_path.data(), TRUE);
			}

			return instance_path;
		}

		HANDLE WINAPI create_file_w_stub(const LPCWSTR name, const DWORD access, const DWORD sharing, const LPSECURITY_ATTRIBUTES attributes,
			const DWORD disposition, const DWORD flags, const HANDLE template_file)
		{
			const auto instance_path = get_instance_cache_path(name);
			const auto* target = instance_path.empty() ? name : instance_path.data();
			const auto filtered_flags = optimization::filter_create_file_w_flags(target, access, flags);
			const auto handle = CreateFileW(target, access, sharing, attributes, disposition, filtered_flags, template_file);
			optimization::track_file_open(handle, target, access, filtered_flags);
			return handle;
		}

		const char* sys_default_install_path_stub()
		{
			static auto current_path = std::filesystem::current_path().string();
			return current_path.data();
		}

		// Player files (config.cfg, the settings.*.iw8 profile, ...) live in <fs_homepath>/iw8-mod/players,
		// and in iw8-mod-2/players etc. for a second game instance on the same PC
		const std::string& get_players_folder()
		{
			static const auto folder = "iw8-mod"s + auth::get_player_suffix();
			return folder;
		}

		void fs_build_os_path_stub(const char* base, const char* game, const char* qpath, char* ospath)
		{
			if (!_stricmp(game, "players") && !std::string_view{ base }.ends_with("/" + get_players_folder()))
			{
				const auto path = get_players_folder() + "/" + game;
				fs_build_os_path_hook.invoke<void>(base, path.data(), qpath, ospath);
				return;
			}

			fs_build_os_path_hook.invoke<void>(base, game, qpath, ospath);
		}

		// FS_Startup adds <fs_homepath>/players as a search path without FS_BuildOSPath, so reads would
		// miss what the redirect above writes (settings reset and the EULA every launch). Point it at
		// the same folder, keeping the "players" name the game checks for.
		void fs_add_players_directory_stub(const char* path, const char* dir)
		{
			static std::string players_base{};
			players_base = path + "/"s + get_players_folder();
			utils::io::create_directory(players_base + "/" + dir);

			utils::hook::invoke<void>(0x1413D8A60, players_base.data(), dir); // FS_AddGameDirectory
		}
	}

	namespace
	{
		bool initialized = false;

		std::deque<std::filesystem::path>& get_search_paths_internal()
		{
			static std::deque<std::filesystem::path> search_paths{};
			return search_paths;
		}

		void fs_display_path()
		{
			console::info("Current language: %s\n", game::SEH_GetLanguageName(*reinterpret_cast<int*>(0x14E32E268))); // loc_language
			console::info("Current search paths:\n");

			for (auto& path : filesystem::get_search_paths())
			{
				console::info("%s\n", path.data());
			}
		}

		void fs_startup_stub(const char* name)
		{
			console::info("----- FS_Startup -----\n");

			initialized = true;

			filesystem::register_path(utils::properties::get_appdata_path() / "cdata"); // CLIENT_DATA_FOLDER
			filesystem::register_path(sys_default_install_path_stub() + "/"s + "iw8-mod"s);

			fs_startup_hook.invoke<void>(name);
			command::set_startup_variable("fs_game");
			filesystem::update_mod_path();

			fs_display_path();
			console::info("----------------------\n");
		}

		std::vector<std::filesystem::path> get_paths(const std::filesystem::path& path)
		{
			std::vector<std::filesystem::path> paths{};
			paths.push_back(path);
			return paths;
		}

		bool can_insert_path(const std::filesystem::path& path)
		{
			for (const auto& path_ : get_search_paths())
			{
				if (path_ == path)
				{
					return false;
				}
			}

			return true;
		}
	}

	std::string read_file(const std::string& path)
	{
		for (const auto& search_path : get_search_paths())
		{
			const auto path_ = search_path + "/" + path;
			if (utils::io::file_exists(path_))
			{
				return utils::io::read_file(path_);
			}
		}

		return {};
	}

	bool read_file(const std::string& path, std::string* data, std::string* real_path)
	{
		for (const auto& search_path : get_search_paths())
		{
			const auto path_ = search_path + "/" + path;
			if (utils::io::read_file(path_, data))
			{
				if (real_path != nullptr)
				{
					*real_path = path_;
				}

				return true;
			}
		}

		return false;
	}

	bool find_file(const std::string& path, std::string* real_path)
	{
		for (const auto& search_path : get_search_paths())
		{
			const auto path_ = search_path + "/" + path;
			if (utils::io::file_exists(path_))
			{
				*real_path = path_;
				return true;
			}
		}

		return false;
	}

	bool exists(const std::string& path)
	{
		for (const auto& search_path : get_search_paths())
		{
			const auto path_ = search_path + "/" + path;
			if (utils::io::file_exists(path_))
			{
				return true;
			}
		}

		return false;
	}

	std::vector<std::string> list_files(const std::string& dir, const bool override_by_priority)
	{
		std::vector<std::string> files{};
		std::unordered_set<std::string> seen{};

		for (const auto& search_path : get_search_paths())
		{
			const auto full_dir = search_path + "/" + dir;
			if (!utils::io::directory_exists(full_dir))
			{
				continue;
			}

			for (const auto& file : utils::io::list_files(full_dir))
			{
				const auto relative = utils::string::to_lower(std::filesystem::path(file).lexically_relative(full_dir).generic_string());
				if (override_by_priority && !seen.insert(relative).second)
				{
					continue;
				}

				files.push_back(file);
			}
		}

		return files;
	}

	void register_path(const std::filesystem::path& path)
	{
		if (!initialized)
		{
			return;
		}

		const auto paths = get_paths(path);
		for (const auto& path_ : paths)
		{
			if (can_insert_path(path_))
			{
				console::debug("[FS] Registering path '%s'\n", path_.generic_string().data());
				get_search_paths_internal().push_front(path_);
			}
		}
	}

	void unregister_path(const std::filesystem::path& path)
	{
		if (!initialized)
		{
			return;
		}

		const auto paths = get_paths(path);
		for (const auto& path_ : paths)
		{
			auto& search_paths = get_search_paths_internal();
			for (auto i = search_paths.begin(); i != search_paths.end();)
			{
				if (*i == path_)
				{
					console::debug("[FS] Unregistering path '%s'\n", path_.generic_string().data());
					i = search_paths.erase(i);
				}
				else
				{
					++i;
				}
			}
		}
	}

	void update_mod_path()
	{
		static std::filesystem::path mod_path{};
		if (!mod_path.empty())
		{
			unregister_path(mod_path);
			mod_path.clear();
		}

		const auto mod = mods::get_current();
		if (mods::is_valid(mod))
		{
			mod_path = sys_default_install_path_stub() + "/"s + mod;
			register_path(mod_path);
		}
	}

	std::vector<std::string> get_search_paths()
	{
		std::vector<std::string> paths{};

		for (const auto& path : get_search_paths_internal())
		{
			paths.push_back(path.generic_string());
		}

		if (game::fs_searchpaths.get())
		{
			for (auto i = game::fs_searchpaths.get()->next; i; i = i->next)
			{
				paths.push_back(utils::string::va("%s/%s", i->dir->path, i->dir->gamedir));
			}
		}

		std::sort(paths.begin(), paths.end());

		return paths;
	}

	std::vector<std::string> get_search_paths_rev()
	{
		std::vector<std::string> paths{};

		auto paths_oridinal = get_search_paths();
		for (auto i = paths_oridinal.rbegin(); i != paths_oridinal.rend(); ++i)
		{
			paths.push_back(*i);
		}

		return paths;
	}

	game::dvar_t* register_path_dvar_stub(const char* name, const char* value, unsigned int flags, const char* description)
	{
		return game::Dvar_RegisterString(name, value, game::DVAR_FLAG_NONE, description);
	}

	HANDLE WINAPI create_file_a(const LPCSTR name, const DWORD access, const DWORD sharing, const LPSECURITY_ATTRIBUTES attributes,
		const DWORD disposition, const DWORD flags, const HANDLE template_file)
	{
		const auto instance_path = name ? get_instance_cache_path(utils::string::convert(name).data()) : std::wstring{};
		if (!instance_path.empty())
		{
			return CreateFileW(instance_path.data(), access, sharing, attributes, disposition, flags, template_file);
		}

		return CreateFileA(name, access, sharing, attributes, disposition, flags, template_file);
	}

	class component final : public component_interface
	{
	public:
		void* load_import(const std::string& library, const std::string& function) override
		{
			if (!_stricmp(library.data(), "KERNEL32.dll"))
			{
				if (function == "CreateFileW") return create_file_w_stub;
			}

			return nullptr;
		}

		void post_unpack() override
		{
			utils::hook::call(0x1413DA72D, register_path_dvar_stub); // fs_basepath
			utils::hook::call(0x1413DA755, register_path_dvar_stub); // fs_basepath_output
			utils::hook::call(0x1413DA7A3, register_path_dvar_stub); // fs_game
			utils::hook::call(0x1413DA88F, register_path_dvar_stub); // fs_homepath

			fs_startup_hook.create(0x1413DAFC0, fs_startup_stub);
			fs_build_os_path_hook.create(0x1413D8B10, fs_build_os_path_stub);
			utils::hook::call(0x1413DB062, fs_add_players_directory_stub); // FS_Startup: players search path

			utils::hook::jump(0x1413F5340, sys_default_install_path_stub);

			// DW Starved
			utils::hook::set<uint8_t>(0x1414F2DC0, 0xEB);

			dvars::override::register_bool("online_auth_skip_auth", false, game::DVAR_FLAG_READ);
			dvars::override::register_bool("online_cloud_files_sync", false, game::DVAR_FLAG_READ);
			dvars::override::register_bool("online_cloud_reverse_sync", true, game::DVAR_FLAG_READ);
		}
	};
}

REGISTER_COMPONENT(filesystem::component)