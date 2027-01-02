#pragma once
#include "game/game.hpp"

namespace party
{
	struct connection_state
	{
		game::netadr_t host;
		std::string challenge;
		bool hostDefined;
	};

	bool is_server_running();
	int get_client_count();
	int get_bot_count();
	std::string clean_name(const char* name);

	void start_map(const std::string& mapname, bool dev = false);

	void connect(const game::netadr_t& target);
	connection_state* get_server_connection_state();

	int get_client_num_by_name(const std::string& name);
}
