#include <std_include.hpp>

#include "cmd.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::qcommon::cmd
{
	auto* const cmd_textArray = reinterpret_cast<game::CmdText*>(0x14D216D70);
    auto* const Buf = reinterpret_cast<char*>(0x151896410);

    /*int Cmd_Argc()
    {
        return cmd_args->argc[cmd_args->nesting];
    }

    const char* Cmd_Argv(const int index)
    {
        return cmd_args->argv[cmd_args->nesting][index];
    }

    int SV_Cmd_Argc()
    {
        return sv_cmd_args->argc[sv_cmd_args->nesting];
    }

    const char* SV_Cmd_Argv(const int index)
    {
        return sv_cmd_args->argv[sv_cmd_args->nesting][index];
    }*/

    void Cmd_ArgvBuffer(int arg, char* buffer, int bufferLength)
    {
        if (arg >= game::cmd_args->argc[game::cmd_args->nesting])
        {
            strcpy_s(buffer, bufferLength, "");
        }
        else
        {
            strcpy_s(buffer, bufferLength, game::cmd_args->argv[game::cmd_args->nesting][arg]);
        }
    }

    void Cmd_ExecuteServerString(const char* text)
    {
        game::SV_Cmd_TokenizeString(text);

        int argc = game::sv_cmd_args->argc[game::sv_cmd_args->nesting];
        if (argc)
        {
            const char* cmdName = argc <= 0 ? Buf : *game::sv_cmd_args->argv[game::sv_cmd_args->nesting];

            game::cmd_function_s** current = game::sv_cmd_functions;
            while (*current)
            {
                game::cmd_function_s* func = *current;
                if (!_stricmp(cmdName, func->name))
                {
                    // Move to front
                    *current = func->next;
                    func->next = *game::sv_cmd_functions;
                    *game::sv_cmd_functions = func;

                    if (func->function)
                    {
                        func->function();
                    }

                    game::SV_Cmd_EndTokenizedString();
                    return;
                }

                current = &func->next;
            }
        }

        game::SV_Cmd_EndTokenizedString();
    }

    void Cmd_ExecuteSingleCommand(int localClientNum, int controllerIndex, const char* text)
    {
        game::Cmd_TokenizeString(text);

        if (game::Cmd_Argc())
        {
            game::cmd_args->localClientNum[game::cmd_args->nesting] = localClientNum;
            game::cmd_args->controllerIndex[game::cmd_args->nesting] = controllerIndex;

            const char* v7 = (game::Cmd_Argc() <= 0) ? Buf : *game::cmd_args->argv[game::cmd_args->nesting];

            game::cmd_function_s** v8 = game::cmd_functions;
            game::cmd_function_s* v9 = nullptr;

            while (*v8)
            {
                v9 = *v8;
                if (!_stricmp(v7, v9->name))
                {
                    // Move to front
                    *v8 = v9->next;
                    v9->next = *game::cmd_functions;
                    *game::cmd_functions = v9;

                    auto v11 = v9->function;
                    if (v11)
                    {
                        if (v11 == game::Cbuf_AddServerText_f)
                        {
                            game::SV_WaitServer();
                            game::Com_CheckError();
                            Cmd_ExecuteServerString(text);
                        }
                        else
                        {
                            v11();
                        }
                    }

                    game::Cmd_EndTokenizedString();
                    return;
                }

                v8 = &v9->next;
            }

            // Not found: fallback
            game::Dvar_Command();
            utils::hook::invoke<void>(0x1415C3010, localClientNum, text);
        }
        else
        {
            game::Dvar_Command();
            utils::hook::invoke<void>(0x1415C3010, localClientNum, text);
        }


        game::Cmd_EndTokenizedString();
    }

    void Cbuf_AddText(int localClientNum, const char* text)
    {
        game::Sys_EnterCriticalSection(game::CRITSECT_CBUF);

        auto* cmd_text = &cmd_textArray[localClientNum];
        const auto text_length = game::strlen_noncrt(text);

        if (cmd_text->cmdsize + text_length < cmd_text->maxsize)
        {
            game::memcpy_noncrt(&cmd_text->data[cmd_text->cmdsize], text, text_length + 1);
            cmd_text->cmdsize += text_length;
        }

        game::Sys_LeaveCriticalSection(game::CRITSECT_CBUF);
    }
}