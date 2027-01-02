#include <std_include.hpp>

#include "console.hpp"
#include "command.hpp"
#include "fastfiles.hpp"
#include "filesystem.hpp"
#include "game/game.hpp"
#include "game/dvars.hpp"
#include "loadscreen.hpp"
#include "localized_strings.hpp"
#include "mods.hpp"
#include "optimization.hpp"
#include "loader/component_loader.hpp"

#include <version.hpp>
#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>
#include <utils/concurrency.hpp>
#include <utils/cryptography.hpp>

namespace fastfiles
{
	static utils::concurrency::container<std::string> current_fastfile;
	static utils::concurrency::container<std::optional<std::string>> current_usermap;

	std::string get_current_fastfile()
	{
		std::string fastfile_copy;
		current_fastfile.access([&](std::string& fastfile)
		{
			fastfile_copy = fastfile;
		});

		return fastfile_copy;
	}

	namespace
	{
		utils::hook::detour db_try_load_x_file_internal_hook;
		utils::hook::detour db_init_load_x_file_hook;
		utils::hook::detour sys_create_file_hook;
		utils::hook::detour com_game_mode_supports_map_hook;
		utils::hook::detour db_pending_zones_queue_zone_set_hook;
		utils::hook::detour db_zones_add_pending_zone_internal_hook;
		utils::hook::detour db_add_xasset_hook;
		utils::hook::detour db_find_xasset_header_hook;

		char last_zone_name[256]{};
		void* volatile last_asset_data = nullptr;
		volatile int last_asset_type = -1;
		volatile int pending_asset_type = -1;

		bool db_try_load_x_file_internal_stub(const char* const zone_name, const char* const parent_zone_name, const unsigned int zone_flags, const bool is_base_map, const bool process_pre_loaded_zone, const bool was_paused, const int failure_mode)
		{
			strncpy_s(last_zone_name, zone_name, _TRUNCATE);

			current_fastfile.access([&](std::string& fastfile)
			{
				fastfile = zone_name;
			});

			optimization::begin_zone_load(zone_name);
			const auto loaded = db_try_load_x_file_internal_hook.invoke<bool>(zone_name, parent_zone_name, zone_flags, is_base_map, process_pre_loaded_zone, was_paused, failure_mode);
			optimization::end_zone_load(zone_name);
			return loaded;
		}

		void db_init_load_x_file_stub(const char* name, std::uint64_t offset)
		{
			console::debug("Loading xfile %s\n", name);
			return db_init_load_x_file_hook.invoke<void>(name, offset);
		}

		bool find_usermap(const std::string& filename, std::string* real_path)
		{
			const auto find = [&](const std::string& mapname)
			{
				const std::string path = utils::string::va("usermaps\\%s\\%s", mapname.data(), filename.data());
				if (mapname.empty() || !utils::io::file_exists(path))
				{
					return false;
				}

				*real_path = path;
				return true;
			};

			const auto current = get_current_usermap();
			if (current && find(*current))
			{
				return true;
			}

			auto name = filename.substr(filename.find_last_of("\\/") + 1);
			name = name.substr(0, name.find_last_of('.'));

			const auto is_extra_zone = name.starts_with("techsets_") || name.starts_with("srv_") || name.starts_with("patch_") ||
				game::DB_IsLocalized(name.data()) || game::DB_IsTerritory(name.data());
			if (is_extra_zone)
			{
				name = name.substr(name.find('_') + 1);
			}

			while (!find(name))
			{
				const auto separator = name.find_last_of('_');
				if (separator == std::string::npos)
				{
					return false;
				}

				name.resize(separator);
			}

			return true;
		}

		bool find_mod_file(const std::string& filename, std::string* real_path)
		{
			static const auto* fs_basepath = game::Dvar_FindVar("fs_basepath");
			static const auto* fs_game = game::Dvar_FindVar("fs_game");

			const std::string dir = fs_basepath ? fs_basepath->current.string : "";
			const std::string mod_dir = fs_game ? fs_game->current.string : "";
			if (mod_dir.empty())
			{
				return false;
			}

			*real_path = utils::string::va("%s\\%s\\%s", dir.data(), mod_dir.data(), filename.data());
			return utils::io::file_exists(*real_path);
		}

		bool is_mod_file(const std::string& filename)
		{
			return filename == "mod.ff" || filename == "mod.sabs" || filename == "mod.sabl";
		}

