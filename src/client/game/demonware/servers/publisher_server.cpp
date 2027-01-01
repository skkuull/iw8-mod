#include <std_include.hpp>
#include "publisher_server.hpp"
#include "../trace.hpp"
#include "resource.hpp"
#include <utils/nt.hpp>
#include <utils/cryptography.hpp>
#include <charconv>

namespace demonware
{
	namespace
	{
		bool valid_segment(const std::string& value)
		{
			return !value.empty() && value.size() <= 128 && value != "." && value != ".." &&
				std::all_of(value.begin(), value.end(), [](unsigned char c)
				{ return isalnum(c) || c == '.' || c == '-' || c == '_'; });
		}

		struct download
		{
			SOCKET socket = INVALID_SOCKET;
			std::string request, header;
			std::shared_ptr<const std::string> content;
			size_t header_sent{}, begin{}, end{}, sent{};
			std::chrono::steady_clock::time_point last_progress = std::chrono::steady_clock::now();
		};

		struct publisher_state
		{
			std::mutex mutex;
			bool winsock{};
			SOCKET listener = INVALID_SOCKET;
			unsigned short port{};
			std::string authorization;
			std::map<std::string, std::shared_ptr<const std::string>> objects;
			std::vector<download> clients;

			void stop()
			{
				for (auto& client : clients) closesocket(client.socket);
				clients.clear();
				objects.clear();
				authorization.clear();
				if (listener != INVALID_SOCKET) closesocket(listener);
				listener = INVALID_SOCKET;
				port = 0;
				if (winsock) WSACleanup();
				winsock = false;
			}

			void start()
			{
				if (listener != INVALID_SOCKET) return;
				WSADATA data{};
				if (WSAStartup(MAKEWORD(2, 2), &data)) throw std::runtime_error("Publisher Winsock initialization failed");
				winsock = true;
				listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
				sockaddr_in address{};
				address.sin_family = AF_INET;
				address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
				int size = sizeof(address);
				u_long nonblocking = 1;
				if (listener == INVALID_SOCKET || bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
					getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == SOCKET_ERROR ||
					ioctlsocket(listener, FIONBIO, &nonblocking) == SOCKET_ERROR || listen(listener, 8) == SOCKET_ERROR)
				{
					stop();
					throw std::runtime_error("Could not start publisher content endpoint");
				}
				std::array<char, 32> token{};
				utils::cryptography::random::get_data(token.data(), token.size());
				authorization = "Bearer " + utils::cryptography::base64::encode(std::string(token.data(), token.size()));
				port = ntohs(address.sin_port);
			}

			void respond(download& client)
			{
				const auto line_end = client.request.find("\r\n");
				const auto first = client.request.find(' '), second = client.request.find(' ', first == std::string::npos ? 0 : first + 1);
				unsigned status = 400;
				const auto method = client.request.substr(0, first);
				if (first < second && second < line_end &&
					(client.request.substr(second + 1, line_end - second - 1) == "HTTP/1.1" ||
					 client.request.substr(second + 1, line_end - second - 1) == "HTTP/1.0"))
				{
					const auto target = client.request.substr(first + 1, second - first - 1);
					const auto found = objects.find(target);
					status = method != "GET" && method != "HEAD" ? 405 : found == objects.end() ? 404 : 200;
					if (status == 200) client.content = found->second;
				}
				client.end = client.content ? client.content->size() : 0;
				std::string range;
				unsigned auth_headers{};
				bool authorized{};
				for (auto pos = line_end + 2; pos < client.request.size();)
				{
					const auto end = client.request.find("\r\n", pos);
					if (end == std::string::npos || end == pos) break;
					const auto colon = client.request.find(':', pos);
					if (colon < end)
					{
						auto key = client.request.substr(pos, colon - pos);
						std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(tolower(c)); });
						if (key == "authorization")
						{
							++auth_headers;
							const auto start = client.request.find_first_not_of(" \t", colon + 1);
							authorized = start < end && client.request.compare(start, end - start, authorization) == 0;
						}
						if (key == "range")
						{
							const auto start = client.request.find_first_not_of(" \t", colon + 1);
							range = start < end ? client.request.substr(start, end - start) : "invalid";
						}
					}
					pos = end + 2;
				}
				if (status == 200 && (!authorized || auth_headers != 1)) status = 401;
				if (status == 200 && !range.empty())
				{
					const auto dash = range.find('-', 6);
					size_t begin{}, last{};
					bool valid = range.starts_with("bytes=") && dash != std::string::npos && dash > 6;
					if (valid)
					{
						const auto parsed = std::from_chars(range.data() + 6, range.data() + dash, begin);
						valid = parsed.ec == std::errc{} && parsed.ptr == range.data() + dash && begin < client.end;
					}
					last = client.end ? client.end - 1 : 0;
					if (valid && dash + 1 < range.size())
					{
						const auto parsed = std::from_chars(range.data() + dash + 1, range.data() + range.size(), last);
						valid = parsed.ec == std::errc{} && parsed.ptr == range.data() + range.size() && last >= begin;
					}
					if (valid) { client.begin = begin; client.end = std::min(client.end, last == SIZE_MAX ? last : last + 1); status = 206; }
					else status = 416;
				}
				const char* reason = status == 200 ? "OK" : status == 206 ? "Partial Content" : status == 404 ? "Not Found" :
					status == 401 ? "Unauthorized" : status == 405 ? "Method Not Allowed" : status == 416 ? "Range Not Satisfiable" : "Bad Request";
				const auto length = status == 200 || status == 206 ? client.end - client.begin : 0;
				client.header = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: application/octet-stream\r\nContent-Length: " +
					std::to_string(length) + "\r\nConnection: close\r\nAccept-Ranges: bytes\r\n";
				if (status == 206) client.header += "Content-Range: bytes " + std::to_string(client.begin) + "-" +
					std::to_string(client.end - 1) + "/" + std::to_string(client.content->size()) + "\r\n";
				if (status == 416) client.header += "Content-Range: bytes */" + std::to_string(client.content->size()) + "\r\n";
				client.header += "\r\n";
				trace_service(193, 16, length, ("publisher-http-status=" + std::to_string(status)).c_str());
				if (method == "HEAD" || (status != 200 && status != 206)) client.content.reset();
			}

