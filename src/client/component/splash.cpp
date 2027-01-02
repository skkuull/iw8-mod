#include <std_include.hpp>

#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/nt.hpp>

namespace splash
{
	namespace
	{
		HICON load_icon_a(HINSTANCE a1, LPCSTR a2)
		{
			if (reinterpret_cast<uintptr_t>(a2) == 0x1)
			{
				const auto self = utils::nt::library::get_by_address(load_icon_a);
				return LoadIconA(self, MAKEINTRESOURCE(ID_ICON));
			}

			return LoadIconA(a1, a2);
		}

		void disable_native_splash()
		{
			constexpr std::uint8_t opcode_ret = 0xC3;
			utils::hook::set<std::uint8_t>(reinterpret_cast<std::size_t>(game::Sys_CreateSplashWindow.get()), opcode_ret);
		}

		HANDLE load_image_a(HINSTANCE a1, LPCSTR a2, UINT a3, int a4, int a5, UINT a6)
		{
			if (reinterpret_cast<uintptr_t>(a2) == 0x64)
			{
				const auto self = utils::nt::library::get_by_address(load_image_a);
				return LoadImageA(self, MAKEINTRESOURCE(IMAGE_SPLASH), 0, 0, 0, LR_COPYFROMRESOURCE);
			}

			return LoadImageA(a1, a2, a3, a4, a5, a6);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			// Repath mw icon and images to ours
			utils::hook::patch_import("user32.dll", "LoadIconA", load_icon_a);
			utils::hook::patch_import("user32.dll", "LoadImageA", load_image_a);
		}

		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				disable_native_splash();
			}
		}
	};
}

REGISTER_COMPONENT(splash::component)