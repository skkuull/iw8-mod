#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>
#include <utils/thread.hpp>
#include <utils/memory.hpp>

#include "console.hpp"
#include "dvars.hpp"

#include "game/game.hpp"
#include "game/demonware/dw_include.hpp"
#include "game/demonware/signing.hpp"
#include "game/demonware/servers/lobby_server.hpp"
#include "game/demonware/servers/auth3_server.hpp"
#include "game/demonware/servers/stun_server.hpp"
#include "game/demonware/servers/stun_listener.hpp"
#include "game/demonware/servers/umbrella_server.hpp"
#include "game/demonware/servers/qos_server.hpp"
#include "game/demonware/servers/relay_server.hpp"
#include "game/demonware/servers/publisher_server.hpp"
#include "game/demonware/server_registry.hpp"

#define TCP_BLOCKING true
#define UDP_BLOCKING false

namespace demonware
{
	namespace
	{
		constexpr auto auth_server_name = "iw8-mod-auth.demonware.net";
		constexpr auto lobby_server_name = "iw8-mod-lobby.demonware.net";

		std::atomic_bool exit_server;
		std::thread server_thread;
		utils::concurrency::container<std::unordered_map<SOCKET, bool>> blocking_sockets;
		utils::concurrency::container<std::unordered_map<SOCKET, tcp_server*>> socket_map;
		server_registry<tcp_server> tcp_servers;
		server_registry<udp_server> udp_servers;
		stun_listener stun_endpoint;

		tcp_server* find_server(const SOCKET socket)
		{
			return socket_map.access<tcp_server*>([&](const std::unordered_map<SOCKET, tcp_server*>& map) -> tcp_server*
			{
				const auto entry = map.find(socket);
				if (entry == map.end())
				{
					return nullptr;
				}

				return entry->second;
			});
		}

		bool socket_link(const SOCKET socket, const uint32_t address)
		{
			auto* server = tcp_servers.find(address);
			if (!server)
			{
				return false;
			}

			socket_map.access([&](std::unordered_map<SOCKET, tcp_server*>& map)
			{
				map[socket] = server;
			});

			return true;
		}

		void socket_unlink(const SOCKET socket)
		{
			socket_map.access([&](std::unordered_map<SOCKET, tcp_server*>& map)
			{
				const auto entry = map.find(socket);
				if (entry != map.end())
				{
					map.erase(entry);
				}
			});
		}

		bool is_socket_blocking(const SOCKET socket, const bool def)
		{
			return blocking_sockets.access<bool>([&](std::unordered_map<SOCKET, bool>& map)
			{
				const auto entry = map.find(socket);
				if (entry == map.end())
				{
					return def;
				}

				return entry->second;
			});
		}

		void remove_blocking_socket(const SOCKET socket)
		{
			blocking_sockets.access([&](std::unordered_map<SOCKET, bool>& map)
			{
				const auto entry = map.find(socket);
				if (entry != map.end())
				{
					map.erase(entry);
				}
			});
		}

		void add_blocking_socket(const SOCKET socket, const bool block)
		{
			blocking_sockets.access([&](std::unordered_map<SOCKET, bool>& map)
			{
				map[socket] = block;
			});
		}

		void server_main()
		{
			exit_server = false;

			while (!exit_server)
			{
				tcp_servers.frame();
				udp_servers.frame();
				stun_endpoint.frame();
				frame_local_qos();
				frame_relay();
				frame_publisher_server();
				std::this_thread::sleep_for(1ms);
			}
		}

		base_server* find_named_server(const char* name)
		{
			if (!name)
			{
				return nullptr;
			}

			base_server* server = tcp_servers.find(name);
			if (!server)
			{
				server = udp_servers.find(name);
			}

			return server;
		}

		uint32_t get_server_address(const char* name, base_server* server)
		{
			// STUN hosts resolve to the real loopback UDP listener
			return udp_servers.find(name) ? stun_endpoint.address() : server->get_address();
		}

