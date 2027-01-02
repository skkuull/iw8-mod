#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "party.hpp"

#include "game/game.hpp"

#include "game/engine/qcommon/com_frontend_scene.hpp"
#include "game/engine/server/sv_client.hpp"

#include "command.hpp"
#include "console.hpp"
#include "fastfiles.hpp"
#include "network.hpp"
#include "scheduler.hpp"
#include "server_list.hpp"

#include <utils/cryptography.hpp>
#include <utils/hook.hpp>
#include <utils/info_string.hpp>
#include <utils/string.hpp>

namespace party
{
	namespace
	{
		utils::hook::detour party_host_start_match_hook;

		connection_state server_connection_state{};
		std::optional<discord_information> server_discord_info{};
		std::atomic_bool start_pending{};
		game::dvar_t* sv_say_name{};

		std::string get_dvar_string(const char* name)
		{
			const auto* dvar = game::Dvar_FindVar(name);
			return dvar && dvar->current.string ? dvar->current.string : "";
		}

		void set_match_settings(const int max_clients, const bool private_match)
		{
			static auto* ui_maxclients = game::Dvar_FindVar("ui_maxclients");
			static auto* party_maxplayers = game::Dvar_FindVar("party_maxplayers");
			static auto* xblive_privatematch = game::Dvar_FindVar("xblive_privatematch");

			game::Dvar_SetInt(ui_maxclients, max_clients);
			game::Dvar_SetInt(party_maxplayers, max_clients);
			game::Dvar_SetBool(xblive_privatematch, private_match);
		}

		std::string to_hex(const void* data, const size_t size)
		{
			static const char digits[] = "0123456789abcdef";

			std::string result;
			result.reserve(size * 2);

			for (auto i = 0u; i < size; ++i)
			{
				const auto byte = static_cast<const uint8_t*>(data)[i];
				result.push_back(digits[byte >> 4]);
				result.push_back(digits[byte & 0xF]);
			}

			return result;
		}

		bool from_hex(const std::string& str, void* data, const size_t size)
		{
			if (str.size() != size * 2)
			{
				return false;
			}

			for (auto i = 0u; i < size; ++i)
			{
				const auto byte = str.substr(i * 2, 2);
				if (!std::isxdigit(static_cast<unsigned char>(byte[0])) || !std::isxdigit(static_cast<unsigned char>(byte[1])))
				{
					return false;
				}

				static_cast<uint8_t*>(data)[i] = static_cast<uint8_t>(std::strtoul(byte.data(), nullptr, 16));
			}

			return true;
		}

		const game::XSESSION_INFO* get_host_session_info()
		{
			const auto* party = game::SV_MainMP_GetServerLobby();
			if (!party || !game::Session_IsValid(party->session))
			{
				return nullptr;
			}

			return &party->session->dyn.sessionInfo;
		}

		void set_first_local_address(game::XSESSION_INFO* session, const game::netadr_t& target)
		{
			std::memcpy(session->m_address.addrBuff, target.ip, sizeof(target.ip));
		}

		void update_usermap(const std::string& mapname)
		{
			if (fastfiles::is_stock_map(mapname))
			{
				fastfiles::clear_usermap();
				return;
			}

			fastfiles::set_usermap(mapname);
		}

		void perform_game_initialization(const int max_clients)
		{
			set_match_settings(max_clients, true);

			game::CL_MainMP_StartPrivateMatchHost_f();

			command::execute("uploadstats", true);
		}

		void start_map_for_party(const std::string& mapname)
		{
			update_usermap(mapname);

			static const auto* gametype = game::Dvar_FindVar("ui_gametype");
			static const auto* clients = game::Dvar_FindVar("ui_maxclients");
			static const auto* hardcore = game::Dvar_FindVar("ui_tactical");
			static const auto* frame_duration = game::Dvar_FindVar(game::environment::is_dedi() ? "ui_dediServerFrameDuration" : "ui_serverFrameDuration");
			const auto agent_count = game::get_max_agents(gametype->current.string);

			if (game::Com_FrontEnd_IsInFrontEnd())
			{
				game::Com_FrontEndScene_ShutdownAndDisable();
			}

			game::SV_CmdsMP_StartMapForParty(
				mapname.data(),
				gametype->current.string,
				clients->current.integer,
				agent_count,
				frame_duration->current.integer,
				hardcore->current.enabled,
				false,
				false);
		}

