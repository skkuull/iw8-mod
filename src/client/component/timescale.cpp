#include <std_include.hpp>

#include "dvars.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>

namespace timescale
{
	namespace
	{
		utils::hook::detour com_set_slow_motion_hook;

		void com_init_dobj_stub()
		{
			utils::hook::invoke<void>(0x1412B61F0); // call original

			if (game::Com_GameMode_SupportsFeature(game::Com_GameMode_Feature::FEATURE_TIMESCALE, game::GameModeType::GAME_MODE_MP))
			{
				static auto* com_timescale = game::Dvar_FindVar("LNOTRKNRPS");
				game::Dvar_SetFloat(com_timescale, 1.0f);
			}
		}

		void com_set_slow_motion_stub(float startTimescale, float endTimescale, int deltaMsec)
		{
			com_set_slow_motion_hook.invoke<void>(startTimescale, endTimescale, deltaMsec);

			if (game::Com_GameMode_SupportsFeature(game::Com_GameMode_Feature::FEATURE_TIMESCALE, game::GameModeType::GAME_MODE_MP))
			{
				if (endTimescale == startTimescale)
				{
					static auto* com_timescale = game::Dvar_FindVar("LNOTRKNRPS");
					game::Dvar_SetFloat(com_timescale, endTimescale);
				}
			}
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			dvars::override::register_float("timescale", 1.0f, 0.1f, 1000.0f, game::DVAR_FLAG_CHEAT);
			dvars::override::register_float("com_timescale", 1.0f, 0.1f, 1000.0f, game::DVAR_FLAG_CHEAT | 0x40 | game::DVAR_FLAG_READ);

			// reset com_timeScale dvar in Com_Restart
			utils::hook::call(0x1412B33A1, com_init_dobj_stub);

			// set com_timeScale in Com_SetSlowMotion
			com_set_slow_motion_hook.create(game::Com_SetSlowMotion, com_set_slow_motion_stub);
		}
	};
}

REGISTER_COMPONENT(timescale::component)