			bool frame(download& client)
			{
				if (std::chrono::steady_clock::now() - client.last_progress > std::chrono::seconds(30)) return false;
				if (client.header.empty())
				{
					char buffer[4096];
					const auto count = recv(client.socket, buffer, sizeof(buffer), 0);
					if (!count) return false;
					if (count == SOCKET_ERROR) return WSAGetLastError() == WSAEWOULDBLOCK;
					client.last_progress = std::chrono::steady_clock::now();
					client.request.append(buffer, count);
					if (client.request.size() > 8192) return false;
					if (client.request.find("\r\n\r\n") == std::string::npos) return true;
					respond(client);
				}
				const bool header = client.header_sent < client.header.size();
				if (!header && (!client.content || client.sent == client.end - client.begin))
				{
					trace_service(193, 16, client.sent, "publisher-http-complete");
					return false;
				}
				const auto* data = header ? client.header.data() + client.header_sent : client.content->data() + client.begin + client.sent;
				const auto remaining = header ? client.header.size() - client.header_sent : client.end - client.begin - client.sent;
				const auto sent = send(client.socket, data, static_cast<int>(std::min<size_t>(remaining, 262144)), 0);
				if (sent == SOCKET_ERROR) return WSAGetLastError() == WSAEWOULDBLOCK;
				if (sent <= 0) return false;
				client.last_progress = std::chrono::steady_clock::now();
				(header ? client.header_sent : client.sent) += sent;
				return true;
			}
		};

		publisher_state& publisher() { static publisher_state state; return state; }
	}

	std::optional<std::string> load_publisher_file(const std::string& name)
	{
		static const std::map<std::string, int> resources{
			{"1_manifest_patch_pc_8.19.txt", DW_MANIFEST}, {"1907_pack_patch_pc_8.19.bin", DW_PACKPATCHBIN},
			{"pack_patch_pc_8.19.bin", DW_PACKPATCHBIN}, {"unified_large_playlist_tu19.aggr", DW_PLAYLIST}};
		const auto found = resources.find(name);
		if (found == resources.end()) return std::nullopt;
		auto content = utils::nt::load_resource(found->second);
		if (content.empty()) return std::nullopt;
		return content;
	}

	std::string publish_content(const std::string& context, const std::string& name, const std::string& content)
	{
		if (!valid_segment(context) || !valid_segment(name)) throw std::runtime_error("Invalid publisher content path");
		auto& state = publisher();
		std::lock_guard lock(state.mutex);
		state.start();
		const auto path = "/publisher/" + context + "/" + name;
		if (!state.objects.contains(path) && state.objects.size() >= 64) throw std::runtime_error("Too many published objects");
		auto& stored = state.objects[path];
		if (!stored || *stored != content)
		{
			stored = std::make_shared<const std::string>(content);
			trace_service(193, 16, content.size(), "publisher-content-registered");
		}
		return "http://127.0.0.1:" + std::to_string(state.port) + path;
	}

	std::string publisher_authorization()
	{
		auto& state = publisher();
		std::lock_guard lock(state.mutex);
		state.start();
		return state.authorization;
	}

	void frame_publisher_server()
	{
		auto& state = publisher();
		std::lock_guard lock(state.mutex);
		if (state.listener == INVALID_SOCKET) return;
		for (unsigned i = 0; i < 8; ++i)
		{
			const auto socket = accept(state.listener, nullptr, nullptr);
			if (socket == INVALID_SOCKET) break;
			u_long nonblocking = 1;
			if (state.clients.size() >= 8 || ioctlsocket(socket, FIONBIO, &nonblocking) == SOCKET_ERROR) { closesocket(socket); continue; }
			download client;
			client.socket = socket;
			state.clients.push_back(std::move(client));
		}
		for (auto client = state.clients.begin(); client != state.clients.end();)
		{
			if (state.frame(*client)) { ++client; continue; }
			closesocket(client->socket);
			client = state.clients.erase(client);
		}
	}

	void stop_publisher_server()
	{
		auto& state = publisher();
		std::lock_guard lock(state.mutex);
		state.stop();
	}
}