		namespace io
		{
			int getaddrinfo_stub(const char* name, const char* service,
				const addrinfo* hints, addrinfo** res)
			{
				console::demonware("[ network ]: [getaddrinfo]: \"%s\" \"%s\"\n", name ? name : "", service ? service : "");

				auto* server = find_named_server(name);
				if (!server)
				{
					return getaddrinfo(name, service, hints, res);
				}

				const auto address = utils::memory::get_allocator()->allocate<sockaddr_in>();
				const auto ai = utils::memory::get_allocator()->allocate<addrinfo>();

				address->sin_family = AF_INET;
				address->sin_addr.s_addr = get_server_address(name, server);
				address->sin_port = service ? htons(static_cast<u_short>(strtoul(service, nullptr, 10))) : 0;

				ai->ai_family = AF_INET;
				ai->ai_socktype = hints ? hints->ai_socktype : SOCK_STREAM;
				ai->ai_addr = reinterpret_cast<sockaddr*>(address);
				ai->ai_addrlen = sizeof(sockaddr_in);
				ai->ai_next = nullptr;
				ai->ai_flags = 0;
				ai->ai_protocol = hints ? hints->ai_protocol : 0;
				ai->ai_canonname = const_cast<char*>(name);

				*res = ai;

				return 0;
			}

			void freeaddrinfo_stub(addrinfo* ai)
			{
				if (!utils::memory::get_allocator()->find(ai))
				{
					return freeaddrinfo(ai);
				}

				utils::memory::get_allocator()->free(ai->ai_addr);
				utils::memory::get_allocator()->free(ai);
			}

			int getpeername_stub(const SOCKET s, sockaddr* addr, socklen_t* addrlen)
			{
				auto* server = find_server(s);

				if (server)
				{
					auto in_addr = reinterpret_cast<sockaddr_in*>(addr);
					in_addr->sin_addr.s_addr = server->get_address();
					in_addr->sin_family = AF_INET;
					*addrlen = sizeof(sockaddr);

					return 0;
				}

				return getpeername(s, addr, addrlen);
			}

			int getsockname_stub(const SOCKET s, sockaddr* addr, socklen_t* addrlen)
			{
				auto* server = find_server(s);

				if (server)
				{
					auto in_addr = reinterpret_cast<sockaddr_in*>(addr);
					in_addr->sin_addr.s_addr = server->get_address();
					in_addr->sin_family = AF_INET;
					*addrlen = sizeof(sockaddr);

					return 0;
				}

				return getsockname(s, addr, addrlen);
			}

			hostent* gethostbyname_stub(const char* name)
			{
				console::demonware("[ network ]: [gethostbyname]: \"%s\"\n", name ? name : "");

				auto* server = find_named_server(name);
				if (!server)
				{
#pragma warning(push)
#pragma warning(disable: 4996)
					return gethostbyname(name);
#pragma warning(pop)
				}

				static thread_local in_addr address{};
				address.s_addr = get_server_address(name, server);

				static thread_local in_addr* addr_list[2]{};
				addr_list[0] = &address;
				addr_list[1] = nullptr;

				static thread_local hostent host{};
				host.h_name = const_cast<char*>(name);
				host.h_aliases = nullptr;
				host.h_addrtype = AF_INET;
				host.h_length = sizeof(in_addr);
				host.h_addr_list = reinterpret_cast<char**>(addr_list);

				return &host;
			}

			int connect_stub(const SOCKET s, const struct sockaddr* addr, const int len)
			{
				// Demonware passes a sockaddr_storage, so accept any IPv4 address at least sockaddr_in long
				if (addr && len >= static_cast<int>(sizeof(sockaddr_in)) && addr->sa_family == AF_INET)
				{
					const auto* in_addr = reinterpret_cast<const sockaddr_in*>(addr);
					if (socket_link(s, in_addr->sin_addr.s_addr)) return 0;
				}

				return connect(s, addr, len);
			}

			int closesocket_stub(const SOCKET s)
			{
				if (auto* server = find_server(s))
				{
					server->disconnect(s);
				}

				remove_blocking_socket(s);
				socket_unlink(s);

				return closesocket(s);
			}

			int send_stub(const SOCKET s, const char* buf, const int len, const int flags)
			{
				auto* server = find_server(s);

				if (server)
				{
					server->handle_input(s, buf, len);
					return len;
				}

				return send(s, buf, len, flags);
			}

			int recv_stub(const SOCKET s, char* buf, const int len, const int flags)
			{
				auto* server = find_server(s);

				if (server)
				{
					if (server->pending_data(s))
					{
						return static_cast<int>(server->handle_output(s, buf, len));
					}
					else
					{
						WSASetLastError(WSAEWOULDBLOCK);
						return -1;
					}
				}

				return recv(s, buf, len, flags);
			}

