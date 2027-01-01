#pragma once

namespace engine::qcommon::cmd
{
	void Cmd_ArgvBuffer(int arg, char* buffer, int bufferLength);
	void Cmd_ExecuteServerString(const char* text);
	void Cmd_ExecuteSingleCommand(int localClientNum, int controllerIndex, const char* text);
	void Cbuf_AddText(int localClientNum, const char* text);
}