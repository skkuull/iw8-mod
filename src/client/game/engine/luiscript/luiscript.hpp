#pragma once

namespace engine::luiscript::luiscript
{
    void LUI_CoD_LuaCall_ExecNow(uintptr_t lua_State, const char* text);
    void LUI_ExecuteCmd(const char* cmd);
}