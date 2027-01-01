#include <std_include.hpp>
#include "system_check.hpp"

#include "game/game.hpp"

namespace system_check
{
	bool is_valid()
	{
		// TODO: iw7-mod also hashes its patch zones, we have no known good hashes for IW8 yet
		return game::is_supported_version();
	}
}
