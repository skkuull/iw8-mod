#include <std_include.hpp>

#include "game/game.hpp"
#include "db_assetenum.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::database::db_assetenum
{
    void DB_EnumSafeXAssets(const std::int32_t type, const std::function<void(game::XAssetHeader)>& callback)
    {
        game::DB_EnumXSafeAssets_FastFile(type, static_cast<void(*)(game::XAssetHeader, void*)>([](game::XAssetHeader header, void* data)
        {
            const auto& cb = *static_cast<const std::function<void(game::XAssetHeader)>*>(data);
            cb(header);
        }), &callback);
    }

    void DB_EnumXAssets(const std::int32_t type, const std::function<void(game::XAssetHeader)>& callback)
    {
        game::DB_EnumXAssets_FastFile(type, static_cast<void(*)(game::XAssetHeader, void*)>([](game::XAssetHeader header, void* data)
        {
            const auto& cb = *static_cast<const std::function<void(game::XAssetHeader)>*>(data);
            cb(header);
        }), &callback, true);
    }
}