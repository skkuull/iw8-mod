#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "party.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

namespace bots
{
	namespace
	{
		bool can_add()
		{
			return game::SV_Loaded() && !game::Com_FrontEnd_IsInFrontEnd();
		}

		void select_class(short* ent)
		{
			auto* context = game::ScriptContext_Server();
			game::Scr_AddString(context, "class1");
			game::Scr_AddString(context, "class_select");
			game::GScr_Notify(ent, game::SL_GetString("loadout_class_selected"), 2);
		}

		void add_bots(unsigned int num_bots)
		{
			const auto free_slots = static_cast<int>(*game::svs_numclients) - party::get_client_count();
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

			scheduler::once([ents]()
			{
				for (auto* ent : ents)
				{
					select_class(ent);
				}
			}, scheduler::pipeline::server, 100ms);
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

				game::SV_WaitServer();
				add_bots(num_bots);
			});
		}
	};
}

REGISTER_COMPONENT(bots::component)
