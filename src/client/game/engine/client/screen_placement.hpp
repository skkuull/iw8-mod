#pragma once
#include "game/structs.hpp"

namespace engine::client::screen_placement
{
	game::ScreenPlacement* ScrPlace_GetViewPlacement();
	game::ScreenPlacement* ScrPlace_GetActivePlacement(int);
}