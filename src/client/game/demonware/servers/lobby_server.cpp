#include <std_include.hpp>
#include "../dw_include.hpp"
#include "lobby_server.hpp"
#include "../account.hpp"
#include "../services.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		uint32_t read32(const std::string& data, const size_t offset)
		{
			if (offset > data.size() || data.size() - offset < 4) throw std::runtime_error("Truncated integer");
			uint32_t result;
			memcpy(&result, data.data() + offset, 4);
			return result;
		}

		class bit_reader
		{
		public:
			explicit bit_reader(const std::string& data) : data_(data) {}

			uint32_t read(const size_t count)
			{
				if (count > 32 || bit_ + count > data_.size() * 8) throw std::runtime_error("Truncated authentication blob");
				uint32_t result{};
				for (size_t i = 0; i < count; ++i, ++bit_)
				{
					result |= ((static_cast<uint8_t>(data_[bit_ / 8]) >> (bit_ % 8)) & 1u) << i;
				}
				return result;
			}

			void skip(const size_t count)
			{
				for (size_t i = 0; i < count; ++i) this->read(8);
			}

		private:
			const std::string& data_;
			size_t bit_{};
		};
	}

	lobby_server::lobby_server(std::string name) : tcp_server(std::move(name))
	{
		this->register_service<bdAnticheat>();
		this->register_service<bdAsyncMatchMaking>();
		this->register_service<bdBandwidthTest>();
		this->register_service<bdCMail>();
		this->register_service<bdContentStreaming>();
		this->register_service<bdCounter>();
		this->register_service<bdDML>();
		this->register_service<bdEventLog>();
		this->register_service<bdFacebook>();
		this->register_service<bdGroup>();
		this->register_service<bdLeague>();
		this->register_service<bdLeague2>();
		this->register_service<bdMarketingComms>();
		this->register_service<bdMarketplace>();
		this->register_service<bdMatchMaking>();
		this->register_service<bdPresence>();
		this->register_service<bdProfiles>();
		this->register_service<bdPublisherVariables>();
		this->register_service<bdReward>();
		this->register_service<bdRichPresence>();
		this->register_service<bdStats>();
		this->register_service<bdStats2>();
		this->register_service<bdStats3>();
		this->register_service<bdStorage>();
		this->register_service<bdObjectStore>();
		this->register_service<bdAchievementsEngine>();
		this->register_service<bdABTesting>();
		this->register_service<bdMessaging>();
		this->register_service<bdREST>();
		this->register_service<bdTeams>();
		this->register_service<bdTitleUtilities>();
		this->register_service<bdUserGroups>();
	}

	crypto_state& lobby_server::crypto() { return current_->crypto; }
	uint64_t lobby_server::user_id() const { return current_->user_id; }
	void lobby_server::send_reply(reply* value) { if (value) this->send(value->data()); }
	void lobby_server::on_disconnect(const SOCKET socket) { this->connections_.erase(socket); }

	// bdLobbyConnectionCrypto210: acknowledge the client header and remember the transcript.
	void lobby_server::header(connection& state, const std::string& data)
	{
		if (read32(data, 0) != 200 || read32(data, 4) != 200 || read32(data, 8) > 210 || read32(data, 12) < 210)
			throw std::runtime_error("Unsupported lobby protocol");

		state.crypto.transcript = data.substr(8);

		byte_buffer reply;
		reply.set_use_data_types(false);
		reply.write_uint32(22);
		reply.write_ubyte(0xAB);
		reply.write_ubyte(0x81);
		reply.write_uint32(210);
		std::string nonce(16, '\0');
		utils::cryptography::random::get_data(nonce.data(), nonce.size());
		reply.write(nonce);

		state.crypto.transcript += reply.get_buffer();
		state.header_received = true;
		this->send(reply.get_buffer());
		console::demonware("[lobby] protocol 210 negotiation completed\n");
	}

	// Verify the client challenge proof and, if it matches, switch the connection to encrypted traffic.
	void lobby_server::authenticate(connection& state, const std::string& data)
	{
		if (data.size() < 14 || static_cast<uint8_t>(data[4]) != 0xAB || static_cast<uint8_t>(data[5]) != 0x82)
			throw std::runtime_error("Expected lobby authentication");

		const auto blob = data.substr(6, data.size() - 14);
		bit_reader reader(blob);
		if (reader.read(8) != 7 || reader.read(1) != 1 || reader.read(5) != 8) throw std::runtime_error("Invalid authentication blob header");
		const auto title = reader.read(32);
		if (reader.read(5) != 8) throw std::runtime_error("Invalid IV field");
		reader.read(32); // iv seed
		reader.skip(128); // issued auth ticket

		state.user_id = get_user_id();
		state.title = title;
		state.crypto.session_key = get_session_key();
		state.crypto.transcript += data.substr(0, data.size() - 8);
		derive_keys(state.crypto);

		if (state.crypto.client_response != data.substr(data.size() - 8))
			throw std::runtime_error("Lobby challenge verification failed");

		this->send(std::string("\x0A\x00\x00\x00\xAB\x83", 6) + state.crypto.response);
		state.crypto.authenticated = true;
		console::demonware("[lobby] verified authentication for %llu\n", state.user_id);
	}

	// Decrypt and authenticate an encrypted service frame, then dispatch it.
	void lobby_server::service(connection& state, const std::string& data)
	{
		if (data.size() < 50 || static_cast<uint8_t>(data[4]) != 0xAB || static_cast<uint8_t>(data[5]) != 0x85 || (data.size() - 34) % 16)
			throw std::runtime_error("Malformed encrypted lobby frame");

		const auto sequence = read32(data, 6);
		if (sequence != state.crypto.receive_sequence + 1) throw std::runtime_error("Invalid lobby sequence");

		const auto hash = utils::cryptography::hmac_sha1::compute(data.substr(0, data.size() - 8), state.crypto.receive_hmac_key);
		if (hash.substr(0, 8) != data.substr(data.size() - 8)) throw std::runtime_error("Lobby frame authentication failed");

		const auto clear = utils::cryptography::aes::decrypt(data.substr(26, data.size() - 34), data.substr(10, 16), state.crypto.decrypt_key);
		const auto size = read32(clear, 0);
		if (clear.size() < 6 || static_cast<uint8_t>(clear[4]) != 0x86 || size < 1 || size > clear.size() - 5)
			throw std::runtime_error("Invalid lobby service payload");

		state.crypto.receive_sequence = sequence;
		this->call_service(static_cast<uint8_t>(clear[5]), clear.substr(6, size - 1));
	}

	void lobby_server::call_service(const uint8_t id, const std::string& data)
	{
		const auto it = this->services_.find(id);
		if (it == this->services_.end())
		{
			byte_buffer buffer(data);
			uint8_t task{};
			buffer.read_ubyte(&task);
			capture_service_request(id, task, data);
			trace_service(id, task, data.size(), "missing-service");
			console::demonware("[lobby] no service '%u' (task %u)\n", id, task);
			this->create_reply(task, game::demonware::BD_SERVICE_NOT_AVAILABLE).send();
			return;
		}

		it->second->exec_task(this, data);
	}

	void lobby_server::handle(const SOCKET socket, const std::string& data)
	{
		auto& state = this->connections_[socket];
		this->current_ = &state;
		try
		{
			if (data.size() > 1048576 || state.input.size() > 1048576 - data.size()) throw std::runtime_error("Lobby input limit exceeded");
			state.input += data;
			for (;;)
			{
				const size_t size = state.header_received ? (state.input.size() < 4 ? 4 : size_t(read32(state.input, 0)) + 4) : 28;
				if (size > 1048576) throw std::runtime_error("Lobby frame too large");
				if (state.input.size() < size) break;

				const auto packet = state.input.substr(0, size);
				state.input.erase(0, size);

				if (!state.header_received) this->header(state, packet);
				else if (size == 4) this->send(std::string(4, '\0'));
				else if (!state.crypto.authenticated) this->authenticate(state, packet);
				else this->service(state, packet);
			}
		}
		catch (const std::exception& error)
		{
			console::demonware("[lobby] closed connection: %s\n", error.what());
			state.crypto.authenticated = false;
			state.input.clear();
			this->close_connection();
		}

		this->current_ = nullptr;
	}
}
