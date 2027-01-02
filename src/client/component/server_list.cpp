#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "console.hpp"
#include "fastfiles.hpp"
#include "mods.hpp"
#include "network.hpp"
#include "party.hpp"
#include "scheduler.hpp"
#include "server_list.hpp"

#include "game/game.hpp"

#include <utils/cryptography.hpp>
#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace server_list
{
	namespace
	{
		const auto server_limit = 128;
		const auto query_timeout = 5'000;
		const auto queries_per_frame = 3;
		const auto max_ping = 999;

		struct server_info
		{
			game::netadr_t address;
			std::string host_name;
			std::string map_name;
			std::string map_display_name;
			std::string game_type;
			std::string mod_name;
			std::string map_state;
			std::string mod_state;
			std::string description;
			std::string session;
			int clients;
			int max_clients;
			int bots;
			int ping;
			bool is_private;
		};

		struct query
		{
			game::netadr_t address;
			int send_time;
		};

		struct
		{
			game::netadr_t address{};
			bool requesting{};
			int request_time{};
		} master_state;

		std::mutex mutex;
		std::string challenge;
		std::vector<query> queries;
		std::vector<server_info> servers;
		std::vector<server_info> displayed_servers;

		const game::dvar_t* master_server_ip;
		const game::dvar_t* master_server_port;

		game::netadr_t make_address(const std::array<unsigned char, 4>& ip, const unsigned short port)
		{
			game::netadr_t address{};
			address.type = game::NA_RAW;
			std::memcpy(address.ip, ip.data(), ip.size());
			address.port = port;
			address.localNetID = game::NS_CLIENT1;
			address.addrHandleIndex = 0xFFFFFFFF;
			return address;
		}

		bool is_broadcast(const game::netadr_t& address)
		{
			return std::ranges::all_of(address.ip, [](const unsigned char octet)
			{
				return octet == 0xFF;
			});
		}

		bool is_loopback(const game::netadr_t& address)
		{
			return address.ip[0] == 127;
		}

		void queue_local_servers()
		{
			const auto ports_per_range = 8;
			for (const auto first_port : { 27016, 26016 })
			{
				for (auto i = 0; i < ports_per_range; ++i)
				{
					const auto port = static_cast<unsigned short>(first_port + i);
					queries.push_back({ make_address({ 127, 0, 0, 1 }, port), 0 });
					queries.push_back({ make_address({ 255, 255, 255, 255 }, port), 0 });
				}
			}
		}

		void request_servers(const game::netadr_t& address)
		{
			{
				std::lock_guard _(mutex);
				master_state.address = address;
				master_state.requesting = true;
				master_state.request_time = game::Sys_Milliseconds();
			}

			network::send(address, "getservers", utils::string::va("IW8 %i full empty", PROTOCOL));
		}

		void refresh_server_list()
		{
			{
				std::lock_guard _(mutex);
				servers.clear();
				queries.clear();
				master_state = {};
				challenge = utils::cryptography::random::get_challenge();
				queue_local_servers();
			}

			request_master_server(request_servers);
		}

		bool is_searching()
		{
			return master_state.requesting || !queries.empty();
		}

		std::string get_players_text(const server_info& server)
		{
			return utils::string::va("%i/%i [%i]", server.clients - server.bots, server.max_clients, server.clients);
		}

		std::string get_ping_text(const int ping)
		{
			const auto color = ping < 75 ? 2 : ping < 150 ? 3 : 1;
			return utils::string::va("^%i%i", color, ping);
		}

		void set_model(const unsigned short parent, const char* name, const std::string& value)
		{
			game::LUI_Model_SetString(game::LUI_Model_CreateModelFromPath(parent, name), value.data());
		}

		void set_model(const unsigned short parent, const char* name, const int value)
		{
			game::LUI_Model_SetInt(game::LUI_Model_CreateModelFromPath(parent, name), value);
		}

		void create_server_models(const unsigned short parent, const server_info& server)
		{
			const auto in_game_status = 0;

			set_model(parent, "host", server.host_name);
			set_model(parent, "map", server.map_display_name);
			set_model(parent, "mapName", server.map_name);
			set_model(parent, "players", get_players_text(server));
			set_model(parent, "type", server.game_type);
			set_model(parent, "status", in_game_status);
			set_model(parent, "mod", server.mod_name);
			set_model(parent, "mapState", server.map_state);
			set_model(parent, "modState", server.mod_state);
			set_model(parent, "ping", get_ping_text(server.ping));
			set_model(parent, "priv", server.is_private ? "Yes"s : "No"s);
			set_model(parent, "address", std::string{ network::net_adr_to_string(server.address) });
			set_model(parent, "description", server.description);
		}

		int lua_call_refresh_server_list_stub(uintptr_t)
		{
			refresh_server_list();
			return 0;
		}

		int lua_call_create_servers_data_models_stub(uintptr_t)
		{
			std::lock_guard _(mutex);
			displayed_servers = servers;

			auto player_count = 0;
			for (const auto& server : displayed_servers)
			{
				player_count += server.clients - server.bots;
			}

			const auto root = game::LUI_Model_CreateModelFromPath(game::LUI_Model_GetGlobalModel(), "frontEnd.systemLinkMenu.serverBrowser");
			for (auto i = 0u; i < displayed_servers.size(); ++i)
			{
				create_server_models(game::LUI_Model_CreateModelFromPath(root, utils::string::va("%u", i)), displayed_servers[i]);
			}

			set_model(root, "playerCount", player_count);
			set_model(root, "searching", is_searching());
			set_model(root, "serverCount", static_cast<int>(displayed_servers.size()));
			return 0;
		}

		int lua_call_join_server_stub(const uintptr_t lua_state)
		{
			const auto index = static_cast<size_t>(game::hks::lua_tointeger32(lua_state, 2));

			std::lock_guard _(mutex);
			if (index < displayed_servers.size())
			{
				scheduler::once([address = displayed_servers[index].address]()
				{
					party::connect(address);
				}, scheduler::pipeline::main);
			}

			return 0;
		}

		void set_content_states(server_info& server, const utils::info_string& info)
		{
			const auto has_downloads = !info.get("sv_wwwBaseUrl").empty();
			const auto get_state = [&](const bool is_installed)
			{
				return is_installed ? "Installed" : has_downloads ? "^3Download on join" : "^1Not installed";
			};

			if (!fastfiles::is_stock_map(server.map_name))
			{
				const auto is_installed = fastfiles::exists(server.map_name);
				const auto title = info.get("maptitle");
				if (!is_installed && !title.empty())
				{
					server.map_display_name = title;
				}

				if (!is_installed)
				{
					server.map_display_name.insert(0, has_downloads ? "^3" : "^1");
				}

				server.map_state = get_state(is_installed);
			}

			const auto mod = info.get("fs_game");
			if (!mod.empty())
			{
				server.mod_name = std::filesystem::path(mod).filename().string();
				server.mod_state = get_state(mods::is_valid(mod) && utils::io::file_exists(mod + "/mod.ff"));
			}
		}

		void sort_servers()
		{
			std::ranges::stable_sort(servers, [](const server_info& a, const server_info& b)
			{
				const auto a_players = a.clients - a.bots;
				const auto b_players = b.clients - b.bots;
				return std::tie(b_players, b.clients, a.ping) < std::tie(a_players, a.clients, b.ping);
			});
		}

		void insert_server(server_info&& server)
		{
			const auto existing = std::ranges::find_if(servers, [&](const server_info& other)
			{
				return other.address == server.address || (other.address.port == server.address.port && other.session == server.session);
			});

			if (existing != servers.end())
			{
				if (!is_loopback(server.address))
				{
					return;
				}

				servers.erase(existing);
			}

			if (servers.size() < server_limit)
			{
				servers.push_back(std::move(server));
				sort_servers();
			}
		}

		std::optional<int> take_query_time(const game::netadr_t& address)
		{
			for (auto i = queries.begin(); i != queries.end(); ++i)
			{
				if (i->send_time && i->address == address)
				{
					const auto send_time = i->send_time;
					queries.erase(i);
					return send_time;
				}
			}

			for (const auto& query : queries)
			{
				if (query.send_time && is_broadcast(query.address) && query.address.port == address.port)
				{
					return query.send_time;
				}
			}

			return {};
		}

		void send_queries()
		{
			std::lock_guard _(mutex);

			const auto now = game::Sys_Milliseconds();
			if (master_state.requesting && now - master_state.request_time > query_timeout)
			{
				master_state.requesting = false;
			}

			std::erase_if(queries, [&](const query& query)
			{
				return query.send_time && now - query.send_time > query_timeout;
			});

			auto sent = 0;
			for (auto& query : queries)
			{
				if (query.send_time)
				{
					continue;
				}

				if (sent++ == queries_per_frame)
				{
					break;
				}

				query.send_time = now;
				network::send(query.address, "getInfo", challenge);
			}
		}

		void handle_servers_response(const game::netadr_t& target, const std::string_view& data)
		{
			std::lock_guard _(mutex);
			if (!master_state.requesting || master_state.address != target)
			{
				return;
			}

			if (data.find("\\EOT") != std::string_view::npos)
			{
				master_state.requesting = false;
			}

			const auto entry_size = 7;
			for (auto i = data.find('\\'); i != std::string_view::npos && i + entry_size < data.size() && data[i] == '\\'; i += entry_size)
			{
				if (data.substr(i, 4) == "\\EOT")
				{
					break;
				}

				std::array<unsigned char, 4> ip{};
				unsigned short port{};
				std::memcpy(ip.data(), data.data() + i + 1, ip.size());
				std::memcpy(&port, data.data() + i + 1 + ip.size(), sizeof(port));

				queries.push_back({ make_address(ip, ntohs(port)), 0 });
			}
		}
	}

	void request_master_server(const std::function<void(const game::netadr_t& address)>& callback)
	{
		const std::string ip = master_server_ip->current.string;
		const std::string port = master_server_port->current.string;
		if (ip.empty())
		{
			return;
		}

		scheduler::once([=]()
		{
			game::netadr_t address{};
			if (!network::resolve_address(ip + ":" + port, &address))
			{
				console::error("Could not resolve master server \"%s\"\n", ip.data());
				return;
			}

			scheduler::once([=]()
			{
				callback(address);
			}, scheduler::pipeline::main);
		}, scheduler::pipeline::async);
	}

	void handle_info_response(const game::netadr_t& address, const utils::info_string& info)
	{
		const auto get_int = [&](const std::string& key)
		{
			return std::atoi(info.get(key).data());
		};

		if (info.get("gamename") != "IW8" || get_int("protocol") != PROTOCOL || !get_int("dedicated") || !get_int("sv_running")
			|| game::GameModeType(get_int("playmode")) != game::Com_GameMode_GetActiveGameMode())
		{
			return;
		}

		std::lock_guard _(mutex);
		if (info.get("challenge") != challenge)
		{
			return;
		}

		const auto now = game::Sys_Milliseconds();
		const auto send_time = take_query_time(address);
		if (!send_time)
		{
			return;
		}

		server_info server{};
		server.address = address;
		server.host_name = info.get("hostname");
		server.map_name = info.get("mapname");
		server.map_display_name = game::UI_GetMapDisplayName(server.map_name.data());
		server.game_type = info.get("gametype");
		server.description = info.get("sv_motd");
		server.session = info.get("sessioninfo");
		server.clients = get_int("clients");
		server.max_clients = get_int("sv_maxclients");
		server.bots = get_int("bots");
		server.ping = std::min(now - *send_time, max_ping);
		server.is_private = get_int("isPrivate") != 0;

		set_content_states(server, info);

		insert_server(std::move(server));
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			scheduler::once([]()
			{
				master_server_ip = game::Dvar_RegisterString("masterServerIP", "", game::DVAR_FLAG_NONE, "IP of the master server");
				master_server_port = game::Dvar_RegisterString("masterServerPort", "20810", game::DVAR_FLAG_NONE, "Port of the master server");
			}, scheduler::pipeline::main);

			if (game::environment::is_dedi())
			{
				return;
			}

			utils::hook::jump(game::LUI_CoD_LuaCall_RefreshServerList, lua_call_refresh_server_list_stub);
			utils::hook::jump(game::LUI_CoD_LuaCall_CreateServersDataModels, lua_call_create_servers_data_models_stub);
			utils::hook::jump(game::LUI_CoD_LuaCall_JoinServer, lua_call_join_server_stub);

			scheduler::loop(send_queries, scheduler::pipeline::main);

			network::on("getserversResponse", handle_servers_response);
		}
	};
}

REGISTER_COMPONENT(server_list::component)
