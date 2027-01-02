#include <std_include.hpp>
#include "publisher_server.hpp"
#include "../services/bdStorage.hpp"

namespace demonware::publisher_server
{
	namespace
	{
		struct client
		{
			SOCKET socket = INVALID_SOCKET;
			std::string request;
			std::string response;
			size_t sent{};
			std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
		};

		std::mutex mutex;
		SOCKET listener = INVALID_SOCKET;
		uint16_t port{};
		std::vector<client> clients;

		void start()
		{
			if (listener != INVALID_SOCKET)
			{
				return;
			}

			sockaddr_in address{};
			address.sin_family = AF_INET;
			address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			int size = sizeof(address);
			u_long non_blocking = 1;

			listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (listener == INVALID_SOCKET
				|| bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR
				|| getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == SOCKET_ERROR
				|| ioctlsocket(listener, FIONBIO, &non_blocking) == SOCKET_ERROR
				|| listen(listener, 8) == SOCKET_ERROR)
			{
				closesocket(listener);
				listener = INVALID_SOCKET;
				throw std::runtime_error("Could not start the publisher server");
			}

			port = ntohs(address.sin_port);
		}

		std::string create_response(const std::string& request)
		{
			// GET /publisher/<context>/<name> HTTP/1.1
			const auto line = request.substr(0, request.find("\r\n"));
			const auto target_start = line.find(' ') + 1;
			const auto target = line.substr(target_start, line.find(' ', target_start) - target_start);
			const auto name = target.substr(target.find_last_of('/') + 1);

			const auto file = line.starts_with("GET /publisher/") ? load_publisher_file(name) : std::nullopt;
			const auto& body = file ? *file : std::string{};

			return utils::string::va("HTTP/1.1 %s\r\nContent-Type: application/octet-stream\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
				file ? "200 OK" : "404 Not Found", body.size()) + body;
		}

		// returns false once the client is done or gone
		bool serve(client& client)
		{
			if (std::chrono::steady_clock::now() - client.started > 30s)
			{
				return false;
			}

			if (client.response.empty())
			{
				char buffer[4096];
				const auto count = recv(client.socket, buffer, sizeof(buffer), 0);
				if (count == SOCKET_ERROR)
				{
					return WSAGetLastError() == WSAEWOULDBLOCK;
				}

				if (count == 0 || client.request.size() > 8192)
				{
					return false;
				}

				client.request.append(buffer, count);
				if (client.request.find("\r\n\r\n") == std::string::npos)
				{
					return true;
				}

				client.response = create_response(client.request);
			}

			const auto remaining = std::min<size_t>(client.response.size() - client.sent, 256 * 1024);
			const auto sent = send(client.socket, client.response.data() + client.sent, static_cast<int>(remaining), 0);
			if (sent == SOCKET_ERROR)
			{
				return WSAGetLastError() == WSAEWOULDBLOCK;
			}

			client.sent += sent;
			return client.sent < client.response.size();
		}
	}

	std::string get_url(const std::string& context, const std::string& name)
	{
		std::lock_guard _(mutex);
		start();
		return utils::string::va("http://127.0.0.1:%u/publisher/%s/%s", port, context.data(), name.data());
	}

	void frame()
	{
		std::lock_guard _(mutex);
		if (listener == INVALID_SOCKET)
		{
			return;
		}

		for (auto socket = accept(listener, nullptr, nullptr); socket != INVALID_SOCKET; socket = accept(listener, nullptr, nullptr))
		{
			u_long non_blocking = 1;
			if (clients.size() >= 8 || ioctlsocket(socket, FIONBIO, &non_blocking) == SOCKET_ERROR)
			{
				closesocket(socket);
				continue;
			}

			clients.push_back({socket});
		}

		std::erase_if(clients, [](client& client)
		{
			if (serve(client))
			{
				return false;
			}

			closesocket(client.socket);
			return true;
		});
	}

	void stop()
	{
		std::lock_guard _(mutex);
		for (const auto& client : clients)
		{
			closesocket(client.socket);
		}

		clients.clear();
		closesocket(listener);
		listener = INVALID_SOCKET;
		port = 0;
	}
}
