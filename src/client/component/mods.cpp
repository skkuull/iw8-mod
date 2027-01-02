#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "fastfiles.hpp"
#include "filesystem.hpp"
#include "mods.hpp"
#include "scheduler.hpp"
#include "ui_scripting.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace mods
{
	namespace
	{
		utils::hook::detour db_link_xasset_entry_hook;

		const auto mods_folder = "mods/"s;
		const auto mod_zone = "mod";
		const auto mod_zone_flags = 0x8000000;
		const auto zone_not_loaded = 0xFFFF;

		game::DB_AssetEntry* find_stashed_entry(const game::DB_AssetEntry* entry, const game::XAssetHeader header)
		{
			for (auto index = entry->m_nextStashed; index; index = game::s_assetTable[index].m_nextStashed)
			{
				if (game::s_assetTable[index].m_header.data == header.data)
				{
					return &game::s_assetTable[index];
				}
			}

			return nullptr;
		}

		void swap_entries(game::DB_AssetEntry* new_entry, game::DB_AssetEntry* existing_entry)
		{
			auto* new_data = static_cast<char*>(new_entry->m_header.data);
			auto* existing_data = static_cast<char*>(existing_entry->m_header.data);
			std::swap_ranges(new_data, new_data + game::s_assetTypeSizes[new_entry->m_type], existing_data);

			std::swap(new_entry->m_zoneIndex, existing_entry->m_zoneIndex);

			const char different_flags = (new_entry->m_inuse ^ existing_entry->m_inuse) & game::DB_ASSET_ENTRY_OWNS_DATA;
			new_entry->m_inuse = new_entry->m_inuse ^ different_flags;
			existing_entry->m_inuse = existing_entry->m_inuse ^ different_flags;
		}

		game::DB_AssetEntry* db_link_xasset_entry_stub(const game::XAssetType type, game::XAssetHeader* header)
		{
			auto* entry = db_link_xasset_entry_hook.invoke<game::DB_AssetEntry*>(type, header);
			const auto zone_index = game::DB_Zones_GetCurrentZoneLoadIndex();
			if (!entry || entry->m_zoneIndex == zone_index || zone_index != game::DB_Zones_GetZoneIndexFromName(mod_zone)
				|| game::s_moveXAssetHandler[type])
			{
				return entry;
			}

			auto* new_entry = find_stashed_entry(entry, *header);
			if (new_entry && new_entry->m_zoneIndex == zone_index)
			{
				game::DB_AssetEntryTable_MakeFirstStashedEntry(game::s_assetTable, new_entry, entry);
				swap_entries(new_entry, entry);
				*header = entry->m_header;
			}

			return entry;
		}

		bool is_mod_zone_loaded()
		{
			return game::DB_Zones_GetZoneIndexFromName(mod_zone) != zone_not_loaded;
		}

		void unload_mod_zone()
		{
			if (!is_mod_zone_loaded())
			{
				return;
			}

			game::XZoneInfo info{};
			info.name = mod_zone;
			info.allocFlags = mod_zone_flags;
			game::DB_UnloadFastfiles(&info, 1, game::DB_UNLOADFASTFILE_MINIMAL_ARCHIVE);
		}

		void load_mod_zone()
		{
			if (!fastfiles::exists(mod_zone))
			{
				return;
			}

			game::XZoneInfo info{};
			info.name = mod_zone;
			info.allocFlags = mod_zone_flags;
			info.failureMode = 1;
			info.priority = 0xFFFF;
			game::DB_LoadXAssets(&info, 1, game::DB_LOADFASTFILE_SYNC_LOAD, false);
		}

		void close_menus()
		{
			for (auto i = 0; i < 2; ++i)
			{
				game::CL_Keys_RemoveCatcher(i, ~game::KEYCATCH_UI);
			}

			game::LUI_CoD_Shutdown();
		}

		void switch_mod(const std::string& mod)
		{
			const auto has_menus = *game::luaVM != 0;
			if (has_menus)
			{
				close_menus();
			}

			unload_mod_zone();
			game::Dvar_SetStringByName("fs_game", mod.data());
			filesystem::update_mod_path();
			load_mod_zone();

			if (has_menus)
			{
				game::LUI_CoD_Init(game::Com_FrontEnd_IsInFrontEnd(), false);
			}

			game::Com_Printf(0, "%s\n", mod.empty() ? "Mod unloaded" : utils::string::va("Mod loaded: %s", mod.data()));
		}

		int lua_get_list(const uintptr_t state)
		{
			ui_scripting::push_list(state, get_list());
			return 1;
		}

		int lua_get_current(const uintptr_t state)
		{
			game::lua_pushstring(state, get_current().data());
			return 1;
		}

		int lua_get_description(const uintptr_t state)
		{
			game::lua_pushstring(state, get_description(ui_scripting::get_string(state, 1)).data());
			return 1;
		}

		int lua_load(const uintptr_t state)
		{
			load(ui_scripting::get_string(state, 1));
			return 0;
		}

		void print_mods()
		{
			const auto current = get_current();
			for (const auto& mod : get_list())
			{
				console::info("%s%s\n", mod.data(), mod == current ? " (loaded)" : "");
			}
		}
	}

	std::string get_current()
	{
		const auto* fs_game = game::Dvar_FindVar("fs_game");
		return fs_game && fs_game->current.string ? fs_game->current.string : "";
	}

	bool is_valid(const std::string& mod)
	{
		if (!mod.starts_with(mods_folder) || mod.size() == mods_folder.size())
		{
			return false;
		}

		return std::all_of(mod.begin() + mods_folder.size(), mod.end(), [](const unsigned char c)
		{
			return std::isalnum(c) || c == '_' || c == '-' || c == ' ';
		});
	}

	bool is_mod_zone(const std::string& zone)
	{
		return zone == mod_zone;
	}

	unsigned int get_zone_flags()
	{
		return mod_zone_flags;
	}

	std::vector<std::string> get_list()
	{
		std::vector<std::string> mods{};
		std::error_code error{};
		for (const auto& entry : std::filesystem::directory_iterator(mods_folder, error))
		{
			const auto mod = mods_folder + entry.path().filename().string();
			if (is_valid(mod) && (utils::io::file_exists(mod + "/mod.ff") || utils::io::directory_exists(mod + "/ui_scripts")))
			{
				mods.emplace_back(mod);
			}
		}

		return mods;
	}

	std::string get_description(const std::string& mod)
	{
		return is_valid(mod) ? utils::io::read_file(mod + "/desc.txt") : "";
	}

	void load(const std::string& mod, const std::function<void()>& on_loaded)
	{
		scheduler::once([=]()
		{
			if (!game::Com_FrontEnd_IsInFrontEnd() || game::Com_GameStart_IsActive())
			{
				console::error("Leave the match before you change the mod.\n");
				return;
			}

			if (!mod.empty() && (!is_valid(mod) || !utils::io::directory_exists(mod)))
			{
				console::error("Mod \"%s\" doesn't exist.\n", mod.data());
				return;
			}

			switch_mod(mod);

			if (on_loaded)
			{
				scheduler::once(on_loaded, scheduler::pipeline::main);
			}
		}, scheduler::pipeline::main);
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			db_link_xasset_entry_hook.create(game::DB_LinkXAssetEntry, db_link_xasset_entry_stub);

			command::add("loadmod", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: loadmod mods/<name>\n");
					print_mods();
					return;
				}

				const auto name = params.join(1);
				load(name.starts_with(mods_folder) ? name : mods_folder + name);
			});

			ui_scripting::add_function("mods", "getlist", lua_get_list);
			ui_scripting::add_function("mods", "getcurrent", lua_get_current);
			ui_scripting::add_function("mods", "getdescription", lua_get_description);
			ui_scripting::add_function("mods", "load", lua_load);

			command::add("unloadmod", []()
			{
				load("");
			});
		}
	};
}

REGISTER_COMPONENT(mods::component)
