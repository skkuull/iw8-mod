#pragma once

#include "game/structs.hpp"

namespace engine::database::db_assetenum
{
	void DB_EnumSafeXAssets(const std::int32_t type, const std::function<void(game::XAssetHeader)>& callback);
	void DB_EnumXAssets(const std::int32_t type, const std::function<void(game::XAssetHeader)>& callback);
}