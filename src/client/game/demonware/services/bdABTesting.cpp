#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdABTesting.hpp"
#include "../structured_reply.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	bdABTesting::bdABTesting() : service(194, "bdABTesting")
	{
		this->register_task(1, &bdABTesting::enroll);
	}

	void bdABTesting::enroll(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer);
		const auto url = request.string(2);
		const auto owner = "/users/bnet-" + std::to_string(server->user_id()) + "/enrollments/";
		if (request.string(1) != "POST" || url.find(owner) == std::string::npos)
		{
			server->create_reply(this->task_id(), BD_ACCESS_DENIED).send_struct();
			return;
		}
		auto& enrollment = enrollments_[server->user_id()];
		const auto now = static_cast<uint64_t>(time(nullptr));
		if (enrollment.expires <= now)
		{
			std::string random(32, '\0');
			utils::cryptography::random::get_data(random.data(), random.size());
			enrollment.token = utils::cryptography::base64::encode(random);
			enrollment.expires = now + 3600;
		}
		// This local backend has no configured experiments. The native parser still
		// requires a token, expiry and an explicit enrollment array for that state.
		const auto response = "{\"ABToken\":\"" + enrollment.token + "\",\"expiresIn\":" +
			std::to_string(enrollment.expires - now) + ",\"enrollments\":[]}";
		send_http_reply(server, this->task_id(), response);
	}
}
