#pragma once

namespace engine::luashared::luashared_dvar
{
	void LuaShared_LuaCall_SetDvarBool(uintptr_t lua_State, const char* dvarName, bool dvarValue);
}