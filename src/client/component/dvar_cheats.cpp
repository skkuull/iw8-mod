#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "console.hpp"
#include "scheduler.hpp"
#include "game/dvars.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>

namespace dvar_cheats
{
	namespace
	{
		utils::hook::detour dvar_set_variant_hook;

		// The game checks read only, write protected and (while config.cfg runs) cheat protected
		// dvars itself; after startup it lets anyone set cheat dvars, so tie those to sv_cheats
		bool dvar_flag_checks(const game::dvar_t* dvar, const game::DvarSetSource source)
		{
			// only check cheat/replicated values when the source is external
			if (source != game::DVAR_SOURCE_EXTERNAL)
			{
				return true;
			}

			const auto in_game = !game::Com_FrontEnd_IsInFrontEnd();
			const auto sv_running = game::SV_Loaded();

			if ((dvar->flags & game::DVAR_FLAG_REPLICATED) && in_game && !sv_running)
			{
				console::error("%s can only be changed by the server\n", dvars::dvar_get_name(dvar).data());
				return false;
			}

			if ((dvar->flags & game::DVAR_FLAG_CHEAT) && !game::cheats_ok())
			{
				console::error("%s is cheat protected\n", dvars::dvar_get_name(dvar).data());
				return false;
			}

			return true;
		}

		void dvar_set_variant_stub(game::dvar_t* dvar, game::DvarValue* value, const game::DvarSetSource source)
		{
			if (dvar && !dvar_flag_checks(dvar, source))
			{
				return;
			}

			dvar_set_variant_hook.invoke<void>(dvar, value, source);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			dvar_set_variant_hook.create(0x1413E9D80, dvar_set_variant_stub); // Dvar_SetVariant

			// IW8 has no sv_cheats dvar; "set sv_cheats" would make a string dvar that always reads as enabled
			scheduler::once([]
			{
				game::Dvar_RegisterBool("sv_cheats", false, game::DVAR_FLAG_REPLICATED, "Allow cheat commands and dvars on this server");
			}, scheduler::pipeline::main);
		}
	};
}

REGISTER_COMPONENT(dvar_cheats::component)
