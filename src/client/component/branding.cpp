#include <std_include.hpp>

#include "version.hpp"
#include "scheduler.hpp"
#include "localized_strings.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace branding
{
	namespace
	{
		constexpr auto cg_drawVersionX = 20.0f;
		constexpr auto cg_drawVersionY = 10.0f;
		constexpr auto cg_drawVersionFontScale = 0.15f;
		constexpr auto virtual_font_height = 48.0f;

		float version_color[4] = { 0.4f, 0.69f, 1.0f, 0.69f };
		float version_shadow_color[4] = { 0.0f, 0.0f, 0.0f, 0.69f };

		void draw_version_text(const game::ScreenPlacement* placement, game::GfxFont* font, const float text_scale,
			const float right, const float bottom, float* color)
		{
			const auto& scale = placement->scaleVirtualToReal;
			const auto x = std::floor(placement->realViewportSize[0] - right * scale[0] + 0.5f);
			const auto y = std::floor(placement->realViewportSize[1] - bottom * scale[1] + 0.5f);

			game::R_AddCmdDrawText(game::com_buildVersion, std::numeric_limits<int>::max(), font, x, y,
				text_scale * scale[0], text_scale * scale[1], 0.0f, color, game::FONT_STYLE_NONE);
		}

		void draw_version()
		{
			if (!dvars::branding || !dvars::branding->current.enabled)
			{
				return;
			}

			const auto* placement = game::ScrPlace_GetViewPlacement();
			auto* font = game::UI_GetFontHandle(placement, game::FONT_TYPE_BOLD_FONT, cg_drawVersionFontScale);
			if (!font)
			{
				return;
			}

			const auto text_scale = cg_drawVersionFontScale * virtual_font_height / static_cast<float>(font->pixelHeight);
			const auto text_width = std::floor(static_cast<float>(game::R_TextWidth(game::com_buildVersion, std::numeric_limits<int>::max(), font)) * text_scale);
			const auto text_height = std::floor(static_cast<float>(font->pixelHeight) * text_scale);
			const auto right = text_width + cg_drawVersionX;
			const auto bottom = text_height + cg_drawVersionY;

			draw_version_text(placement, font, text_scale, right - 1.0f, bottom - 1.0f, version_shadow_color);
			draw_version_text(placement, font, text_scale, right, bottom, version_color);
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
			}, scheduler::pipeline::renderer);

			scheduler::loop(draw_version, scheduler::renderer);
		}
	};
}

REGISTER_COMPONENT(branding::component)
