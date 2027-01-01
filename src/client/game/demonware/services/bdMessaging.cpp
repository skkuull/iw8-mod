#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdMessaging.hpp"
#include "../structured_reply.hpp"

namespace demonware
{
	bdMessaging::bdMessaging() : service(198, "bdMessaging")
	{
		this->register_task(12, &bdMessaging::unsubscribe_category);
	}

	void bdMessaging::unsubscribe_category(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer, 4096);
		const auto category = request.string(1);
		if (category.empty() || category.size() > 128 || category.find('\0') != std::string::npos)
			throw std::runtime_error("Invalid messaging category");
		if (const auto found = categories_.find(server->user_id()); found != categories_.end())
			found->second.erase(category);
		send_structured_reply(server, this->task_id(), {});
	}
}
