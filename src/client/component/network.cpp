#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "network.hpp"

#include "game/game.hpp"

#include "command.hpp"
#include "console.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace network
{
	namespace
	{
		// Address types as Sys_SendPacket / Sys_GetPacket use them:
		// 2 is what packets from the IP socket are tagged with (sending to it broadcasts),
		// 3 goes through a Demonware address handle, 4 is a plain unicast on the IP socket
		constexpr auto address_type_broadcast = game::NA_BROADCAST;
		constexpr auto address_type_handle = game::NA_IP;
		constexpr auto address_type_socket = game::NA_RAW;

		utils::hook::detour sys_verify_packet_checksum_hook;

		std::unordered_map<std::string, callback>& get_callbacks()
		{
			static std::unordered_map<std::string, callback> callbacks{};
			return callbacks;
		}

		bool is_ip_address(const game::netadr_t& a)
		{
			return a.type == address_type_broadcast || a.type == address_type_handle || a.type == address_type_socket;
		}

		bool handle_command(game::netadr_t* address, const char* command, game::msg_t* message)
		{
			const auto cmd_string = utils::string::to_lower(command);
			auto& callbacks = get_callbacks();
			const auto handler = callbacks.find(cmd_string);
			const auto offset = cmd_string.size() + 5;
			if (message->cursize < 0 || static_cast<size_t>(message->cursize) < offset || handler == callbacks.end())
			{
				return false;
			}

			const std::string_view data(reinterpret_cast<const char*>(message->data) + offset, message->cursize - offset);

			console::debug("[network] handling command \"%s\"\n", cmd_string.data());

			try
			{
				handler->second(*address, data);
			}
			catch (const std::exception& e)
			{
				console::error("[network] error handling \"%s\": %s\n", cmd_string.data(), e.what());
			}

			return true;
		}

		bool cl_dispatch_connectionless_packet_stub(const int local_client_num, game::netadr_t* from, game::msg_t* msg, const int time)
		{
			if (handle_command(from, game::Cmd_Argv(0), msg))
			{
				return true;
			}

			return utils::hook::invoke<bool>(0x1415E8AC0, local_client_num, from, msg, time); // CL_DispatchConnectionlessPacket
		}

		bool sys_verify_packet_checksum_stub(unsigned char* data, int* size)
		{
			const auto received_size = *size;
			if (sys_verify_packet_checksum_hook.invoke<bool>(data, size))
			{
				return true;
			}

			const auto is_connectionless = received_size > 4 && received_size <= static_cast<int>(max_packet_size)
				&& *reinterpret_cast<const int*>(data) == -1;
			if (!is_connectionless)
			{
				return false;
			}

			const auto trailer_size = 3;
			std::memset(data + received_size, 0, trailer_size);
			*size = received_size;
			return true;
		}

		int get_protocol_version_stub()
		{
			return PROTOCOL;
		}
	}

	void on(const std::string& command, const callback& callback)
	{
		get_callbacks()[utils::string::to_lower(command)] = callback;
	}

	void send(const game::netadr_t& address, const std::string& command, const std::string& data, const char separator)
	{
		std::string packet = "\xFF\xFF\xFF\xFF";
		packet.append(command);
		packet.push_back(separator);
		packet.append(data);

		send_data(address, packet);
	}

	void send_data(const game::netadr_t& address, const std::string& data)
	{
		if (data.size() > max_packet_size)
		{
			console::error("[network] packet of %zu bytes is too large\n", data.size());
			return;
		}

		auto target = address;
		if (is_ip_address(target))
		{
			// send straight to the address on the IP socket
			target.type = address_type_socket;
		}

		// the receiver dispatches it as a connectionless packet for its first local client
		target.localNetID = game::NS_CLIENT1;

		game::NET_SendPacket(game::NS_CLIENT1, static_cast<int>(data.size()), data.data(), &target, 0, nullptr);
	}

	bool resolve_address(const std::string& str, game::netadr_t* address)
	{
		auto host = str;
		auto port = get_port();

		if (const auto pos = str.find_last_of(':'); pos != std::string::npos)
		{
			host = str.substr(0, pos);
			port = static_cast<uint16_t>(std::strtoul(str.substr(pos + 1).data(), nullptr, 10));
		}

		if (host.empty() || !port)
		{
			return false;
		}

		addrinfo hints{};
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;

		addrinfo* result = nullptr;
		if (getaddrinfo(host.data(), nullptr, &hints, &result) != 0 || !result)
		{
			return false;
		}

		const auto* in = reinterpret_cast<const sockaddr_in*>(result->ai_addr);

		*address = {};
		address->type = address_type_socket;
		std::memcpy(address->ip, &in->sin_addr, sizeof(address->ip));
		address->port = port;
		address->localNetID = game::NS_CLIENT1;
		address->addrHandleIndex = 0xFFFFFFFF;

		freeaddrinfo(result);
		return true;
	}

	bool are_addresses_equal(const game::netadr_t& a, const game::netadr_t& b)
	{
		if (is_ip_address(a) && is_ip_address(b))
		{
			return std::memcmp(a.ip, b.ip, sizeof(a.ip)) == 0 && a.port == b.port;
		}

		return a.type == b.type && a.port == b.port;
	}

	const char* net_adr_to_string(const game::netadr_t& a)
	{
		if (a.type == game::NA_LOOPBACK)
		{
			return "loopback";
		}

		if (!is_ip_address(a))
		{
			return "bad";
		}

		return utils::string::va("%u.%u.%u.%u:%u", a.ip[0], a.ip[1], a.ip[2], a.ip[3], a.port);
	}

	uint16_t get_port()
	{
		sockaddr_in address{};
		int length = sizeof(address);

		if (!*game::ip_socket || getsockname(*game::ip_socket, reinterpret_cast<sockaddr*>(&address), &length) == SOCKET_ERROR)
		{
			return 0;
		}

		return ntohs(address.sin_port);
	}

	namespace
	{
		SOCKET open_ip_socket_stub(const char* ip, const int port)
		{
			const auto default_port = 26016;
			static const auto* net_port = game::Dvar_RegisterInt("net_port", default_port, 1, std::numeric_limits<uint16_t>::max(),
				game::DVAR_FLAG_NONE, "UDP port of the game");

			command::set_startup_variable("net_port");

			const auto retry = port - default_port;
			return game::UDP_OpenSocket(ip, net_port->current.integer + retry);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// intercept connectionless packet handling
			utils::hook::call(0x1415E12C7, cl_dispatch_connectionless_packet_stub);

			utils::hook::call(0x1413E12F3, open_ip_socket_stub);

			sys_verify_packet_checksum_hook.create(game::Sys_VerifyPacketChecksum, sys_verify_packet_checksum_stub);

			utils::hook::jump(game::GetProtocolVersion, get_protocol_version_stub);
		}
	};
}

REGISTER_COMPONENT(network::component)