			int sendto_stub(const SOCKET s, const char* buf, const int len, const int flags, const sockaddr* to,
				const int tolen)
			{
				if (!to || tolen < static_cast<int>(sizeof(sockaddr_in)) || to->sa_family != AF_INET || len < 0)
				{
					return sendto(s, buf, len, flags, to, tolen);
				}

				const auto* in_addr = reinterpret_cast<const sockaddr_in*>(to);
				auto* server = udp_servers.find(in_addr->sin_addr.s_addr);

				if (server)
				{
					server->handle_input(buf, len, { s, to, tolen });
					return len;
				}

				return sendto(s, buf, len, flags, to, tolen);
			}

			int recvfrom_stub(const SOCKET s, char* buf, const int len, const int flags, struct sockaddr* from,
				int* fromlen)
			{
				// Not supported yet
				if (is_socket_blocking(s, UDP_BLOCKING))
				{
					return recvfrom(s, buf, len, flags, from, fromlen);
				}

				size_t result = 0;
				udp_servers.for_each([&](udp_server& server)
				{
					if (server.pending_data(s))
					{
						result = server.handle_output(
							s, buf, static_cast<size_t>(len), from, fromlen);
					}
				});

				if (result)
				{
					return static_cast<int>(result);
				}

				return recvfrom(s, buf, len, flags, from, fromlen);
			}

			int select_stub(const int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds,
				struct timeval* timeout)
			{
				if (exit_server)
				{
					return select(nfds, readfds, writefds, exceptfds, timeout);
				}

				auto result = 0;
				std::vector<SOCKET> read_sockets;
				std::vector<SOCKET> write_sockets;

				socket_map.access([&](std::unordered_map<SOCKET, tcp_server*>& sockets)
				{
					for (auto& s : sockets)
					{
						if (readfds)
						{
							if (FD_ISSET(s.first, readfds))
							{
								if (s.second->pending_data(s.first))
								{
									read_sockets.push_back(s.first);
									FD_CLR(s.first, readfds);
								}
							}
						}

						if (writefds)
						{
							if (FD_ISSET(s.first, writefds))
							{
								write_sockets.push_back(s.first);
								FD_CLR(s.first, writefds);
							}
						}

						if (exceptfds)
						{
							if (FD_ISSET(s.first, exceptfds))
							{
								FD_CLR(s.first, exceptfds);
							}
						}
					}
				});

				if ((!readfds || readfds->fd_count == 0) && (!writefds || writefds->fd_count == 0) && timeout)
				{
					timeout->tv_sec = 0;
					timeout->tv_usec = 0;
				}

				result = select(nfds, readfds, writefds, exceptfds, timeout);
				if (result < 0) result = 0;

				for (const auto& socket : read_sockets)
				{
					if (readfds)
					{
						FD_SET(socket, readfds);
						result++;
					}
				}

				for (const auto& socket : write_sockets)
				{
					if (writefds)
					{
						FD_SET(socket, writefds);
						result++;
					}
				}

				return result;
			}

			int ioctlsocket_stub(const SOCKET s, const long cmd, u_long* argp)
			{
				if (static_cast<unsigned long>(cmd) == (FIONBIO))
				{
					add_blocking_socket(s, *argp == 0);
				}

				return ioctlsocket(s, cmd, argp);
			}
		}

		const char* get_auth_address(void*)
		{
			return auth_server_name;
		}

		uint16_t get_auth_port(void*)
		{
			return 80;
		}

		const char* get_lobby_address(void*)
		{
			return lobby_server_name;
		}

		uint16_t get_lobby_port(void*)
		{
			return 3074;
		}

		utils::hook::detour net_start_hook;
		bool net_start_stub(void* net, void* parameters)
		{
			// Bind the native STUN service to our local listener port, leaving native startup intact
			auto& port = *reinterpret_cast<uint16_t*>(static_cast<char*>(parameters) + 0x20);
			const auto previous = port;
			port = stun_endpoint.port();
			const auto result = net_start_hook.invoke<bool>(net, parameters);
			port = previous;
			return result;
		}