		bool can_start_party()
		{
			const auto* party = game::Lobby_GetPartyData();
			return party->party_systemActive && party->inParty && party->areWeHost && !game::Com_GameStart_IsActive();
		}

		bool is_start_requested()
		{
			const auto* party = game::Lobby_GetPartyData();
			return start_pending || (party->party_systemActive && party->inParty && party->gameStartRequested);
		}

		void request_party_start(const std::string& mapname)
		{
			start_pending = true;

			scheduler::schedule([mapname, tries = 0]() mutable
			{
				if (can_start_party())
				{
					start_pending = false;
					game::PartyHost_RequestStartMatch(game::Lobby_GetPartyData(), true);
					return scheduler::cond_end;
				}

				if (++tries < 100)
				{
					return scheduler::cond_continue;
				}

				start_pending = false;
				console::error("Could not start map \"%s\", the lobby is not ready.\n", mapname.data());
				return scheduler::cond_end;
			}, scheduler::pipeline::main, 100ms);
		}

		void accept_clients_outside_party_session()
		{
			utils::hook::jump(0x14136F013, 0x14136F0EA);
			utils::hook::set<uint8_t>(0x141374E8C, 0xEB);
		}

		void party_host_start_match_stub(game::PartyData* party, void* client)
		{
			update_usermap(get_dvar_string("ui_mapname"));
			party_host_start_match_hook.invoke<void>(party, client);
		}

		void kick_client(const int client_num, const std::string& reason)
		{
			scheduler::once([client_num, reason]()
			{
				game::SV_CmdsMP_KickClientNum(client_num, reason.data(), false);
			}, scheduler::pipeline::server);
		}

		std::string get_say_prefix()
		{
			return sv_say_name->current.string + ": "s;
		}

		void send_chat_message(const int client_num, const std::string& message)
		{
			scheduler::once([client_num, message]()
			{
				engine::server::sv_client::SV_Game_SendServerCommand(client_num, game::SV_CMD_CAN_IGNORE,
					utils::string::va("%c \"\x15%s\"", 'T', message.data()));
			}, scheduler::pipeline::server);
		}

		void say_to_all(const std::string& message)
		{
			if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
			{
				console::info("Server is not running\n");
				return;
			}

			send_chat_message(-1, message);
			console::info("%s\n", message.data());
		}

		void say_to_client(const char* client, const std::string& message)
		{
			if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
			{
				console::info("Server is not running\n");
				return;
			}

			const auto client_num = std::atoi(client);
			if (client_num < 0 || static_cast<unsigned int>(client_num) >= *game::svs_numclients)
			{
				console::info("No client %s\n", client);
				return;
			}

			const auto& ent = (*game::g_entities)[client_num];
			if (!ent.client || ent.client->sess.connected == game::CON_DISCONNECTED)
			{
				console::info("No client %i\n", client_num);
				return;
			}

			send_chat_message(client_num, message);
			console::info("-> %s (%i): %s\n", ent.client->sess.name, client_num, message.data());
		}

		void connect_after_level_preload(const game::XSESSION_INFO& session, const std::string& mapname, const std::string& gametype)
		{
			console::info("Loading %s...\n", mapname.data());

			scheduler::schedule([=, challenge = server_connection_state.challenge]()
			{
				if (server_connection_state.challenge != challenge || !game::Com_FrontEnd_IsInFrontEnd())
				{
					return scheduler::cond_end;
				}

				if (!game::Com_FastFile_IsLevelPreloadComplete(mapname.data()))
				{
					return scheduler::cond_continue;
				}

				static game::XSESSION_INFO session_info{};
				session_info = session;

				game::CL_MainMP_ConnectAndPreloadMap(0, &session_info, mapname.data(), gametype.data());
				return scheduler::cond_end;
			}, scheduler::pipeline::main);
		}

		void connect_to_party(const game::XSESSION_INFO& session, const std::string& mapname, const std::string& gametype,
			const int sv_maxclients, const bool private_match)
		{
			if (game::Com_GameMode_GetActiveGameMode() != game::GAME_MODE_MP)
			{
				return;
			}

			if (game::Live_SyncOnlineDataFlags(0) != 0)
			{
				scheduler::once([=]()
				{
					connect_to_party(session, mapname, gametype, sv_maxclients, private_match);
				}, scheduler::pipeline::main, 1s);
				return;
			}

			set_match_settings(sv_maxclients, private_match);

			update_usermap(mapname);

			command::execute(utils::string::va("seta ui_mapname %s", mapname.data()), true);
			command::execute(utils::string::va("seta ui_gametype %s", gametype.data()), true);

			connect_after_level_preload(session, mapname, gametype);
		}

