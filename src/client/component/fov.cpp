#include <std_include.hpp>

#include "dvars.hpp"
#include "game/game.hpp"
#include "game/dvars.hpp"
#include "localized_strings.hpp"
#include "loader/component_loader.hpp"

#include <version.hpp>
#include <utils/hook.hpp>
#include <utils/string.hpp>
#include <utils/cryptography.hpp>
#include "scheduler.hpp"

namespace fov
{
	namespace
	{
		game::dvar_t* cg_use_fov_comp;

		float cg_view_calc_fov_compensation_stub(void* blob)
		{
			if (!cg_use_fov_comp->current.enabled)
			{
				return 0.0f;
			}

			return utils::hook::invoke<float>(0x141712E50, blob);
		}

		game::dvar_t* cg_fov_stub(const char* name, float value, float min, float max, unsigned int flags, const char* description, ...)
		{
			return game::Dvar_RegisterFloat(name, 65.0f, 1.f, 160.f, game::DVAR_FLAG_SAVED, "The field of view angle in degrees");
		}

		game::dvar_t* cg_fov_scale_stub(const char* name, float value, float min, float max, unsigned int flags, const char* description, ...)
		{
			return game::Dvar_RegisterFloat(name, 1.0f, 0.1f, 2.0f, game::DVAR_FLAG_SAVED, "Scale applied to the field of view");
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

			// don't reset our fov
			utils::hook::set<uint8_t>(0x141718530, 0xC3);

			// don't set cg_fov value
			// unknown
			utils::hook::nop(0x1417193A9, 5);
			utils::hook::set<uint8_t>(0x1417193A9, 0xC3);
			utils::hook::nop(0x141719438, 5);
			utils::hook::set<uint8_t>(0x141719438, 0xC3);

			// don't reset fov with dead silence
			utils::hook::set<uint8_t>(0x141712AF6, 0xEB);

			// disable FOV compensation by default
			utils::hook::call(0x1416DE566, cg_view_calc_fov_compensation_stub);
			utils::hook::call(0x14173D219, cg_view_calc_fov_compensation_stub);

			utils::hook::call(0x141796D9D, cg_fov_stub);
			utils::hook::call(0x141796E3D, cg_fov_scale_stub);

			scheduler::once([]()
			{
				cg_use_fov_comp = game::Dvar_RegisterBool("cg_use_fov_comp", false, game::DVAR_FLAG_SAVED, "Use FOV offset compensation for the viewmodel");
			}, scheduler::pipeline::renderer);
		}
	};
}

REGISTER_COMPONENT(fov::component)