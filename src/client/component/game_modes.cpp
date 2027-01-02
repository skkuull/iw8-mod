#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "dvars.hpp"
#include "fastfiles.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>

namespace game_modes
{
	namespace
	{
		utils::hook::detour is_game_mode_allowed_hook;

		// campaign and co-op aren't part of the install; the main menu locks a mode when
		// Engine.IsGameModeAllowed(mode, controller) is false
		struct game_mode
		{
			int64_t type;
			const char* name;
			const char* zone;
		};

		constexpr game_mode optional_modes[]
		{
			{1, "campaign", "common_sp"},
			{3, "co-op", "common_cp"},
		};

		bool is_installed(const game_mode& mode)
		{
			return fastfiles::exists(mode.zone, true);
		}

		int is_game_mode_allowed_stub(const uintptr_t state)
		{
			const auto type = utils::hook::invoke<int64_t>(0x1420848F0, state, 1); // lua_tointeger
			for (const auto& mode : optional_modes)
			{
				if (mode.type == type && !is_installed(mode))
				{
					utils::hook::invoke<void>(0x142083E80, state, 0); // lua_pushboolean
					return 1;
				}
			}

			return is_game_mode_allowed_hook.invoke<int>(state);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			is_game_mode_allowed_hook.create(0x1419FB210, is_game_mode_allowed_stub); // LUI_CoD_LuaCall_IsGameModeAllowed

			// store killswitch
			dvars::override::register_bool("lui_store_enabled", false, game::DVAR_FLAG_READ);

			command::add("gameModes", []()
			{
				for (const auto& mode : optional_modes)
				{
					console::info("%s: %s (%s)\n", mode.name, is_installed(mode) ? "installed" : "not installed", mode.zone);
				}
			});
		}
	};
}

REGISTER_COMPONENT(game_modes::component)