		void info_response_error(const std::string& error)
		{
			console::error("%s\n", error.data());
		}
	}

	bool is_server_running()
	{
		return game::SV_Loaded() && !game::Com_FrontEnd_IsInFrontEnd();
	}

	std::string clean_name(const char* name)
	{
		std::string result;
		for (auto* c = name; *c; ++c)
		{
			if (*c == '^' && c[1] >= '0' && c[1] <= '9')
			{
				++c;
				continue;
			}

			result.push_back(*c);
		}

		return result;
	}

	int get_client_count()
	{
		auto count = 0;
		for (auto i = 0u; i < *game::svs_numclients; ++i)
		{
			const auto& ent = (*game::g_entities)[i];
			if (ent.client && ent.client->sess.connected != game::CON_DISCONNECTED)
			{
				++count;
			}
		}

		return count;
	}

	int get_bot_count()
	{
		auto count = 0;
		for (auto i = 0u; i < *game::svs_numclients; ++i)
		{
			const auto& client = game::svs_clients[i];
			if (client->state != game::CS_FREE && client->testClient != game::TC_NONE)
			{
				++count;
			}
		}

		return count;
	}

	void connect(const game::netadr_t& target)
	{
		server_connection_state.host = target;
		server_connection_state.challenge = utils::cryptography::random::get_challenge();
		server_connection_state.hostDefined = true;

		console::info("Connecting to %s...\n", network::net_adr_to_string(target));

		network::send(target, "getInfo", server_connection_state.challenge);
	}

	connection_state* get_server_connection_state()
	{
		return &server_connection_state;
	}

	std::optional<discord_information> get_server_discord_info()
	{
		return server_discord_info;
	}

	void start_map(const std::string& mapname, const bool dev)
	{
		if (mapname.empty())
		{
			console::error("No map specified.\n");
			return;
		}

		if (!fastfiles::exists(mapname))
		{
			console::error("Map \"%s\" doesn't exist.\n", mapname.data());
			return;
		}

		if (is_start_requested() || game::Com_GameStart_IsActive())
		{
			console::error("A map is already loading.\n");
			return;
		}

		static const auto* frontend_scene = game::Dvar_FindVar("frontEndSceneEnabled");
		if (game::Com_FrontEnd_IsInFrontEnd() && (!frontend_scene || frontend_scene->current.enabled) && !game::Com_FrontEndScene_IsLoaded())
		{
			console::error("The menu is still loading, try again in a moment.\n");
			return;
		}

		if (dev)
		{
			command::execute("seta sv_cheats 1", true);
		}

		auto* current_mapname = game::Dvar_FindVar("mapname");
		if (current_mapname && utils::string::to_lower(current_mapname->current.string) ==
			utils::string::to_lower(mapname) && (game::SV_Loaded() && !game::Com_FrontEndScene_IsActive()))
		{
			console::info("Restarting map: %s\n", mapname.data());
			command::execute("map_restart", false);
			return;
		}

		if (game::Com_FrontEnd_IsInFrontEnd())
		{
			static const auto* party_maxplayers = game::Dvar_FindVar("party_maxplayers");
			perform_game_initialization(party_maxplayers->current.integer);
		}

		command::execute(utils::string::va("seta ui_mapname %s", mapname.data()), true);

		if (auto* gametype = game::Dvar_FindVar("g_gametype");
			gametype && gametype->current.string && gametype->current.string != "frontend"s)
		{
			command::execute(utils::string::va("seta ui_gametype %s", gametype->current.string), true);
		}

		console::info("Starting map: %s\n", mapname.data());

		if (game::SV_Loaded() && !game::Com_FrontEnd_IsInFrontEnd())
		{
			game::SV_MainMP_MatchEnd();

			if (game::environment::is_dedi())
			{
				scheduler::once([mapname]()
				{
					start_map_for_party(mapname);
				}, scheduler::pipeline::main);
				return;
			}

			request_party_start(mapname);
			return;
		}

		if (game::environment::is_dedi())
		{
			start_map_for_party(mapname);
			return;
		}

		request_party_start(mapname);
	}

