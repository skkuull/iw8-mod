#include <std_include.hpp>
#include "stun_listener.hpp"
#include "stun_server.hpp"
#include "qos_server.hpp"
#include "nat_traversal.hpp"
#include "../trace.hpp"

namespace demonware
{
	void stun_listener::start()
	{
		if (socket_ != INVALID_SOCKET) return;
		WSADATA data{};
		if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("Could not initialize local STUN sockets");
		winsock_ = true;
		socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		address_ = {};
		address_.sin_family = AF_INET;
		address_.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		u_long nonblocking = 1;
		int length = sizeof(address_);
		if (socket_ == INVALID_SOCKET || bind(socket_, reinterpret_cast<sockaddr*>(&address_), sizeof(address_)) == SOCKET_ERROR ||
			getsockname(socket_, reinterpret_cast<sockaddr*>(&address_), &length) == SOCKET_ERROR ||
			ioctlsocket(socket_, FIONBIO, &nonblocking) == SOCKET_ERROR)
		{
			this->stop();
			throw std::runtime_error("Could not bind local STUN endpoint");
		}
	}

	void stun_listener::stop()
	{
		if (socket_ != INVALID_SOCKET) closesocket(socket_);
		socket_ = INVALID_SOCKET;
		if (winsock_) WSACleanup();
		winsock_ = false;
	}

	void stun_listener::frame()
	{
		if (socket_ == INVALID_SOCKET) return;
		for (unsigned i = 0; i < 32; ++i)
		{
			char data[2048];
			sockaddr_in client{};
			int length = sizeof(client);
			const auto size = recvfrom(socket_, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&client), &length);
			if (size == SOCKET_ERROR) return;
			if (length != sizeof(client) || client.sin_family != AF_INET) continue;
			const std::string packet(data, size);
			if (size > 0 && static_cast<uint8_t>(data[0]) == 10)
			{
				capture_service_request(0, 10, packet);
				const auto introduction = introduce_peer(packet, client);
				if (introduction && is_local_qos_endpoint(introduction->target))
				{
					const auto& forwarded = introduction->packet;
					const auto sent = sendto(socket_, forwarded.data(), static_cast<int>(forwarded.size()), 0,
						reinterpret_cast<const sockaddr*>(&introduction->target), sizeof(introduction->target));
					trace_service(0, 10, packet.size(), sent == forwarded.size() ? "nat-peer-introduced" : "nat-peer-send-error");
				}
				else trace_service(0, 10, packet.size(), "nat-peer-rejected");
				continue;
			}
			const auto reply = stun_server::response(packet, client, address_);
			if (reply.empty()) continue;
			if (sendto(socket_, reply.data(), static_cast<int>(reply.size()), 0, reinterpret_cast<const sockaddr*>(&client), length) == SOCKET_ERROR)
				trace_service(0, 0, reply.size(), "stun-send-error");
		}
	}
}
