#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdREST.hpp"
#include "../protobuf.hpp"
#include "../account.hpp"
#include <utils/io.hpp>

namespace demonware
{
	namespace
	{
		class rest_result final : public bdTaskResult
		{
		public:
			rest_result(unsigned status, std::string body) : status_(status), body_(std::move(body)) {}
			void serialize(byte_buffer* buffer) override
			{
				std::string header, content_type;
				protobuf::number(header, 1, status_);
				protobuf::bytes(content_type, 1, "Content-Type");
				protobuf::bytes(content_type, 2, "application/json");
				protobuf::bytes(header, 6, content_type);
				protobuf::number(header, 302, 1); // JSON response body format
				protobuf::number(header, 400, 0);
				protobuf::bytes(header, 1000, {});
				// bdRESTResponseMessage::initFromBuffer: version, header blob,
				// has-body flag, then a separate body blob (not a struct HTTP reply).
				buffer->write_uint32(1);
				buffer->write_blob(header);
				buffer->write_bool(true);
				buffer->write_blob(body_);
			}
		private:
			unsigned status_;
			std::string body_;
		};

		void respond(service_server* server, uint8_t task, unsigned status, std::string body)
		{
			auto result = std::make_unique<rest_result>(status, std::move(body));
			auto reply = server->create_reply(task);
			reply.add(result);
			reply.send();
		}
	}

	bdREST::bdREST() : service(255, "bdREST")
	{
		this->register_task(10, &bdREST::request);
	}

	void bdREST::request(service_server* server, byte_buffer* buffer) const
	{
		uint32_t version{};
		std::string data, request_body;
		bool has_body{};
		if (!buffer->read_uint32(&version) || version != 1 || !buffer->read_blob(&data, 1048576) ||
			!buffer->read_bool(&has_body) || !buffer->read_blob(&request_body, 1048576) ||
			(!has_body && !request_body.empty()) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Malformed REST request envelope");
		const protobuf::message request(data);
		const protobuf::message routing(request.string(1));
		const auto service_name = routing.string(300);
		auto url = request.string(11);
		if (url.size() > 8192) throw std::runtime_error("REST URL too long");
		const auto query = url.find('?');
		url.resize(query == std::string::npos ? url.size() : query);
		const auto user = "bnet-" + std::to_string(server->user_id());
		uint64_t method{};
		for (const auto& field : request.fields()) if (field.tag == 10 && field.wire == 0) method = field.number;
		if (service_name == "UserPresence" && method == 0x505554 && url == "/v2/users/" + user + "/presence/")
		{
			rapidjson::Document presence;
			presence.Parse(request_body.data(), request_body.size());
			if (!has_body || presence.HasParseError() || !presence.IsObject() ||
				!presence.HasMember("online") || !presence["online"].IsBool() ||
				!presence.HasMember("platform") || !presence["platform"].IsString())
				throw std::runtime_error("Malformed presence update");
			if (!utils::io::write_file((storage_path() / "social" / "presence.json").string(), request_body))
				throw std::runtime_error("Could not save presence update");
			respond(server, this->task_id(), 200, "{\"errorUsers\":[]}");
			return;
		}
		if (method != 0x474554)
		{
			respond(server, this->task_id(), 501, "{\"error\":{\"name\":\"Error:ServerError:NotImplemented\"}}");
			return;
		}

		std::string body;
		std::filesystem::path saved;
		if (service_name == "UserLists")
		{
			const auto prefix = "/v1/user/" + user + "/list/";
			if (url.starts_with(prefix))
			{
				const auto name = url.substr(prefix.size());
				if (name == "recentPlayers/" || name == "blocklistPlayers/" || name == "mutedPlayers/")
				{
					body = "{\"pageToken\":\"\",\"userList\":[]}";
					saved = storage_path() / "social" / (name.substr(0, name.size() - 1) + ".json");
				}
			}
		}
		else if (service_name == "Friends" && (url == "/v1/friends/" + user + "/" || url == "/v1/friends/" + user + "/pending/"))
		{
			body = "{\"context\":\"5800\",\"page\":\"\",\"users\":[]}";
			saved = storage_path() / "social" / (url.ends_with("/pending/") ? "pending.json" : "friends.json");
		}
		if (body.empty())
		{
			respond(server, this->task_id(), 404, "{\"error\":{\"name\":\"Error:ClientError:NotFound\"}}");
			return;
		}
		if (!saved.empty() && std::filesystem::exists(saved))
		{
			if (std::filesystem::file_size(saved) > 1048576 || !utils::io::read_file(saved.string(), &body))
				throw std::runtime_error("Could not read social state");
			rapidjson::Document json;
			json.Parse(body.data(), body.size());
			if (json.HasParseError() || !json.IsObject()) throw std::runtime_error("Invalid saved social state");
		}
		respond(server, this->task_id(), 200, std::move(body));
	}
}
