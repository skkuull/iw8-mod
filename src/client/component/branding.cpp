#include <std_include.hpp>

#include "version.hpp"
#include "branding.hpp"
#include "scheduler.hpp"
#include "localized_strings.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace branding
{
	char version_buffer[0x100]{};
	static float color[4] = { 0.231, 0.686, 0.878, 1.f };

	namespace
	{
		void draw_branding()
		{
			if (dvars::branding && dvars::branding->current.enabled)
			{
				constexpr auto x = 10.f;
				constexpr auto y = 5.f;

				const auto font = game::R_RegisterFont("fonts/fira_mono_regular.ttf", 18);
				if (!font) return;

				game::R_AddCmdDrawText("IW8-Mod: " VERSION, std::numeric_limits<int>::max(), font, static_cast<float>(x), y + static_cast<float>(font->pixelHeight), 1.f, 1.f, 0.0f, color, 0);
			}
		}

		void draw_dev_branding()
		{
			if (dvars::branding_dev && dvars::branding_dev->current.enabled)
			{
				const auto* placement = game::ScrPlace_GetViewPlacement();

				const auto font = game::UI_GetFontHandle(placement, game::FONT_TYPE_HUD_SMALL_FONT, 1.f);
				if (!font) return;

				static const auto offset_from_corner = 75.0f;

				const auto x = (placement->realViewportSize[0] - offset_from_corner) - (game::R_TextWidth(version_buffer, std::numeric_limits<int>::max(), font));
				const auto y = (placement->realViewportSize[1] - offset_from_corner) + 5.0f;

				game::R_AddCmdDrawText(version_buffer, std::numeric_limits<int>::max(), font, static_cast<float>(x), y + static_cast<float>(font->pixelHeight), 1.0f, 1.0f, 0.0f, color, game::FONT_STYLE_SHADOW);
			}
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

			localized_strings::override("MENU/STATUS", utils::string::va("^-IW8-Mod^7: %s", VERSION));

			scheduler::once([]()
			{
				dvars::branding = game::Dvar_RegisterBool("branding", true, game::DvarFlags::DVAR_FLAG_SAVED, "Show branding");
				dvars::branding_dev = game::Dvar_RegisterBool("branding_dev", true, game::DvarFlags::DVAR_FLAG_SAVED, "Show Developer branding");
			}, scheduler::pipeline::renderer);

			sprintf_s(version_buffer, sizeof(version_buffer), "%s %s built by skkuull on %s at %s %s %s", BUILD_NAME, VERSION, __DATE__, __TIME__, TARGET_ARCHITECTURE, TARGET_DIRECTX);
			scheduler::loop(draw_branding, scheduler::renderer);
			scheduler::loop(draw_dev_branding, scheduler::renderer);
		}
	};
}

REGISTER_COMPONENT(branding::component)
