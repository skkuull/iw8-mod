#include <std_include.hpp>

#include "sv_client.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::server::sv_client
{
    void SV_Game_SendServerCommand(const int clientNum, game::svscmd_type type, const char* text)
    {
        if (clientNum == -1)
        {
            game::SV_Game_BroadcastServerCommand(type, text);
            return;
        }

        game::ms_clients[clientNum]->__vftable.SendServerCommand(type, text);
    }
}