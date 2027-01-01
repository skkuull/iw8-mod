#include <std_include.hpp>

#include "xuid.hpp"
#include "console.hpp"
#include "command.hpp"
#include "fastfiles.hpp"
#include "game/game.hpp"
#include "game/dvars.hpp"
#include "localized_strings.hpp"
#include "loader/component_loader.hpp"

#include <version.hpp>
#include <utils/hook.hpp>
#include <utils/string.hpp>
#include <utils/concurrency.hpp>
#include <utils/cryptography.hpp>

namespace fastfiles
{
	static utils::concurrency::container<std::string> current_fastfile;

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
		void db_try_load_x_file_internal_stub(const char* const zone_name, const char* const parent_zone_name, const unsigned int zone_flags, const bool is_base_map, const bool process_pre_loaded_zone, const bool was_paused, const int failure_mode)
		{
			current_fastfile.access([&](std::string& fastfile)
			{
				fastfile = zone_name;
			});

			return db_try_load_x_file_internal_hook.invoke<void>(zone_name, parent_zone_name, zone_flags, is_base_map, process_pre_loaded_zone, was_paused, failure_mode);
		}

		utils::hook::detour db_init_load_x_file_hook;
		void db_init_load_x_file_stub(const char* name, std::uint64_t offset)
		{
			console::debug("Loading xfile %s\n", name);
			return db_init_load_x_file_hook.invoke<void>(name, offset);
		}

		utils::hook::detour db_pending_zones_queue_zone_set_hook;
		void db_pending_zones_queue_zone_set_stub(const char* parent_name, const unsigned int zone_flags, const bool is_base_map, bool load_server_zone, const int failure_mode, const unsigned int priority)
		{
			console::info("Loading zone %s\n", parent_name);
			return db_pending_zones_queue_zone_set_hook.invoke<void>(parent_name, zone_flags, is_base_map, load_server_zone, failure_mode, priority);
		}

		utils::hook::detour db_zones_add_pending_zone_internal_hook;
		void db_zones_add_pending_zone_internal_stub(const char* parent_name, const char* fast_file_name, const unsigned int zone_flags, const bool is_base_map, const int failure_mode, const unsigned int priority)
		{
			console::debug("Loading fastfile %s (%s)\n", parent_name, fast_file_name);
			return db_zones_add_pending_zone_internal_hook.invoke<void>(parent_name, fast_file_name, zone_flags, is_base_map, failure_mode, priority);
		}

		utils::hook::detour db_find_xasset_header_hook;
		game::XAssetHeader db_find_xasset_header_stub(game::XAssetType type, const char* name, const int allow_create_default)
		{
			auto result = db_find_xasset_header_hook.invoke<game::XAssetHeader>(type, name, allow_create_default);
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
				const char* lang_code = game::SEH_GetCurrentLanguageCode();
				char buffer[0x100]{ 0 };
				const auto len = sprintf_s(buffer, "%s_", lang_code);

				if (!strncmp(zone_name, buffer, len))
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

		void exists_remastered(const std::string& zone)
		{
			const auto is_localized = game::DB_IsLocalized(zone.data());
			const auto handle = game::TACT_IsFileExists((is_localized ? game::SF_ZONE_LOC : game::SF_ZONE), utils::string::va("%s.ff", zone.data()), 0);

			if (handle == INVALID_HANDLE_VALUE)
			{
				console::error("[TACT] Cannot Found: %s\n", zone.data());
			}
			else
			{
				console::debug("[TACT] Found: %s\n", zone.data());
				CloseHandle(handle);
			}

			return;
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			// Patch to get current fastfile
			db_try_load_x_file_internal_hook.create(0x1411B0260, db_try_load_x_file_internal_stub);

			// Patch to print the zones
			db_pending_zones_queue_zone_set_hook.create(0x140F64CE0, db_pending_zones_queue_zone_set_stub);
#ifdef FF_DEBUG
			db_zones_add_pending_zone_internal_hook.create(0x140F65870, db_zones_add_pending_zone_internal_stub);
#endif
			// Patch to print errors
			db_find_xasset_header_hook.create(game::DB_FindXAssetHeader, db_find_xasset_header_stub);

			// Don't fatal on certain missing zones
			db_is_patch_hook.create(0x140F670F0, db_is_patch_stub);
		}

		void post_unpack() override
		{
			command::add("tact_check", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					printf("tact_check <zone> : check if zone exists");
				}

				auto zone_name = params.get(1);

				exists_remastered(zone_name);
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