		int discard_event_log(void* task, const void*, unsigned int, unsigned int, const void*)
		{
			constexpr auto event_log_sent = 1;
			utils::hook::invoke<void>(0x1412A9F50, task);
			return event_log_sent;
		}
	}

	class component final : public component_interface
	{
	public:
		component()
		{
			udp_servers.create<stun_server>("genesis.stun.us.demonware.net");
			udp_servers.create<stun_server>("genesis.stun.eu.demonware.net");
			udp_servers.create<stun_server>("genesis.stun.jp.demonware.net");
			udp_servers.create<stun_server>("genesis.stun.au.demonware.net");

			udp_servers.create<stun_server>("stun.us.demonware.net");
			udp_servers.create<stun_server>("stun.eu.demonware.net");
			udp_servers.create<stun_server>("stun.jp.demonware.net");
			udp_servers.create<stun_server>("stun.au.demonware.net");

			tcp_servers.create<auth3_server>(auth_server_name);
			tcp_servers.create<lobby_server>(lobby_server_name);
			tcp_servers.create<umbrella_server>("uno.demonware.net");
		}

		void* load_import(const std::string& library, const std::string& function) override
		{
			if (!_stricmp(library.data(), "WS2_32.dll"))
			{
				if (function == "#3") return io::closesocket_stub;
				if (function == "#4") return io::connect_stub;
				if (function == "#5") return io::getpeername_stub;
				if (function == "#6") return io::getsockname_stub;
				if (function == "#10") return io::ioctlsocket_stub;
				if (function == "#16") return io::recv_stub;
				if (function == "#17") return io::recvfrom_stub;
				if (function == "#18") return io::select_stub;
				if (function == "#19") return io::send_stub;
				if (function == "#20") return io::sendto_stub;
				if (function == "#52") return io::gethostbyname_stub;
				if (function == "getaddrinfo") return io::getaddrinfo_stub;
				if (function == "freeaddrinfo") return io::freeaddrinfo_stub;
			}

			return nullptr;
		}

		void post_unpack() override
		{
			// Point the native auth and lobby endpoints at our servers
			utils::hook::jump(0x14212B100, get_auth_address);
			utils::hook::jump(0x14212B110, get_auth_port);
			utils::hook::jump(0x14212B210, get_lobby_address);
			utils::hook::jump(0x14212B220, get_lobby_port);

			utils::hook::call(0x1413D0CD5, discard_event_log);

			stun_endpoint.start();
			net_start_hook.create(0x14217B560, net_start_stub);

			// bdLoginTaskAuthenticate::processAuthJSON verifies our response against this embedded key
			const auto& key = auth_public_key();
			utils::hook::copy(0x1426A84F0, key.data(), key.size());

			// bdAuthPC::processPlatformData validates an extended auth field we do not supply
			utils::hook::set(0x14216CB90, 0xC301B0); // mov al, 1; ret

			// Skip the content patch check, so a first launch doesn't download a patch and ask for a restart
			utils::hook::set(0x1410527B0, 0xC301B0); // Online_PatchStreamer::DoWeHaveManifest: mov al, 1; ret
			utils::hook::set(0x141053520, 0xC301B0); // Online_PatchStreamer::GetPatchingStatus: 1 (all files acquired, no restart)

			utils::hook::copy_string(0x14269C6B0, "http://%s:%d/auth/");
			utils::hook::copy_string(0x1426A8E08, "http://uno.demonware.net");
			utils::hook::copy_string(0x1426A9DF8, "http://uno.demonware.net/v1.0");

			// Increase Demonware connection timeouts
			dvars::override::register_int("demonwareConsideredConnectedTime", 300000, 0, 0x7FFFFFFF, game::DVAR_FLAG_WRITE); // 5s -> 5min
			dvars::override::register_int("dw_addrHandleTimeout", 300000, 0, 0x7FFFFFFF, game::DVAR_FLAG_WRITE); // 5s -> 5min

			server_thread = utils::thread::create_named_thread("Demonware", server_main);
		}

		void pre_destroy() override
		{
			exit_server = true;
			if (server_thread.joinable())
			{
				server_thread.join();
			}

			stop_relay();
			stop_local_qos();
			stop_publisher_server();
			stun_endpoint.stop();
		}
	};
}

REGISTER_COMPONENT(demonware::component)
