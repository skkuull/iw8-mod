#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdABTesting.hpp"
#include "../structured_reply.hpp"

namespace demonware
{
	bdABTesting::bdABTesting() : service(194, "bdABTesting")
	{
		this->register_task(1, &bdABTesting::enroll);
	}

	void bdABTesting::enroll(service_server* server, byte_buffer* /*buffer*/) const
	{
		// No experiments are running, but the game still wants a token, an expiry and an (empty) enrollment list
		send_http_reply(server, this->task_id(), R"({"ABToken":"iw8-mod","expiresIn":3600,"enrollments":[]})");
	}
}
