#include <std_include.hpp>

#include "luiscript.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::luiscript::luiscript
{
    void LUI_CoD_LuaCall_ExecNow(uintptr_t lua_State, const char* text)
    {
        game::lua_getfield(lua_State, -10002, "Engine");
        game::lua_getfield(lua_State, -1, "DAGFFDGFII");
        game::lua_remove(lua_State, -2);
        game::lua_pushstring(lua_State, text);
        game::LuaShared_PCall(lua_State, 1, 1);
    }

    void LUI_ExecuteCmd(const char* cmd)
    {
        auto luaVM = *reinterpret_cast<uintptr_t*>(0x151868880);
        if (luaVM)
        {
            LUI_CoD_LuaCall_ExecNow(luaVM, cmd);
        }
    }
}