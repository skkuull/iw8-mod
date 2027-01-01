#pragma once

#include "udp_server.hpp"

namespace demonware
{
	class stun_server : public udp_server
	{
	public:
		using udp_server::udp_server;
		static std::string response(const std::string& packet, const sockaddr_in& client, const sockaddr_in& server);

	private:
		void handle(const endpoint_data& endpoint, const std::string& packet) override;

	};
}
