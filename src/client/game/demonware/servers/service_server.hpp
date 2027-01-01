#pragma once

#include "../reply.hpp"

namespace demonware
{
	struct matchmaking_player
	{
		std::string info;
		uint64_t token{};
	};

	class service_server
	{
	public:
		virtual ~service_server() = default;

		virtual remote_reply create_message(uint8_t type)
		{
			return remote_reply{this, type};
		}

		virtual service_reply create_reply(uint8_t type, uint32_t error = 0)
		{
			return service_reply{this, type, error};
		}

		virtual void send_reply(reply* data) = 0;
		virtual crypto_state& crypto() = 0;
		virtual matchmaking_player& player() = 0;
		virtual uint32_t title_id() const { return 0; }
		virtual uint64_t user_id() const = 0;
	};
}
