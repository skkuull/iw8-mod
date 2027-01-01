#include <std_include.hpp>

#include "game/game.hpp"
#include "screen_placement.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::client::screen_placement
{
    auto* scrPlaceFull = reinterpret_cast<game::ScreenPlacement*>(0x14EF2DF10);
    auto* scrPlaceViewDisplay = reinterpret_cast<game::ScreenPlacement*>(0x14EF2DEA0);
    auto* activeScreenPlacementMode = reinterpret_cast<game::ScreenPlacementMode*>(0x14EF2DE9C);

    game::ScreenPlacement* ScrPlace_GetViewPlacement()
    {
        return scrPlaceViewDisplay;
    }

    game::ScreenPlacement* ScrPlace_GetActivePlacement(int localClientNum)
    {
        if (*activeScreenPlacementMode == game::SCRMODE_FULL)
        {
            return scrPlaceFull;
        }

        if (*activeScreenPlacementMode != game::SCRMODE_DISPLAY)
        {
            if (*activeScreenPlacementMode == game::SCRMODE_INVALID)
            {
                printf("[ERROR]: ScrPlace_GetActivePlacement() called when outside of a valid render loop.\n");
            }
            else
            {
                printf("[ERROR]: Unsupported activeScreenPlacementMode\n");
            }

            return scrPlaceFull;
        }

        return &scrPlaceViewDisplay[localClientNum];
    }
}