		bool find_custom_file(const std::string& filename, const bool ignore_usermap, std::string* real_path)
		{
			if (is_mod_file(filename))
			{
				return find_mod_file(filename, real_path);
			}

			if (!ignore_usermap && find_usermap(filename, real_path))
			{
				return true;
			}

			return filesystem::find_file("zone\\" + filename, real_path);
		}

		bool is_stock_file(const game::Sys_Folder folder, const std::string& filename)
		{
			const auto tact_ready = *reinterpret_cast<void**>(0x145D33670) != nullptr;
			return tact_ready && game::TactVFS_FileExists(nullptr, folder, filename.data());
		}

		game::Sys_Folder get_zone_folder(const std::string& zone)
		{
			if (game::DB_IsLocalized(zone.data()))
			{
				return game::SF_ZONE_LOC;
			}

			return game::DB_IsTerritory(zone.data()) ? game::SF_ZONE_TERRITORY : game::SF_ZONE;
		}

		HANDLE sys_create_file_stub(const game::Sys_Folder folder, const char* base_filename, const unsigned int flags)
		{
			const auto result = sys_create_file_hook.invoke<HANDLE>(folder, base_filename, flags);
			if (result != INVALID_HANDLE_VALUE)
			{
				return result;
			}

			std::string real_path{};
			if (!find_custom_file(base_filename, false, &real_path))
			{
				return INVALID_HANDLE_VALUE;
			}

			console::debug("Loading custom file %s\n", real_path.data());
			return game::Sys_OpenFileReliable(real_path.data(), flags);
		}

		HANDLE tact_open_loose_file_stub(const game::Sys_Folder folder, const char* base_filename, const unsigned int flags)
		{
			// VFSFile::Read does plain blocking reads which fail on overlapped or unbuffered handles
			return game::Sys_CreateFile(folder, base_filename, flags & ~(game::SYS_FILE_OVERLAPPED | game::SYS_FILE_NO_BUFFERING));
		}

		bool com_game_mode_supports_map_stub(const char* name)
		{
			return com_game_mode_supports_map_hook.invoke<bool>(name) || fastfiles::usermap_exists(name);
		}

		void db_pending_zones_queue_zone_set_stub(const char* parent_name, const unsigned int zone_flags, const bool is_base_map, bool load_server_zone, const int failure_mode, const unsigned int priority)
		{
			if (loadscreen::is_preloaded(parent_name))
			{
				return;
			}

			console::info("Loading zone %s\n", parent_name);
			db_pending_zones_queue_zone_set_hook.invoke<void>(parent_name, zone_flags, is_base_map, load_server_zone, failure_mode, priority);

			const auto add_zone = [&](const char* name, const unsigned int flags)
			{
				if (fastfiles::exists(name))
				{
					console::info("Loading zone %s\n", name);
					db_pending_zones_queue_zone_set_hook.invoke<void>(name, flags, false, false, failure_mode, priority);
				}
			};

			if (parent_name == "code_post_gfx"s)
			{
				add_zone("iw8mod_code_post_gfx", zone_flags);

				for (const auto& zone : loadscreen::get_preload_zones())
				{
					add_zone(zone.data(), zone_flags);
				}
			}
			else if (parent_name == "global_mp"s || parent_name == "global_alt_mp"s)
			{
				add_zone("iw8mod_global_mp", zone_flags);
				add_zone("mod", mods::get_zone_flags());
			}
			else if (parent_name == "ui"s)
			{
				add_zone("iw8mod_ui_mp", zone_flags);
			}
		}

		void db_zones_add_pending_zone_internal_stub(const char* parent_name, const char* fast_file_name, const unsigned int zone_flags, const bool is_base_map, const int failure_mode, const unsigned int priority)
		{
			std::string real_path{};
			if (strcmp(parent_name, fast_file_name) != 0 &&
				find_custom_file(parent_name + ".ff"s, false, &real_path) &&
				!is_stock_file(game::SF_ZONE, parent_name + ".ff"s) &&
				!fastfiles::exists(fast_file_name))
			{
				return;
			}

#ifdef FF_DEBUG
			console::debug("Loading fastfile %s (%s)\n", parent_name, fast_file_name);
#endif
			return db_zones_add_pending_zone_internal_hook.invoke<void>(parent_name, fast_file_name, zone_flags, is_base_map, failure_mode, priority);
		}

