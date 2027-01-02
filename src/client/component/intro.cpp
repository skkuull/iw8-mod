#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "optimization.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/flags.hpp>

namespace intro
{
	namespace
	{
		game::dvar_t* get_intro_dvar()
		{
			static auto* dvar = game::Dvar_RegisterBool("intro", false, game::DVAR_FLAG_SAVED, "Play the intro video on startup");
			return dvar;
		}

		utils::hook::detour cinematic_start_playback_hook;
		void cinematic_start_playback_stub(const char* name, unsigned int playback_flags, unsigned int start_offset_msec)
		{
			if (name == "startup"s)
			{
				if (utils::flags::has_flag("nointro") || optimization::should_skip_intro())
				{
					return;
				}

				const auto* intro_dvar = get_intro_dvar();
				if (intro_dvar && !intro_dvar->current.enabled)
				{
					return;
				}
			}

			cinematic_start_playback_hook.invoke<void>(name, playback_flags, start_offset_msec);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			cinematic_start_playback_hook.create(0x1418E1B40, cinematic_start_playback_stub);
		}
	};
}

REGISTER_COMPONENT(intro::component)
