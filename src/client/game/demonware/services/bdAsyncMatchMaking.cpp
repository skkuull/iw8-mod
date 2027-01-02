#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdAsyncMatchMaking.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	bdAsyncMatchMaking::bdAsyncMatchMaking() : service(145, "bdAsyncMatchMaking")
	{
		this->register_task(2, &bdAsyncMatchMaking::setPlayerInfo);
		this->register_task(3, &bdAsyncMatchMaking::getMatchMakingPlayerToken);
		this->register_task(6, &bdAsyncMatchMaking::initMatchMaking);
		this->register_task(7, &bdAsyncMatchMaking::startMatchMaking);

		// Datacenter QoS and the UDP relay aren't used (the game is told both are done)
		this->register_task(4, &bdAsyncMatchMaking::not_available); // qosHostsReply
		this->register_task(16, &bdAsyncMatchMaking::not_available); // getDataCenterPreferences
		this->register_task(24, &bdAsyncMatchMaking::not_available); // getPreferredRelay
		this->register_task(25, &bdAsyncMatchMaking::not_available); // initiateDCQoS
		this->register_task(26, &bdAsyncMatchMaking::not_available); // getClientAuthToken
	}

	void bdAsyncMatchMaking::not_available(service_server* server, byte_buffer* /*buffer*/) const
	{
		server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
	}

	void bdAsyncMatchMaking::setPlayerInfo(service_server* server, byte_buffer* buffer) const
	{
		std::string info;
		if (!buffer->read_string(&info, 16384) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Malformed matchmaking registration");
		rapidjson::Document doc;
		doc.Parse(info.data(), info.size());
		if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("listen_server") ||
			!doc["listen_server"].IsObject() || !doc.HasMember("game_state") || !doc["game_state"].IsObject())
			throw std::runtime_error("Invalid matchmaking player information");
		auto& player = server->player();
		while (!player.token)
			utils::cryptography::random::get_data(&player.token, sizeof(player.token));
		player.info = std::move(info);
		server->create_reply(this->task_id()).send();
	}

	void bdAsyncMatchMaking::getMatchMakingPlayerToken(service_server* server, byte_buffer* buffer) const
	{
		if (!buffer->has_only_zero_padding()) throw std::runtime_error("Malformed player token request");
		const auto& player = server->player();
		if (!player.token || player.info.empty())
		{
			server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
			return;
		}
		auto reply = server->create_reply(this->task_id());
		auto result = std::make_unique<bdUInt64Result>(player.token);
		reply.add(result);
		reply.send();
	}

	void bdAsyncMatchMaking::initMatchMaking(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());

		rapidjson::Document response_json;
		response_json.SetObject();

		response_json.AddMember("matchmaking_id", 0, response_json.GetAllocator());

		rapidjson::Document backoff_timing_info;
		backoff_timing_info.SetObject();
		response_json.AddMember("backoff_timing_info", backoff_timing_info, response_json.GetAllocator());

		rapidjson::StringBuffer s_buffer{};
		rapidjson::Writer<rapidjson::StringBuffer, rapidjson::Document::EncodingType, rapidjson::ASCII<>>
			writer(s_buffer);
		response_json.Accept(writer);

		auto response = std::make_unique<bdStringResult>(std::string(s_buffer.GetString(), s_buffer.GetSize()));
		reply.add(response);

		reply.send();
	}

	void bdAsyncMatchMaking::startMatchMaking(service_server* server, byte_buffer* /*buffer*/) const
	{
		// TODO:
		auto reply = server->create_reply(this->task_id());
		reply.send();
	}
}
