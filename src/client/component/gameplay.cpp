#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"
#include "console.hpp"
#include "dvars.hpp"

#include <utils/hook.hpp>
#include "scheduler.hpp"

namespace gameplay
{
	namespace
	{
		utils::hook::detour pm_weapon_use_ammo_hook;
		utils::hook::detour pm_crashland_hook;
		utils::hook::detour jump_apply_slowdown_hook;
		utils::hook::detour cg_override_impact_effect_type_hook;
		utils::hook::detour mantle_can_mantle_hook;

		void pm_weapon_use_ammo_stub(void* ps, const void* weapon, bool isAlternate, int amount, void* hand)
		{
			if (!dvars::player_sustainAmmo->current.enabled)
			{
				pm_weapon_use_ammo_hook.invoke<void>(ps, weapon, isAlternate, amount, hand);
			}
		}

		void* g_speed_stub()
		{
			return utils::hook::assemble([](utils::hook::assembler& a)
			{
				a.push(rax);

				a.mov(rax, qword_ptr(reinterpret_cast<int64_t>(&*reinterpret_cast<game::dvar_t**>(0x14BC21348))));
				a.mov(eax, dword_ptr(rax, 0x28));

				// original code
				a.mov(word_ptr(rsi, 0xA6), ax);
				a.call(0x140E858C0);
				a.movzx(eax, word_ptr(rsi, 0x111C));
				a.add(rax, qword_ptr(rsi, 0x1118));

				a.pop(rax);

				a.jmp(0x1411E8EEE);
			});
		}

		void* bg_gravity_stub()
		{
			return utils::hook::assemble([](utils::hook::assembler& a)
			{
				a.pushad64();

				a.mov(rax, qword_ptr(reinterpret_cast<int64_t>(&*reinterpret_cast<game::dvar_t**>(0x14C6E2020))));
				a.movss(xmm6, dword_ptr(rax, 0x28));
				a.cvtss2si(eax, xmm6);
				a.mov(word_ptr(rsi, 0x0A4), ax);

				a.popad64();

				a.call(0x1412B88D0);
				a.mov(ptr(rsi, 0x360), eax);

				a.jmp(0x1411E7B16);
			});
		}

		void pm_crashland_stub(void* ps, void* pml)
		{
			if (dvars::jump_enableFallDamage->current.enabled)
			{
				pm_crashland_hook.invoke<void>(ps, pml);
			}
		}

		void jump_start_stub(void* pm, void* pml, float)
		{
			utils::hook::invoke<void>(0x141101DB0, pm, pml, dvars::jump_height->current.value);
		}

		void jump_apply_slowdown_stub(void* ps, void* pml)
		{
			if (dvars::jump_slowDownEnable->current.enabled)
			{
				jump_apply_slowdown_hook.invoke<void>(ps, pml);
			}
		}

		bool slide_isTimeToEndSlide(void* pm, int outTimeRemaining, int* a3)
		{
			if (!dvars::cg_endSlide->current.enabled)
			{
				return false;
			}

			return utils::hook::invoke<bool>(0x14112D5C0, pm, outTimeRemaining, a3);
		}

		void cg_override_impact_effect_type_stub(int local_client_num, unsigned int source_ent_num, int* fx_impact_type)
		{
			if (dvars::cg_weaponImpactType->current.integer != -1)
			{
				fx_impact_type[2] = dvars::cg_weaponImpactType->current.integer;
			}

			cg_override_impact_effect_type_hook.invoke<void>(local_client_num, source_ent_num, fx_impact_type);
		}

		bool mantle_can_mantle_stub(void* pm, void* pml, const void* weaponMap, void* ps, void* worldId, const void* pmoveHandler, int traceMask, void* mresults, void* inOutWishDir, unsigned int gameTime)
		{
			if (!dvars::bg_mantle->current.enabled)
			{
				return false;
			}

			return mantle_can_mantle_hook.invoke<bool>(pm, pml, weaponMap, ps, worldId, pmoveHandler, traceMask, mresults, inOutWishDir, gameTime);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// Implement mantling dvar
			mantle_can_mantle_hook.create(0x141103C90, mantle_can_mantle_stub);

			// Implement infinite ammo dvar
			pm_weapon_use_ammo_hook.create(0x141155AF0, pm_weapon_use_ammo_stub);

			// Modify speed dvar
			dvars::override::register_int("g_speed", 190, 0x80000000, 0x7FFFFFFF, 0xC0 | game::DVAR_FLAG_NONE);
			utils::hook::nop(0x1411E8ED0, 30);
			utils::hook::jump(0x1411E8ED0, g_speed_stub(), true, true);

			// Modify gravity dvar
			dvars::override::register_float("bg_gravity", 800.0f, 1.0f, 1000.0f, 0xC0 | game::DVAR_FLAG_NONE);
			utils::hook::jump(0x1411E7B04, bg_gravity_stub(), true, true);

			utils::hook::call(0x14112ECEA, slide_isTimeToEndSlide);

			cg_override_impact_effect_type_hook.create(0x141733CD0, cg_override_impact_effect_type_stub);

			// enable friction dvar
			utils::hook::set<int8_t>(0x14112141E, 2);

			// Implement fall damage dvar
			pm_crashland_hook.create(0x140CD7DB0, pm_crashland_stub);

			// Implement jump height dvar
			utils::hook::call(0x1411016E5, jump_start_stub);

			// Implement dvar that slows u down when jumping
			jump_apply_slowdown_hook.create(0x141101460, jump_apply_slowdown_stub);

			// register dvars
			scheduler::once([]()
			{
				dvars::bg_mantle = game::Dvar_RegisterBool("bg_mantle", true, game::DVAR_FLAG_NONE, "Allow mantling");

				dvars::player_sustainAmmo = game::Dvar_RegisterBool("player_sustainAmmo", false, game::DVAR_FLAG_NONE, "Enable infinite ammo");

				dvars::jump_enableFallDamage = game::Dvar_RegisterBool("jump_enableFallDamage", true, game::DVAR_FLAG_NONE, "Enable fall damage");

				dvars::jump_height = game::Dvar_RegisterFloat("jump_height", 39.0f, 0.0f, 1000.0f, game::DVAR_FLAG_NONE, "The maximum height of a player\'s jump");

				dvars::jump_slowDownEnable = game::Dvar_RegisterBool("jump_slowDownEnable", true, game::DVAR_FLAG_NONE, "Slow player movement after jumping");

				dvars::cg_endSlide = game::Dvar_RegisterBool("cg_endSlide", true, game::DVAR_FLAG_NONE, "Allow slides to end");

				dvars::cg_weaponImpactType = game::Dvar_RegisterInt("cg_weaponImpactType", -1, -1, 42, game::DVAR_FLAG_NONE, "Override the weapon impact effect type (-1 to disable)");
			}, scheduler::main);
		}
	};
}

REGISTER_COMPONENT(gameplay::component)