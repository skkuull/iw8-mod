#include <std_include.hpp>

#include "com_frontend_scene.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::qcommon::com_frontend_scene
{
    auto* s_frontEndScene_state = reinterpret_cast<int32_t*>(0x14C4EBEB0);

    bool Com_FrontEndScene_IsActive()
    {
        return *s_frontEndScene_state >= 5;
    }

    bool Com_FrontEndScene_IsLoaded()
    {
        return *s_frontEndScene_state >= 8;
    }
}