#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "party.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>

namespace bots
{
	namespace
	{
		utils::hook::detour scr_end_load_scripts_hook;

		unsigned int spawn_bots_handle = 0;

		bool can_add()
		{
			return game::SV_Loaded() && !game::Com_FrontEnd_IsInFrontEnd();
		}

		void scr_end_load_scripts_stub(game::scrContext_t* context)
		{
			if (context == game::ScriptContext_Server())
			{
				spawn_bots_handle = game::Scr_GetFunctionHandle(context, "20", 0xBB55);
			}

			scr_end_load_scripts_hook.invoke<void>(context);
		}

		void add_bots(const int num_bots)
		{
			if (!spawn_bots_handle)
			{
				console::error("This game mode has no bots\n");
				return;
			}

			auto* context = game::ScriptContext_Server();
			game::Scr_AddString(context, "autoassign");
			game::Scr_AddInt(context, num_bots);
			game::Scr_FreeThread(context, game::Scr_ExecThread(context, spawn_bots_handle, 2));
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			scr_end_load_scripts_hook.create(game::Scr_EndLoadScripts, scr_end_load_scripts_stub);

			command::add("spawnBot", [](const command::params& params)
			{
				if (!can_add())
				{
					console::info("Bots can only be added while a match is running\n");
					return;
				}

				const auto free_slots = static_cast<int>(*game::svs_numclients) - party::get_client_count();
				const auto num_bots = std::min(params.size() == 2 ? atoi(params.get(1)) : 1, free_slots);
				if (num_bots <= 0)
				{
					return;
				}

				scheduler::once([num_bots]()
				{
					if (can_add())
					{
						add_bots(num_bots);
					}
				}, scheduler::pipeline::server);
			});
		}
	};
}

REGISTER_COMPONENT(bots::component)
