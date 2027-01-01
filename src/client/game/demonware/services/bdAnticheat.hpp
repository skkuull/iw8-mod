#pragma once
#include "../service.hpp"

namespace demonware
{
	// Service 38. The native client reports anticheat/extended-auth information here during
	// login; a real server only has to acknowledge it, so every task answers with an empty reply.
	class bdAnticheat final : public service
	{
	public:
		bdAnticheat() : service(38, "bdAnticheat")
		{
			this->register_task(2, &bdAnticheat::acknowledge); // answerChallenges
			this->register_task(3, &bdAnticheat::acknowledge); // reportConsoleID
			this->register_task(4, &bdAnticheat::acknowledge); // reportConsoleDetails
			this->register_task(5, &bdAnticheat::acknowledge); // answerTOTPChallenge
			this->register_task(6, &bdAnticheat::acknowledge); // reportExtendedAuthInfo
		}

	private:
		void acknowledge(service_server* server, byte_buffer*) const
		{
			server->create_reply(this->task_id()).send();
		}
	};
}
