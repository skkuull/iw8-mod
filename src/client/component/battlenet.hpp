#pragma once

namespace battlenet
{
	// the player's name: the "name" dvar, or the windows username before it's registered
	std::string get_username();
	std::string get_windows_username();
}
