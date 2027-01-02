#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "dvars.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"

#include <utils/hook.hpp>
#include "scheduler.hpp"

namespace renderer
{
	namespace
	{
		utils::hook::detour vsync_present_deadline_hook;
		utils::hook::detour rbt_spot_shadow_draw_hook;
		utils::hook::detour rbt_spot_shadow_draw_dynamics_hook;
		utils::hook::detour rbt_draw_pre_pass_hook;
		utils::hook::detour sub_1418A77E0_hook;
		utils::hook::detour sub_14189EBE0_hook;

		uint64_t get_tsc_ticks_per_ms()
		{
			static const auto ticks = []
			{
				LARGE_INTEGER frequency{}, start{}, end{};
				QueryPerformanceFrequency(&frequency);
				QueryPerformanceCounter(&start);
				const auto tsc_start = __rdtsc();
				std::this_thread::sleep_for(20ms);
				QueryPerformanceCounter(&end);
				const auto tsc_end = __rdtsc();

				const auto elapsed_ms = static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
				return static_cast<uint64_t>(static_cast<double>(tsc_end - tsc_start) / elapsed_ms);
			}();

			return ticks;
		}

		uint64_t vsync_present_deadline_stub()
		{
			// With v-sync on, the frame limiter sleeps until a deadline computed from the swapchain's
			// present statistics. After a focus change those go stale and the deadline lands ~10 s
			// away, freezing the game (and, through its keyboard hook, the desktop). Ignore any
			// deadline further away than 100 ms.
			const auto deadline = vsync_present_deadline_hook.invoke<uint64_t>();
			if (deadline && deadline > __rdtsc() + get_tsc_ticks_per_ms() * 100)
			{
				return 0;
			}

			return deadline;
		}

		void rbt_spot_shadow_draw_stub(void* gfxContext, const void* taskInfo, const void* viewInfo, const void* data)
		{
			if (dvars::r_fullbright->current.integer == 1)
			{
				return;
			}

			rbt_spot_shadow_draw_hook.invoke<void>(gfxContext, taskInfo, viewInfo, data);
		}

		void rbt_spot_shadow_draw_dynamics_stub(void* gfxContext, const void* taskInfo, const void* viewInfo, const void* data)
		{
			if (dvars::r_fullbright->current.integer == 2)
			{
				return;
			}

			rbt_spot_shadow_draw_dynamics_hook.invoke<void>(gfxContext, taskInfo, viewInfo, data);
		}

		void rbt_draw_pre_pass_stub(void* gfxContext, const void* taskInfo, const void* viewInfo, const void* data)
		{
			if (dvars::r_fullbright->current.integer == 3)
			{
				return;
			}

			rbt_draw_pre_pass_hook.invoke<void>(gfxContext, taskInfo, viewInfo, data);
		}

		void sub_1418A77E0_stub(void* gfxContext, const void* taskInfo, const void* viewInfo, const void* data)
		{
			if (dvars::r_fullbright->current.integer == 4)
			{
				return;
			}

			sub_1418A77E0_hook.invoke<void>(gfxContext, taskInfo, viewInfo, data);
		}

		void sub_14189EBE0_stub(void* gfxContext, const void* taskInfo, const void* viewInfo, const void* data)
		{
			if (dvars::r_fullbright->current.integer == 5)
			{
				return;
			}

			sub_14189EBE0_hook.invoke<void>(gfxContext, taskInfo, viewInfo, data);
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

			get_tsc_ticks_per_ms();
			vsync_present_deadline_hook.create(0x141945F40, vsync_present_deadline_stub);

			rbt_spot_shadow_draw_hook.create(0x140EB3D00, rbt_spot_shadow_draw_stub);

			rbt_spot_shadow_draw_dynamics_hook.create(0x1418A14F0, rbt_spot_shadow_draw_dynamics_stub);

			rbt_draw_pre_pass_hook.create(0x1418A1650, rbt_draw_pre_pass_stub);

			sub_1418A77E0_hook.create(0x1418A77E0, sub_1418A77E0_stub);

			sub_14189EBE0_hook.create(0x14189EBE0, sub_14189EBE0_stub);

			scheduler::once([]()
			{
				dvars::r_fullbright = game::Dvar_RegisterInt("my_fullbright", 0, 0, 5, game::DVAR_FLAG_SAVED,
					"Skip a render pass: 1 spot shadows, 2 dynamic spot shadows, 3 pre-pass, 4-5 unnamed passes");
			}, scheduler::pipeline::renderer);
		}
	};
}

REGISTER_COMPONENT(renderer::component)