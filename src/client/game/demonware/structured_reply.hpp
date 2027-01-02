#pragma once

#include "protobuf.hpp"
#include "servers/service_server.hpp"

namespace demonware
{
	class structured_result final : public bdTaskResult
	{
	public:
		explicit structured_result(std::string data) : data_(std::move(data)) {}
		void serialize(byte_buffer* buffer) override
		{
			buffer->write_struct(data_.data(), static_cast<int>(data_.size()));
		}
	private:
		std::string data_;
	};

	inline protobuf::message read_structured_request(byte_buffer* buffer, const size_t maximum = 1048576)
	{
		std::string data;
		if (!buffer->read_struct(&data, maximum) || !buffer->has_only_zero_padding())
			throw std::runtime_error("Malformed structured service request");
		return protobuf::message(data);
	}

	inline void send_structured_reply(service_server* server, const uint8_t task, std::string data)
	{
		auto result = std::make_unique<structured_result>(std::move(data));
		auto reply = server->create_reply(task);
		reply.add(result);
		reply.send_struct();
	}

	inline void send_http_reply(service_server* server, const uint8_t task, const std::string& body, const unsigned status = 200,
		const std::string& authorization = {})
	{
		std::string header, response;
		protobuf::bytes(header, 1, "Content-Length");
		protobuf::bytes(header, 2, std::to_string(body.size()));
		protobuf::bytes(response, 1, header);
		if (!authorization.empty())
		{
			header.clear();
			protobuf::bytes(header, 1, "Authorization");
			protobuf::bytes(header, 2, authorization);
			protobuf::bytes(response, 1, header);
		}
		protobuf::number(response, 2, status);
		protobuf::bytes(response, 3, body);
		send_structured_reply(server, task, std::move(response));
	}
}
