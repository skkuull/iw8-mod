#pragma once
#include "tcp_server.hpp"
#include "service_server.hpp"
#include "../service.hpp"

namespace demonware
{
	class lobby_server final : public tcp_server, public service_server
	{
	public:
		lobby_server(std::string name);

		void send_reply(reply* value) override;
		crypto_state& crypto() override;
		matchmaking_player& player() override { return current_->player; }
		uint32_t title_id() const override { return current_->title; }
		uint64_t user_id() const override;

	private:
		struct connection
		{
			std::string input;
			crypto_state crypto;
			matchmaking_player player;
			uint64_t user_id{};
			uint32_t title{};
			bool header_received{};
		};

		std::unordered_map<SOCKET, connection> connections_;
		std::map<uint8_t, std::unique_ptr<service>> services_;
		connection* current_{};

		template <typename T>
		void register_service()
		{
			auto new_service = std::make_unique<T>();
			this->services_[new_service->id()] = std::move(new_service);
		}

		void handle(SOCKET socket, const std::string& data) override;
		void on_disconnect(SOCKET socket) override;
		void header(connection& state, const std::string& data);
		void authenticate(connection& state, const std::string& data);
		void service(connection& state, const std::string& data);
		void call_service(uint8_t id, const std::string& data);
	};
}
