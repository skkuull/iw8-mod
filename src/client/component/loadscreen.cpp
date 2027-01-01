#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include "dvars.hpp"

namespace loadscreen
{
	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			// Allows loading of _load fastfiles
			dvars::override::register_bool("frontEndUseLoadFastfiles", true, game::DVAR_FLAG_NONE);
		}
	};
}

REGISTER_COMPONENT(loadscreen::component)
