#include <std_include.hpp>
#include "relay_server.hpp"
#include "../relay_tokens.hpp"
#include "../trace.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		using clock_type = std::chrono::steady_clock;
		std::string random_data(size_t size)
		{
			std::string data(size, 0);
			utils::cryptography::random::get_data(data.data(), size);
			return data;
		}

		template<typename T> std::string packed(T value)
		{
			return {reinterpret_cast<const char*>(&value), sizeof(value)};
		}

		template<typename T> T unpack(const std::string& packet, size_t offset)
		{
			T value{};
			if (offset > packet.size() || sizeof(value) > packet.size() - offset) throw std::runtime_error("Truncated relay field");
			memcpy(&value, packet.data() + offset, sizeof(value));
			return value;
		}

		std::string mac(const std::string& key, const std::string& bytes)
		{
			std::string result(32, 0);
			unsigned long size = 32;
			if (hmac_memory(find_hash("sha256"), reinterpret_cast<const unsigned char*>(key.data()), static_cast<unsigned long>(key.size()),
				reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<unsigned long>(bytes.size()), reinterpret_cast<unsigned char*>(result.data()), &size) != CRYPT_OK)
				throw std::runtime_error("Relay HMAC failed");
			return result;
		}

		std::string derive(const std::string& material, const char (&label)[21], size_t length)
		{
			const auto key = mac(std::string(32, 0), material);
			const std::string info(label, sizeof(label));
			auto result = mac(key, info + char(1));
			if (length > result.size()) result += mac(key, result + info + char(2));
			return result.substr(0, length);
		}

		bool matches(const std::string& a, const std::string& b)
		{
			if (a.size() != b.size()) return false;
			unsigned diff{};
			for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
			return diff == 0;
		}

		std::string tag(const std::string& key, const std::string& body, uint32_t seq)
		{
			return mac(key, body + packed(seq)).substr(0, 16);
		}

		std::string encrypted_join(const std::string& key, std::string plain)
		{
			const auto nonce = random_data(12);
			std::string cipher(plain.size(), 0), auth(16, 0);
			unsigned long length = 16;
			if (gcm_memory(find_cipher("aes"), reinterpret_cast<const unsigned char*>(key.data()), 16,
				reinterpret_cast<const unsigned char*>(nonce.data()), 12, nullptr, 0,
				reinterpret_cast<unsigned char*>(plain.data()), static_cast<unsigned long>(plain.size()),
				reinterpret_cast<unsigned char*>(cipher.data()), reinterpret_cast<unsigned char*>(auth.data()), &length, GCM_ENCRYPT) != CRYPT_OK || length != 16)
				throw std::runtime_error("Relay join encryption failed");
			return char(1) + nonce + cipher + auth;
		}

		struct grant { uint64_t user; uint32_t title; std::string secret; clock_type::time_point expires; };
		struct association
		{
			uint32_t route{}, received{}, sent{};
			std::string verify, incoming, outgoing, init, ack;
			bool established{};
			clock_type::time_point expires;
		};

		struct relay
		{
			SOCKET socket = INVALID_SOCKET;
			std::string addr;
			uint64_t id{};
			uint32_t next_route{};
			std::map<std::string, grant> grants;
			std::map<uint16_t, association> peers;
			std::mutex mutex;

			void open()
			{
				if (socket != INVALID_SOCKET) return;
				sockaddr_in local{};
				local.sin_family = AF_INET;
				local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
				auto fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
				int size = sizeof(local);
				u_long mode = 1;
				if (fd == INVALID_SOCKET || bind(fd, reinterpret_cast<sockaddr*>(&local), size) || getsockname(fd, reinterpret_cast<sockaddr*>(&local), &size) || ioctlsocket(fd, FIONBIO, &mode))
				{
					if (fd != INVALID_SOCKET) closesocket(fd);
					throw std::runtime_error("Could not open local UDP relay");
				}
				addr = packed(local.sin_addr.s_addr) + packed(ntohs(local.sin_port));
				id = unpack<uint64_t>(random_data(8), 0) | 1;
				socket = fd;
			}

			std::string handle(const std::string& packet, uint16_t port)
			{
				if (packet.size() < 23) return {};
				const auto body = packet.substr(0, packet.size() - 16);
				const auto signature = packet.substr(body.size());
				const auto seq = unpack<uint16_t>(body, 5);
				const auto route = unpack<uint32_t>(body, 1);
				auto peer = peers.find(port);
				if (body.size() == 242 && !route && !seq && body[7] == 2 && body[8] == 1 && body[69] == 1)
				{
					const auto client = relay_tokens().authenticate(body.substr(9, 56), time(nullptr));
					const auto grant_it = grants.find(body.substr(70, 52));
					if (!client || grant_it == grants.end() || grant_it->second.user != client->user || grant_it->second.expires <= clock_type::now()) return {};
					const auto& credential = grant_it->second;
					const auto client_nonce = body.substr(122, 16);
					const auto secrets = client->secret + credential.secret;
					const auto init_key = derive(secrets + client_nonce, "GceTGCsU2PYWfEYWJ0wA", 16);
					if (!matches(signature, tag(init_key, body, 0))) return {};
					if (peer != peers.end() && peer->second.init == packet) return peer->second.ack;
					if (peer == peers.end() && peers.size() >= 64) return {};
					const auto server_nonce = random_data(16);
					const auto keys = derive(packed(credential.title) + packed(client->user) + secrets + client_nonce + server_nonce, "atOnU0BTUtmM0ju414F7", 48);
					association a;
					a.route = ++next_route;
					a.verify = random_data(16);
					a.outgoing = keys.substr(0, 16);
					a.incoming = keys.substr(32, 16);
					a.init = packet;
					a.expires = clock_type::now() + std::chrono::seconds(60);
					const auto join = encrypted_join(keys.substr(16, 16), random_data(16) + a.verify + packed(id) + packed(a.route) + random_data(8) + addr);
					const auto ack = char(2) + packed(uint32_t{}) + packed(uint16_t{}) + client_nonce + server_nonce + join;
					a.ack = ack + tag(a.outgoing, ack, 0);
					peers[port] = a;
					trace_service(145, 24, packet.size(), "relay-init-authenticated");
					return a.ack;
				}
				if (peer == peers.end()) { trace_service(145, 24, packet.size(), "relay-unassociated"); return {}; }
				auto& a = peer->second;
				if (route != a.route || a.expires <= clock_type::now()) return {};
				uint32_t counter = (a.received & 0xffff0000u) | seq;
				if (counter < a.received && a.received - counter > 32768) counter += 65536;
				if (counter <= a.received || !matches(signature, tag(a.incoming, body, counter))) return {};
				uint8_t response_type{};
				std::string payload;
				if (body[0] == 3 && body.size() == 23 && matches(body.substr(7), a.verify))
				{
					response_type = 4;
					a.established = true;
					trace_service(145, 24, packet.size(), "relay-verification-accepted");
				}
				else if (a.established && body[0] == 6 && body.size() == 16) { response_type = 6; payload = body.substr(7); }
				else return {};
				a.received = counter;
				a.expires = clock_type::now() + std::chrono::seconds(60);
				const auto response = char(response_type) + packed(route) + packed(static_cast<uint16_t>(++a.sent)) + payload;
				return response + tag(a.outgoing, response, a.sent);
			}
		};
		relay& local() { static relay instance; return instance; }
	}

	std::string discover_relay(uint64_t user, uint32_t title)
	{
		auto& r = local();
		std::lock_guard lock(r.mutex);
		r.open();
		const auto now = clock_type::now();
		std::erase_if(r.grants, [now](const auto& entry) { return entry.second.expires <= now; });
		if (r.grants.size() >= 256) throw std::runtime_error("Relay credential limit reached");
		const auto opaque = random_data(52), secret = random_data(16);
		r.grants.emplace(opaque, grant{user, title, secret, now + std::chrono::hours(1)});
		const auto token = utils::cryptography::base64::encode(char(1) + opaque + secret + r.addr + packed(r.id));
		return "{\"datacenter\":\"local\",\"server_info\":\"{\\\"relay_auth_token\\\":\\\"" + token + "\\\"}\"}";
	}

	void frame_relay()
	{
		auto& r = local();
		std::lock_guard lock(r.mutex);
		if (r.socket == INVALID_SOCKET) return;
		const auto now = clock_type::now();
		std::erase_if(r.peers, [now](const auto& entry) { return entry.second.expires <= now; });
		for (unsigned i = 0; i < 32; ++i)
		{
			char bytes[1500];
			sockaddr_in client{};
			int size = sizeof(client);
			const auto count = recvfrom(r.socket, bytes, sizeof(bytes), 0, reinterpret_cast<sockaddr*>(&client), &size);
			if (count == SOCKET_ERROR) break;
			if (client.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) continue;
			const auto response = r.handle(std::string(bytes, count), client.sin_port);
			if (!response.empty()) sendto(r.socket, response.data(), static_cast<int>(response.size()), 0, reinterpret_cast<sockaddr*>(&client), size);
		}
	}

	void stop_relay()
	{
		auto& r = local();
		std::lock_guard lock(r.mutex);
		if (r.socket != INVALID_SOCKET) closesocket(r.socket);
		r.socket = INVALID_SOCKET;
		r.grants.clear();
		r.peers.clear();
	}
}