	int get_client_num_by_name(const std::string& name)
	{
		for (unsigned int i = 0; !name.empty() && i < *game::svs_numclients; ++i)
		{
			const auto& ent = (*game::g_entities)[i];
			if (ent.client && clean_name(ent.client->sess.name) == name)
			{
				return i;
			}
		}

		return -1;
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			accept_clients_outside_party_session();

			party_host_start_match_hook.create(game::PartyHost_StartMatch, party_host_start_match_stub);

			command::add("map", [](const command::params& args)
			{
				if (args.size() != 2)
				{
					console::info("usage: map <mapname>\n");
					return;
				}

				start_map(args.get(1), false);
			});

			command::add("devmap", [](const command::params& args)
			{
				if (args.size() != 2)
				{
					console::info("usage: devmap <mapname>\n");
					return;
				}

				start_map(args.get(1), true);
			});

			command::add("map_restart", []()
			{
				if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
				{
					return;
				}

				game::SV_CmdsMP_RequestMapRestart(1, 0);
			});

			command::add("fast_restart", []()
			{
				if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
				{
					return;
				}

				game::SV_CmdsMP_RequestMapRestart(0, 0);
			});

			command::add("kickClient", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: kickClient <num>, <reason>(optional)\n");
					return;
				}

				if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
				{
					return;
				}

				std::string reason;
				if (params.size() > 2)
				{
					reason = params.join(2);
				}
				if (reason.empty())
				{
					reason = "EXE_PLAYERKICKED";
				}

				const auto client_num = atoi(params.get(1));
				if (client_num < 0 || static_cast<unsigned int>(client_num) >= *game::svs_numclients)
				{
					return;
				}

				kick_client(client_num, reason);
			});

			command::add("kick", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: kick <name>, <reason>(optional)\n");
					return;
				}

				if (!game::SV_Loaded() || game::Com_FrontEnd_IsInFrontEnd())
				{
					return;
				}

				std::string reason;
				if (params.size() > 2)
				{
					reason = params.join(2);
				}
				if (reason.empty())
				{
					reason = "EXE_PLAYERKICKED";
				}

				const std::string name = params.get(1);
				if (name == "all"s)
				{
					for (auto i = 0u; i < *game::svs_numclients; ++i)
					{
						kick_client(i, reason);
					}
					return;
				}

				const auto client_num = get_client_num_by_name(name);
				if (client_num < 0)
				{
					console::info("No client named \"%s\"\n", name.data());
					return;
				}

				kick_client(client_num, reason);
			});

			scheduler::once([]()
			{
				sv_say_name = game::Dvar_RegisterString("sv_sayName", "console", game::DVAR_FLAG_NONE, "Name that say and tell use");
			}, scheduler::pipeline::main);

			command::add("tell", [](const command::params& params)
			{
				if (params.size() < 3)
				{
					console::info("usage: tell <num> <message>\n");
					return;
				}

				say_to_client(params.get(1), get_say_prefix() + params.join(2));
			});

			command::add("tellraw", [](const command::params& params)
			{
				if (params.size() < 3)
				{
					console::info("usage: tellraw <num> <message>\n");
					return;
				}

				say_to_client(params.get(1), params.join(2));
			});

			command::add("say", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: say <message>\n");
					return;
				}

				if (!game::SV_Loaded())
				{
					const auto message = utils::string::va("say \"%s\"", params.join(1).data());
					game::CL_ForwardCommandToServer(0, message);
					return;
				}

				say_to_all(get_say_prefix() + params.join(1));
			});

			command::add("sayraw", [](const command::params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: sayraw <message>\n");
					return;
				}

				say_to_all(params.join(1));
			});

			command::add("connect", [](const command::params& argument)
			{
				if (argument.size() != 2)
				{
					console::info("usage: connect <ip>[:port]\n");
					return;
				}

				if (!game::Com_FrontEnd_IsInFrontEnd())
				{
					console::info("Cannot use \"connect\" command while ingame.\n");
					return;
				}

				game::netadr_t target{};
				if (!network::resolve_address(argument[1], &target))
				{
					console::error("Could not resolve address \"%s\"\n", argument[1]);
					return;
				}

				connect(target);
			});

			command::add("reconnect", []()
			{
				if (!server_connection_state.hostDefined)
				{
					console::info("Cannot connect to server.\n");
					return;
				}

				if (!game::Com_FrontEnd_IsInFrontEnd())
				{
					command::execute("disconnect");
					command::execute("reconnect");
					return;
				}

				connect(server_connection_state.host);
			});

			network::on("getInfo", [](const game::netadr_t& target, const std::string_view& data)
			{
				static const auto* xblive_privatematch = game::Dvar_FindVar("xblive_privatematch");

				const auto* session = get_host_session_info();
				const auto running = game::SV_Loaded() && !game::Com_FrontEndScene_IsActive();

				utils::info_string info{};
				info.set("challenge", std::string{ data });
				info.set("gamename", "IW8");
				info.set("hostname", get_dvar_string("sv_hostname"));
				info.set("gametype", get_dvar_string("g_gametype"));
				info.set("mapname", get_dvar_string("mapname"));
				info.set("clients", utils::string::va("%i", running ? get_client_count() : 0));
				info.set("bots", utils::string::va("%i", running ? get_bot_count() : 0));
				info.set("dedicated", utils::string::va("%i", game::environment::is_dedi()));
				info.set("isPrivate", get_dvar_string("g_password").empty() ? "0" : "1");
				info.set("fs_game", get_dvar_string("fs_game"));
				info.set("sv_motd", get_dvar_string("sv_motd"));
				info.set("sv_discordImageUrl", get_dvar_string("sv_discordImageUrl"));
				info.set("sv_discordImageText", get_dvar_string("sv_discordImageText"));
				info.set("sv_maxclients", utils::string::va("%i", *game::svs_numclients));
				info.set("protocol", utils::string::va("%i", PROTOCOL));
				info.set("playmode", utils::string::va("%i", game::Com_GameMode_GetActiveGameMode()));
				info.set("sv_running", utils::string::va("%i", running));
				info.set("privatematch", utils::string::va("%i", xblive_privatematch->current.enabled));
				info.set("sessioninfo", session && running ? to_hex(session, sizeof(*session)) : "");

				const auto checksum_separator = "\\"s;
				network::send(target, "infoResponse", info.build() + checksum_separator, '\n');
			});

			network::on("infoResponse", [](const game::netadr_t& target, const std::string_view& data)
			{
				const utils::info_string info{ data };
				server_list::handle_info_response(target, info);

				if (!server_connection_state.hostDefined || server_connection_state.host != target)
				{
					return;
				}

				if (std::atoi(info.get("protocol").data()) != PROTOCOL)
				{
					info_response_error("Connection failed: Invalid protocol.");
					return;
				}

				if (info.get("challenge") != server_connection_state.challenge)
				{
					info_response_error("Connection failed: Invalid challenge.");
					return;
				}

				if (info.get("gamename") != "IW8"s)
				{
					info_response_error("Connection failed: Invalid gamename.");
					return;
				}

				if (game::GameModeType(std::atoi(info.get("playmode").data())) != game::Com_GameMode_GetActiveGameMode())
				{
					info_response_error("Connection failed: Invalid playmode.");
					return;
				}

				if (!std::atoi(info.get("sv_running").data()))
				{
					info_response_error("Connection failed: Server not running.");
					return;
				}

				const auto mapname = info.get("mapname");
				if (mapname.empty())
				{
					info_response_error("Connection failed: Invalid map.");
					return;
				}

				if (!fastfiles::exists(mapname))
				{
					info_response_error(utils::string::va("Connection failed: Map %s is not installed.", mapname.data()));
					return;
				}

				const auto gametype = info.get("gametype");
				if (gametype.empty())
				{
					info_response_error("Connection failed: Invalid gametype.");
					return;
				}

				const auto sv_maxclients = std::atoi(info.get("sv_maxclients").data());
				if (!sv_maxclients)
				{
					info_response_error("Connection failed: Invalid sv_maxclients.");
					return;
				}

				game::XSESSION_INFO session{};
				if (!from_hex(info.get("sessioninfo"), &session, sizeof(session)))
				{
					info_response_error("Connection failed: Server has no session.");
					return;
				}

				set_first_local_address(&session, target);

				server_connection_state.max_clients = sv_maxclients;
				server_connection_state.hostname = info.get("hostname");

				discord_information discord_info{};
				discord_info.image = info.get("sv_discordImageUrl");
				discord_info.image_text = info.get("sv_discordImageText");

				server_discord_info.reset();
				if (!discord_info.image.empty() || !discord_info.image_text.empty())
				{
					server_discord_info.emplace(discord_info);
				}

				const auto private_match = std::atoi(info.get("privatematch").data()) != 0;

				console::info("Joining %s on %s (%s)\n", network::net_adr_to_string(target), mapname.data(), gametype.data());

				scheduler::once([=]()
				{
					connect_to_party(session, mapname, gametype, sv_maxclients, private_match);
				}, scheduler::pipeline::main);
			});
		}
	};
}

REGISTER_COMPONENT(party::component)
