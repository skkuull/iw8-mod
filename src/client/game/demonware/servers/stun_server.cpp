#include <std_include.hpp>
#include "../dw_include.hpp"

#include "stun_server.hpp"

#include "../byte_buffer.hpp"
#include "../trace.hpp"

namespace demonware
{
	namespace
	{
		sockaddr_in mapped_address(const udp_server::endpoint_data& endpoint)
		{
			sockaddr_in address{};
			int size = sizeof(address);
			if (getsockname(endpoint.socket, reinterpret_cast<sockaddr*>(&address), &size) == SOCKET_ERROR)
				throw std::runtime_error("Could not inspect STUN client socket");
			if (address.sin_addr.s_addr == INADDR_ANY)
			{
				char hostname[256]{};
				addrinfo hints{}, *results{};
				hints.ai_family = AF_INET;
				hints.ai_socktype = SOCK_DGRAM;
				if (gethostname(hostname, sizeof(hostname)) == 0 && getaddrinfo(hostname, nullptr, &hints, &results) == 0)
				{
					for (const auto* entry = results; entry; entry = entry->ai_next)
					{
						if (entry->ai_family != AF_INET || entry->ai_addrlen < sizeof(sockaddr_in)) continue;
						const auto ip = reinterpret_cast<const sockaddr_in*>(entry->ai_addr)->sin_addr.s_addr;
						if (ip != INADDR_ANY) { address.sin_addr.s_addr = ip; break; }
					}
					freeaddrinfo(results);
				}
				if (address.sin_addr.s_addr == INADDR_ANY) address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			}
			return address;
		}
	}

	void stun_server::handle(const endpoint_data& endpoint, const std::string& packet)
	{
		auto local = endpoint.address;
		local.sin_addr.s_addr = this->get_address();
		auto reply = response(packet, mapped_address(endpoint), local);
		if (!reply.empty()) this->send(endpoint, std::move(reply));
	}

	std::string stun_server::response(const std::string& packet, const sockaddr_in& client, const sockaddr_in& server)
	{
		uint8_t type{};
		uint16_t protocol{};

		byte_buffer buffer(packet);
		buffer.set_use_data_types(false);
		if (!buffer.read_ubyte(&type) || !buffer.read_uint16(&protocol)) return {};
		trace_service(0, type, packet.size(), ("stun-v" + std::to_string(protocol)).c_str());
		if ((protocol != 2 && protocol != 3) || (type != 30 && type != 20)) return {};
		const auto ip = client.sin_addr.s_addr;
		const auto port = ntohs(client.sin_port);
		buffer = byte_buffer();
		buffer.set_use_data_types(false);
		buffer.write_ubyte(type == 30 ? 31 : 21);
		buffer.write_uint16(type == 30 ? protocol : 2);
		buffer.write_uint32(ip); // external ip
		buffer.write_uint16(port);
		if (type == 30 && protocol >= 3)
		{
			buffer.write_uint32(ip ^ 0x2112A442u);
			buffer.write_uint16(port ^ 0x2112u);
		}

		if (type == 20)
		{
			buffer.write_uint32(server.sin_addr.s_addr);
			buffer.write_uint16(ntohs(server.sin_port));
		}
		return buffer.get_buffer();
	}
}
