#pragma once
#include "game/game.hpp"

namespace party
{
	struct connection_state
	{
		game::netadr_t host;
		std::string challenge;
		bool hostDefined;
		int max_clients;
		std::string hostname;
	};

	struct discord_information
	{
		std::string image;
		std::string image_text;
	};

	bool is_server_running();
	int get_client_count();
	int get_bot_count();
	std::string clean_name(const char* name);

	void start_map(const std::string& mapname, bool dev = false);

	void connect(const game::netadr_t& target);
	void refresh_maps();
	connection_state* get_server_connection_state();
	std::optional<discord_information> get_server_discord_info();

	int get_client_num_by_name(const std::string& name);
}