		game::XAssetHeader db_add_xasset_stub(const game::XAssetType type, game::XAssetHeader* header_ptr)
		{
			const auto header = *header_ptr;

			if (type == game::ASSET_TYPE_STRINGTABLE)
			{
				loadscreen::add_map_table(get_current_fastfile(), header.stringTable);
			}

			pending_asset_type = type;
			const auto result = db_add_xasset_hook.invoke<game::XAssetHeader>(type, header_ptr);
			pending_asset_type = -1;

			last_asset_data = header.data;
			last_asset_type = type;

			return result;
		}

		void reallocate_asset_pools()
		{
			auto* pool_sizes = reinterpret_cast<int*>(0x1423FBBA0);

			const auto grow_pool = [&](const game::XAssetType type)
			{
				utils::hook::set<int>(&pool_sizes[type], pool_sizes[type] * 2);
			};

			grow_pool(game::ASSET_TYPE_LIGHT_DEF); 			// 32 -> 64
			grow_pool(game::ASSET_TYPE_WEAPON); 			// 550 -> 1100
			grow_pool(game::ASSET_TYPE_VFX); 				// 3072 > 6144
			grow_pool(game::ASSET_TYPE_IMPACT_FX); 			// 8 -> 16
			grow_pool(game::ASSET_TYPE_TRACER); 			// 64 -> 128
			grow_pool(game::ASSET_TYPE_NET_CONST_STRINGS); 	// 160 -> 320
			grow_pool(game::ASSET_TYPE_SCRIPTABLE); 		// 1024 -> 2048
			grow_pool(game::ASSET_TYPE_ANIM_PACKAGE); 		// 1024 -> 2048
			grow_pool(game::ASSET_TYPE_SFX_PACKAGE); 		// 512 -> 1024
		}

		game::XAssetHeader db_find_xasset_header_stub(game::XAssetType type, const char* name, const int allow_create_default)
		{
			auto result = db_find_xasset_header_hook.invoke<game::XAssetHeader>(type, name, allow_create_default);
			if (type != game::ASSET_TYPE_STRINGTABLE && result.data)
			{
				return result;
			}

			if (type == game::ASSET_TYPE_STRINGTABLE && result.data && loadscreen::is_map_table(name))
			{
				result.stringTable = loadscreen::get_map_table(result.stringTable);
			}

			if (!result.data && type != game::ASSET_TYPE_LOCALIZE_ENTRY)
			{
				console::error("Error: Could not find %s \"%s\"\n", game::g_assetNames[static_cast<unsigned int>(type)], name);
			}

			return result;
		}

		namespace zone_loading
		{
			bool check_missing_content_func(const char* zone_name)
			{
				if (game::DB_IsLocalized(zone_name) || game::DB_IsTerritory(zone_name))
				{
					console::warn("Tried to load missing language zone: %s\n", zone_name);
					return true;
				}

				return false;
			}

			utils::hook::detour db_is_patch_hook;
			bool db_is_patch_stub(const char* name)
			{
				if (db_is_patch_hook.invoke<bool>(name)) return true;
				if (check_missing_content_func(name)) return true;
				return false;
			}
		} using namespace zone_loading;
	}

	bool exists(const std::string& zone, const bool ignore_usermap)
	{
		const auto filename = zone + ".ff";

		std::string real_path{};
		return find_custom_file(filename, ignore_usermap, &real_path) || is_stock_file(get_zone_folder(zone), filename);
	}

	void set_usermap(const std::string& usermap)
	{
		current_usermap.access([&](std::optional<std::string>& current_usermap_)
		{
			current_usermap_ = usermap;
		});
	}

	void clear_usermap()
	{
		current_usermap.access([&](std::optional<std::string>& current_usermap_)
		{
			current_usermap_.reset();
		});
	}

	std::optional<std::string> get_current_usermap()
	{
		return current_usermap.access<std::optional<std::string>>([&](std::optional<std::string>& current_usermap_)
		{
			return current_usermap_;
		});
	}

	bool usermap_exists(const std::string& name)
	{
		return utils::io::file_exists(utils::string::va("usermaps\\%s\\%s.ff", name.data(), name.data())) && !is_stock_map(name);
	}

	bool is_stock_map(const std::string& name)
	{
		return fastfiles::exists(name, true);
	}

	std::vector<std::string> get_usermaps()
	{
		std::vector<std::string> usermaps{};
		std::error_code ec{};
		for (const auto& entry : std::filesystem::directory_iterator("usermaps", ec))
		{
			const auto name = entry.path().filename().string();
			if (entry.is_directory(ec) && usermap_exists(name))
			{
				usermaps.emplace_back(name);
			}
		}

		return usermaps;
	}

