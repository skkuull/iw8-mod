#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdREST.hpp"
#include "../protobuf.hpp"

namespace demonware
{
	namespace
	{
		constexpr uint64_t method_get = 0x474554; // "GET"
		constexpr uint64_t method_put = 0x505554; // "PUT"

		class rest_result final : public bdTaskResult
		{
		public:
			rest_result(const unsigned status, std::string body) : status_(status), body_(std::move(body))
			{
			}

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

				// bdRESTResponseMessage::initFromBuffer: version, header blob, has-body flag, body blob
				buffer->write_uint32(1);
				buffer->write_blob(header);
				buffer->write_bool(true);
				buffer->write_blob(body_);
			}

		private:
			unsigned status_;
			std::string body_;
		};

		// there is no social backend, so friends, presence and the player lists are all empty
		std::pair<unsigned, std::string> get_response(const std::string& service_name, const uint64_t method, const std::string& url, const std::string& user)
		{
			if (service_name == "UserPresence" && method == method_put && url == "/v2/users/" + user + "/presence/")
			{
				return {200, R"({"errorUsers":[]})"};
			}

			if (method != method_get)
			{
				return {501, R"({"error":{"name":"Error:ServerError:NotImplemented"}})"};
			}

			if (service_name == "UserLists")
			{
				const auto prefix = "/v1/user/" + user + "/list/";
				for (const auto* list : {"recentPlayers/", "blocklistPlayers/", "mutedPlayers/"})
				{
					if (url == prefix + list)
					{
						return {200, R"({"pageToken":"","userList":[]})"};
					}
				}
			}

			if (service_name == "Friends" && (url == "/v1/friends/" + user + "/" || url == "/v1/friends/" + user + "/pending/"))
			{
				return {200, R"({"context":"5800","page":"","users":[]})"};
			}

			return {404, R"({"error":{"name":"Error:ClientError:NotFound"}})"};
		}
	}

	bdREST::bdREST() : service(255, "bdREST")
	{
		this->register_task(10, &bdREST::request);
	}

	void bdREST::request(service_server* server, byte_buffer* buffer) const
	{
		uint32_t version{};
		std::string data, body;
		bool has_body{};
		if (!buffer->read_uint32(&version) || !buffer->read_blob(&data) || !buffer->read_bool(&has_body) || !buffer->read_blob(&body))
		{
			throw std::runtime_error("Malformed REST request");
		}

		const protobuf::message request(data);
		const protobuf::message routing(request.string(1));

		uint64_t method{};
		for (const auto& field : request.fields())
		{
			if (field.tag == 10 && field.wire == 0)
			{
				method = field.number;
			}
		}

		auto url = request.string(11);
		url.resize(std::min(url.find('?'), url.size()));

		const auto user = "bnet-" + std::to_string(server->user_id());
		auto [status, response] = get_response(routing.string(300), method, url, user);

		auto result = std::make_unique<rest_result>(status, std::move(response));
		auto reply = server->create_reply(this->task_id());
		reply.add(result);
		reply.send();
	}
}
