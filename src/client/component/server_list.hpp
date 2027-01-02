#pragma once
#include "game/game.hpp"

#include <utils/info_string.hpp>

namespace server_list
{
	void request_master_server(const std::function<void(const game::netadr_t& address)>& callback);
	void handle_info_response(const game::netadr_t& address, const utils::info_string& info);
}
