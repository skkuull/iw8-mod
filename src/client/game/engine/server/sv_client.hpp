#pragma once

#include "game/structs.hpp"

namespace engine::server::sv_client
{
	void SV_Game_SendServerCommand(const int clientNum, game::svscmd_type type, const char* text);
}