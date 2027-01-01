#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdAsyncMatchMaking.hpp"
#include "../relay_tokens.hpp"
#include "../servers/relay_server.hpp"
#include "../servers/qos_server.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	bdAsyncMatchMaking::bdAsyncMatchMaking() : service(145, "bdAsyncMatchMaking")
	{
		this->register_task(2, &bdAsyncMatchMaking::setPlayerInfo);
		this->register_task(3, &bdAsyncMatchMaking::getMatchMakingPlayerToken);
		this->register_task(6, &bdAsyncMatchMaking::initMatchMaking);
		this->register_task(7, &bdAsyncMatchMaking::startMatchMaking);
		this->register_task(24, &bdAsyncMatchMaking::getPreferredRelay);
		this->register_task(26, &bdAsyncMatchMaking::getClientAuthToken);
		this->register_task(25, &bdAsyncMatchMaking::initiateDCQoS);
		this->register_task(4, &bdAsyncMatchMaking::qosHostsReply);
		this->register_task(16, &bdAsyncMatchMaking::getDataCenterPreferences);
	}

	void bdAsyncMatchMaking::getDataCenterPreferences(service_server* server, byte_buffer* buffer) const
	{
		uint64_t count{}, user{};
		if (!buffer->read_uint64(&count) || count != 1 || !buffer->read_uint64(&user) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Invalid datacenter preferences user request");
		if (user != server->user_id())
		{
			server->create_reply(this->task_id(), BD_ACCESS_DENIED).send();
			return;
		}
		const auto datacenters = local_datacenter_preferences(user);
		if (datacenters.empty())
		{
			server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
			return;
		}
		// IW8 bdDataCenterPreferences::deserialize (14210BE60) reads a
		// string array, rather than the JSON returned by newer SDK versions.
		auto result = std::make_unique<bdDataCenterPreferences>(datacenters);
		auto reply = server->create_reply(this->task_id());
		reply.add(result);
		reply.send();
	}

	void bdAsyncMatchMaking::qosHostsReply(service_server* server, byte_buffer* buffer) const
	{
		const auto report = read_qos_report(buffer);
		const auto measured = record_local_qos_report(server->user_id(), report);
		server->create_reply(this->task_id(), measured ? BD_NO_ERROR : BD_SERVICE_NOT_AVAILABLE).send();
	}

	void bdAsyncMatchMaking::initiateDCQoS(service_server* server, byte_buffer* buffer) const
	{
		std::string request;
		if (!buffer->read_string(&request, 4096) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Malformed DC QoS request");
		rapidjson::Document json;
		json.Parse(request.data(), request.size());
		if (json.HasParseError() || !json.IsObject() || !json.HasMember("qos_build_name") || !json["qos_build_name"].IsString() ||
			!json.HasMember("qos_build_name_context") || !json["qos_build_name_context"].IsString())
			throw std::runtime_error("Invalid DC QoS build request");
		auto result = std::make_unique<bdStringResult>(local_qos_configuration(server->user_id()));
		auto reply = server->create_reply(this->task_id());
		reply.add(result);
		reply.send();
	}

	void bdAsyncMatchMaking::getPreferredRelay(service_server* server, byte_buffer* buffer) const
	{
		std::string build, context;
		if (!buffer->read_string(&build, 128) || !buffer->read_string(&context, 32) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Invalid preferred relay request");
		if (context != "udprelay" || build != "iw8_udprelay-all-ship-prod-20190829124720076798")
		{
			server->create_reply(this->task_id(), BD_SERVICE_NOT_AVAILABLE).send();
			return;
		}
		auto result = std::make_unique<bdStringResult>(discover_relay(server->user_id(), server->title_id()));
		auto reply = server->create_reply(this->task_id());
		reply.add(result);
		reply.send();
	}

	void bdAsyncMatchMaking::getClientAuthToken(service_server* server, byte_buffer* buffer) const
	{
		if (!buffer->has_only_zero_padding()) throw std::runtime_error("Malformed relay credential request");
		auto token = std::make_unique<bdFileData>(relay_tokens().issue(server->user_id(), static_cast<uint64_t>(time(nullptr))));
		auto reply = server->create_reply(this->task_id());
		reply.add(token);
		reply.send();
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