	bool copy_last_asset_name(char* name, const size_t size)
	{
		__try
		{
			game::XAssetHeader header{};
			header.data = last_asset_data;
			return header.data && strncpy_s(name, size, game::DB_GetXAssetHeaderName(header), _TRUNCATE) == 0;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}
	}

	std::string get_load_state()
	{
		const auto type_name = [](const int type)
		{
			return type >= 0 && type < game::ASSET_TYPE_COUNT ? game::g_assetNames[type] : "none";
		};

		char name[0x100]{};
		const auto has_name = copy_last_asset_name(name, sizeof(name));

		return utils::string::va("zone: %s, last asset: %s (%s), adding: %s",
			last_zone_name, has_name ? name : "", type_name(last_asset_type), type_name(pending_asset_type));
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			db_try_load_x_file_internal_hook.create(0x1411B0260, db_try_load_x_file_internal_stub);

			db_pending_zones_queue_zone_set_hook.create(0x140F64CE0, db_pending_zones_queue_zone_set_stub);
			db_zones_add_pending_zone_internal_hook.create(0x140F65870, db_zones_add_pending_zone_internal_stub);

			db_find_xasset_header_hook.create(game::DB_FindXAssetHeader, db_find_xasset_header_stub);
			db_add_xasset_hook.create(game::DB_AddXAsset, db_add_xasset_stub);

			// don't fatal on certain missing zones
			db_is_patch_hook.create(0x140F670F0, db_is_patch_stub);

			// allow loading of unsigned fastfiles
			utils::hook::set<uint8_t>(0x140D871F5, 0xEB);

			// add custom zone paths
			sys_create_file_hook.create(game::Sys_CreateFile, sys_create_file_stub);
			utils::hook::call(0x140D8A405, tact_open_loose_file_stub);

			// allow usermaps of every game mode
			com_game_mode_supports_map_hook.create(game::Com_GameMode_SupportsMap, com_game_mode_supports_map_stub);

			reallocate_asset_pools();
		}

		void post_unpack() override
		{
			command::add("tact_check", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: tact_check <zone>\n");
					return;
				}

				const std::string zone = params.get(1);
				const auto filename = zone + ".ff";

				std::string real_path{};
				if (is_stock_file(get_zone_folder(zone), filename))
				{
					console::info("[TACT] Found: %s\n", zone.data());
				}
				else if (find_custom_file(filename, false, &real_path))
				{
					console::info("[TACT] Not found: %s, using %s\n", zone.data(), real_path.data());
				}
				else
				{
					console::error("[TACT] Not found: %s\n", zone.data());
				}
			});

			command::add("loadzone", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: loadzone <zone>\n");
					return;
				}

				const char* name = params.get(1);

				if (!fastfiles::exists(name))
				{
					console::warn("loadzone: zone %s could not be found!\n", name);
					return;
				}

				game::XZoneInfo info{};
				info.name = name;
				info.allocFlags = game::DB_ZONE_PERMANENT;
				info.priority = 0xFFFF;

				game::DB_LoadXAssets(&info, 1, game::DB_LOAD_ASYNC, false);
			});

			command::add("listassetpool", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("listassetpool <poolnumber> [filter]: list all the assets in the specified pool\n");

					for (auto i = 0; i < game::XAssetType::ASSET_TYPE_COUNT; i++)
					{
						console::info("%d %s\n", i, game::g_assetNames[i]);
					}
					return;
				}

				const auto type = static_cast<game::XAssetType>(atoi(params.get(1)));

				if (type < 0 || type >= game::XAssetType::ASSET_TYPE_COUNT)
				{
					console::error("Invalid pool passed must be between [%d, %d]\n", 0, game::XAssetType::ASSET_TYPE_COUNT - 1);
					return;
				}

				console::info("Listing assets in pool %s\n", game::g_assetNames[type]);

				const std::string filter = params.get(2);
				game::DB_EnumXAssets(type, [type, filter](const game::XAssetHeader header)
				{
					const game::XAsset asset{ type, header };
					const auto* const asset_name = game::DB_GetXAssetHeaderName(asset.header);

					if (!filter.empty() && !utils::string::match_compare(filter, asset_name, false))
					{
						return;
					}

					console::info("%s\n", asset_name);
				});
			}, "<poolnumber> [filter]: list all the assets in the specified pool");
		}

		void pre_destroy() override
		{

		}
	};
}

REGISTER_COMPONENT(fastfiles::component)
