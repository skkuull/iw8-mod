#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"
#include "game/demonware/progression.hpp"

#include "command.hpp"
#include "console.hpp"
#include "scheduler.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace stats
{
	namespace
	{
		// every unlock is an item in the player's loot inventory, see loot/loot_master.csv for the id ranges
		struct inventory_item
		{
			int id;
			int quantity;
		};

		utils::hook::detour get_inventory_item_hook;
		utils::hook::detour lua_is_owned_hook;

		game::dvar_t* cg_unlockall_items = nullptr;
		game::dvar_t* cg_unlockall_loot = nullptr;

		bool is_enabled(const game::dvar_t* dvar)
		{
			return dvar && dvar->current.enabled;
		}

		// weapons, attachments, equipment, perks, killstreaks, field upgrades and features (create a class...)
		bool is_progression_item(const int id)
		{
			return (id >= 0 && id < 20000)
				|| (id >= 50000 && id < 80000)
				|| (id >= 280000 && id < 290000)
				|| (id >= 350000 && id < 360000)
				|| (id >= 1000000 && id < 2000000);
		}

		// cosmetics: operators, skins, charms, reticles, cards, emblems, sprays, gestures, executions, camos...
		bool is_cosmetic_item(const int id)
		{
			return (id >= 20000 && id < 50000)
				|| (id >= 80000 && id < 100000)
				|| (id >= 170000 && id < 200000)
				|| (id >= 210000 && id < 280000)
				|| (id >= 290000 && id < 320000)
				|| (id >= 330000 && id < 340000)
				|| (id >= 470000 && id < 490000)
				|| (id >= 2000000 && id < 3000000);
		}

		// consumables, loot crates, bundles, battle passes and licences are never faked
		bool is_unlocked(const int id)
		{
			return (is_enabled(cg_unlockall_items) && is_progression_item(id))
				|| (is_enabled(cg_unlockall_loot) && is_cosmetic_item(id));
		}

		// Online_Loot::GetInventoryItem, used by the game code
		inventory_item* get_inventory_item_stub(void* loot, const int controller, const int id)
		{
			auto* item = get_inventory_item_hook.invoke<inventory_item*>(loot, controller, id);
			if (item || !is_unlocked(id))
			{
				return item;
			}

			static thread_local inventory_item unlocked{};
			unlocked = { id, 1 };
			return &unlocked;
		}

		// Loot.IsOwned( controller, id ), used by the menus
		int lua_is_owned_stub(const uintptr_t state)
		{
			if (is_unlocked(static_cast<int>(game::hks::lua_tointeger(state, 2))))
			{
				game::hks::lua_pushnumber(state, 1);
				return 1;
			}

			return lua_is_owned_hook.invoke<int>(state);
		}

		constexpr auto max_rank = 55;
		constexpr auto max_officer_rank = 100;

		// the value in a column of the row whose first column is key, or nothing
		std::optional<uint64_t> lookup(const std::string& file, const int key, const int column)
		{
			auto* table = game::DB_FindXAssetHeader(game::ASSET_TYPE_STRINGTABLE, file.data(), false).stringTable;
			if (!table)
			{
				return {};
			}

			const auto key_text = std::to_string(key);
			for (auto row = 0; row < table->rowCount; ++row)
			{
				if (key_text == game::StringTable_GetColumnValueForRow(table, row, 0))
				{
					return std::strtoull(game::StringTable_GetColumnValueForRow(table, row, column), nullptr, 10);
				}
			}

			return {};
		}

		// OnlineChallengesManager::FetchProgressionState, so the menus show the new rank right away
		void refresh_progression()
		{
			scheduler::once([]()
			{
				utils::hook::invoke<void>(0x140F33B70, 0x14411F850, 0, "");
			}, scheduler::pipeline::main);
		}

		// rank is 1 to 55, the military rank; officer ranks come after the last one
		void set_rank(const int rank)
		{
			const auto xp = lookup("mp/ranktable.csv", rank - 1, 2); // minXp
			if (!xp)
			{
				console::error("could not read the rank table\n");
				return;
			}

			demonware::progression::set({ *xp, static_cast<uint64_t>(rank - 1), 0, 0 });
			refresh_progression();
			console::info("rank set to %d\n", rank);
		}

		// officer rank is 0 to 100 for the current season, on top of the max military rank
		void set_officer_rank(const int officer_rank)
		{
			if (!officer_rank)
			{
				set_rank(max_rank);
				return;
			}

			const auto* season = game::Dvar_FindVar("LRTSSKLKPK"); // current_season
			const auto season_table = utils::string::va("mp/progression/elder%d_progression.csv", season ? season->current.integer : 0);

			const auto xp = lookup("mp/ranktable.csv", max_rank - 1, 7); // maxXp
			const auto season_xp = lookup(season_table, officer_rank, 1); // minXp
			if (!xp || !season_xp)
			{
				console::error("could not read the rank tables\n");
				return;
			}

			// any season xp makes the game count officer ranks
			demonware::progression::set({ *xp, max_rank - 1, std::max<uint64_t>(*season_xp, 1), static_cast<uint64_t>(officer_rank - 1) });
			refresh_progression();
			console::info("officer rank set to %d\n", officer_rank);
		}

		void set_unlock_all(const bool enabled)
		{
			if (!cg_unlockall_items || !cg_unlockall_loot)
			{
				return;
			}

			game::Dvar_SetBool(cg_unlockall_items, enabled);
			game::Dvar_SetBool(cg_unlockall_loot, enabled);
			console::info("unlock all %s\n", enabled ? "enabled" : "disabled");
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			get_inventory_item_hook.create(0x141B3C230, get_inventory_item_stub);
			lua_is_owned_hook.create(0x141B39ED0, lua_is_owned_stub);

			scheduler::once([]()
			{
				// dedicated servers have no inventory, so they never lock anything
				const auto value = game::environment::is_dedi();
				const auto flags = value ? game::DVAR_FLAG_READ : game::DVAR_FLAG_SAVED;

				cg_unlockall_items = game::Dvar_RegisterBool("cg_unlockall_items", value, flags,
					"Whether weapons, attachments, perks and other progression items should be locked based on the player's stats or always unlocked.");
				cg_unlockall_loot = game::Dvar_RegisterBool("cg_unlockall_loot", value, flags,
					"Whether cosmetic loot should be locked based on the player's stats or always unlocked.");
			}, scheduler::pipeline::renderer);

			if (game::environment::is_dedi())
			{
				return;
			}

			command::add("unlockall", []()
			{
				set_unlock_all(true);
			});

			command::add("lockall", []()
			{
				set_unlock_all(false);
			});

			command::add("setrank", [](const command::params& params)
			{
				const auto rank = params.size() > 1 ? std::atoi(params.get(1)) : 0;
				if (rank < 1 || rank > max_rank)
				{
					console::info("usage: setrank <1-%d>\n", max_rank);
					return;
				}

				set_rank(rank);
			});

			command::add("setofficerrank", [](const command::params& params)
			{
				const auto rank = params.size() > 1 ? std::atoi(params.get(1)) : -1;
				if (rank < 0 || rank > max_officer_rank)
				{
					console::info("usage: setofficerrank <0-%d>\n", max_officer_rank);
					return;
				}

				set_officer_rank(rank);
			});
		}
	};
}

REGISTER_COMPONENT(stats::component)
