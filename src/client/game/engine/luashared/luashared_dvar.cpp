#include <std_include.hpp>

#include "luashared_dvar.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::luashared::luashared_dvar
{
    void LuaShared_LuaCall_SetDvarBool(uintptr_t lua_State, const char* dvarName, bool dvarValue)
    {
        game::lua_getfield(lua_State, -10002, "Dvar");
        game::lua_getfield(lua_State, -1, "DHEGHJJJHI");
        game::lua_remove(lua_State, -2);
        game::lua_pushstring(lua_State, dvarName);
        game::hks::lua_pushboolean(lua_State, dvarValue);
        game::LuaShared_PCall(lua_State, 1, 1);
    }
}