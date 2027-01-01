#include <std_include.hpp>

#include "db_assetnames.hpp"
#include "game/game.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>
#include <utils/io.hpp>
#include <utils/nt.hpp>
#include <utils/json.hpp>
#include <utils/hook.hpp>

namespace engine::database::db_assetnames
{
	const char* DB_GetXAssetHeaderName(const game::XAssetHeader& header)
	{
		if (!header.physicsLibrary)
		{
			return nullptr;
		}

		return header.physicsLibrary->name;
	}
}