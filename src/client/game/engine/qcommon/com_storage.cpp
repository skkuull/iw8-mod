#include <std_include.hpp>

#include "com_storage.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::qcommon::com_storage
{
    const char* Com_GetDDL_Type(int type)
    {
        switch (type)
        {
            case game::DDL_INVALID_TYPE: return "invalid"; break;
            case game::DDL_BYTE_TYPE: return "byte"; break;
            case game::DDL_SHORT_TYPE: return "short"; break;
            case game::DDL_UINT_TYPE: return "uint32_t"; break;
            case game::DDL_INT_TYPE: return "int"; break;
            case game::DDL_UINT64_TYPE: return "uint64_t"; break;
            case game::DDL_HASH_TYPE: return "hash"; break;
            case game::DDL_FLOAT_TYPE: return "float"; break;
            case game::DDL_FIXEDPOINT_TYPE: return "fixedpoint"; break;
            case game::DDL_STRING_TYPE: return "const char*"; break;
            case game::DDL_STRUCT_TYPE: return "struct"; break;
            case game::DDL_ENUM_TYPE: return "enum"; break;
            case game::DDL_PAD_TYPE: return "pad"; break;
            default: return "unk"; break;
        }
    }
}