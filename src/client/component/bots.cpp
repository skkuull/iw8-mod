#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"

#include "game/game.hpp"

namespace bots
{
	namespace
	{
		int get_max_clients()
		{
			return *reinterpret_cast<int*>(0x14EEB0CE0);
		}

		int get_connected_clients()
		{
			return *reinterpret_cast<int*>(0x14E195070);
		}

		bool can_add()
		{
			return game::SV_Loaded() && !game::Com_FrontEnd_IsInFrontEnd();
		}

		void add_bots(unsigned int num_bots)
		{
			const auto free_slots = get_max_clients() - get_connected_clients();
			if (free_slots <= 0)
			{
				return;
			}

			num_bots = std::min(num_bots, static_cast<unsigned int>(free_slots));

			std::vector<short*> ents{};
			for (auto i = 0u; i < num_bots; ++i)
			{
				auto* ent = game::SV_ClientMP_AddTestClient();
				if (!ent)
				{
					continue;
				}

				game::GScr_AddEntity(ent);
				game::SV_ClientMP_SpawnBotOrTestClient(ent);
				ents.push_back(ent);
			}

			// Give the bots a moment to connect before picking their class
			std::this_thread::sleep_for(100ms);

			for (auto* ent : ents)
			{
				auto* context = game::ScriptContext_Server();
				game::Scr_AddString(context, "class1");
				game::Scr_AddString(context, "class_select");
				game::GScr_Notify(ent, game::SL_GetString("loadout_class_selected"), 2);
			}
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			command::add("spawnBot", [](const command::params& params)
			{
				if (!can_add())
				{
					console::info("Bots can only be added while a match is running\n");
					return;
				}

				auto num_bots = 1u;
				if (params.size() == 2)
				{
					num_bots = static_cast<unsigned int>(std::max(0, atoi(params.get(1))));
				}

				add_bots(num_bots);
			});
		}
	};
}

REGISTER_COMPONENT(bots::component)
