#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdAchievementsEngine.hpp"
#include "../structured_reply.hpp"

namespace demonware
{
	bdAchievementsEngine::bdAchievementsEngine() : service(125, "bdAchievementsEngine")
	{
		this->register_task(3, &bdAchievementsEngine::getAchievementStates);
		this->register_task(9, &bdAchievementsEngine::getUserState);
	}

	void bdAchievementsEngine::getAchievementStates(service_server* server, byte_buffer* /*buffer*/) const
	{
		// no achievements, and an empty page token (field 2) so the game stops paging
		std::string response;
		protobuf::bytes(response, 2, {});
		send_structured_reply(server, this->task_id(), std::move(response));
	}

	void bdAchievementsEngine::getUserState(service_server* server, byte_buffer* /*buffer*/) const
	{
		std::string response;
		protobuf::bytes(response, 1, "{}");
		send_structured_reply(server, this->task_id(), std::move(response));
	}
}
