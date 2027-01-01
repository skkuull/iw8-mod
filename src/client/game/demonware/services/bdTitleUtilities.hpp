#pragma once
#include "../service.hpp"

namespace demonware
{
	// Service 12. Profanity checks and the authoritative server time.
	class bdTitleUtilities final : public service
	{
	public:
		bdTitleUtilities() : service(12, "bdTitleUtilities")
		{
			this->register_task(1, &bdTitleUtilities::is_profanity);
			this->register_task(6, &bdTitleUtilities::get_server_time);
		}

	private:
		void is_profanity(service_server* server, byte_buffer*) const
		{
			auto result = std::make_unique<bdProfanityResult>();
			result->isProfanity = 0;
			auto reply = server->create_reply(this->task_id());
			reply.add(result);
			reply.send();
		}

		void get_server_time(service_server* server, byte_buffer*) const
		{
			auto result = std::make_unique<bdTimeStamp>();
			result->unix_time = static_cast<uint32_t>(time(nullptr));
			auto reply = server->create_reply(this->task_id());
			reply.add(result);
			reply.send();
		}
	};
}
