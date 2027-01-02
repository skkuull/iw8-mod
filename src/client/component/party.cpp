#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "party.hpp"

#include "game/game.hpp"

#include "game/engine/qcommon/com_frontend_scene.hpp"
#include "game/engine/server/sv_client.hpp"

#include "command.hpp"
#include "console.hpp"
#include "download.hpp"
#include "fastfiles.hpp"
#include "loadscreen.hpp"
#include "mods.hpp"
#include "network.hpp"
#include "scheduler.hpp"
#include "server_list.hpp"

#include "utils/hash.hpp"

#include <utils/concurrency.hpp>
#include <utils/cryptography.hpp>
#include <utils/hook.hpp>
#include <utils/info_string.hpp>
#include <utils/string.hpp>
#include <utils/thread.hpp>

namespace party
{
	namespace
	{
		utils::hook::detour party_host_start_match_hook;

		struct fastdl_file
		{
			std::string prefix;
			std::string extension;
			std::string name;
			bool optional;
		};

		struct cached_hash
		{
			std::filesystem::file_time_type write_time;
			std::string hash;
		};

		struct server_content
		{
			std::optional<std::string> mod;
			std::vector<download::file_t> files;
		};

		const std::vector<fastdl_file> mod_files =
		{
			{ "", ".ff", "mod_hash", false },
			{ "", ".sabl", "sabl_hash", true },
			{ "", ".sabs", "sabs_hash", true },
		};

		utils::concurrency::container<std::unordered_map<std::string, cached_hash>> hash_cache;
		game::msg_t* new_map_message{};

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

		const std::vector<fastdl_file>& get_usermap_files()
		{
			static const std::vector<fastdl_file> usermap_files =
			{
				{ "", ".arena", "usermap_arena_hash", true },
				{ "", "_load.ff", "usermap_load_hash", true },
				{ "", ".sabl", "usermap_sabl_hash", true },
				{ "", ".sabs", "usermap_sabs_hash", true },
				{ game::SEH_GetCurrentLanguageCode() + "_"s, ".ff", "usermap_loc_hash", true },
				{ "", ".ff", "usermap_hash", false },
			};

			return usermap_files;
		}

		std::string get_usermap_file_path(const std::string& mapname, const fastdl_file& file)
		{
			return "usermaps/" + mapname + "/" + file.prefix + mapname + file.extension;
		}

		std::string get_mod_file_path(const std::string& mod, const fastdl_file& file)
		{
			return mod + "/mod" + file.extension;
		}

		bool is_valid_map_name(const std::string& mapname)
		{
			return !mapname.empty() && std::ranges::all_of(mapname, [](const unsigned char c)
			{
				return std::isalnum(c) || c == '_';
			});
		}

		std::string get_cached_hash(const std::string& file)
		{
			std::error_code error{};
			const auto write_time = std::filesystem::last_write_time(file, error);

			return hash_cache.access<std::string>([&](const std::unordered_map<std::string, cached_hash>& cache)
			{
				const auto entry = cache.find(file);
				return !error && entry != cache.end() && entry->second.write_time == write_time ? entry->second.hash : std::string{};
			});
		}

		std::string get_file_hash(const std::string& file, const int job = 0)
		{
			auto hash = get_cached_hash(file);
			std::error_code error{};
			const auto write_time = std::filesystem::last_write_time(file, error);
			if (!hash.empty() || error)
			{
				return hash;
			}

			hash = utils::hash::get_file_hash(file, [&](const std::uint64_t progress, const std::uint64_t total)
			{
				download::set_progress(job, progress, total);
				return !job || !download::is_aborted(job);
			});

			if (!hash.empty())
			{
				hash_cache.access([&](std::unordered_map<std::string, cached_hash>& cache)
				{
					cache[file] = { write_time, hash };
				});
			}

			return hash;
		}

		void generate_hashes(const std::string& mapname)
		{
			std::vector<std::string> files{};
			if (fastfiles::usermap_exists(mapname))
			{
				for (const auto& file : get_usermap_files())
				{
					files.emplace_back(get_usermap_file_path(mapname, file));
				}
			}

			const auto mod = mods::get_current();
			for (const auto& file : mod_files)
			{
				if (!mod.empty())
				{
					files.emplace_back(get_mod_file_path(mod, file));
				}
			}

			if (files.empty())
			{
				return;
			}

			utils::thread::create_named_thread("File Hashes", [files]()
			{
				for (const auto& file : files)
				{
					get_file_hash(file);
				}
			}).detach();
		}

		void add_content_info(utils::info_string& info, const std::string& mapname)
		{
			info.set("sv_wwwBaseUrl", get_dvar_string("sv_wwwBaseUrl"));

			if (fastfiles::usermap_exists(mapname))
			{
				info.set("maptitle", game::UI_GetMapDisplayName(mapname.data()));
				for (const auto& file : get_usermap_files())
				{
					info.set(file.name, get_cached_hash(get_usermap_file_path(mapname, file)));
				}
			}

			const auto mod = mods::get_current();
			info.set("fs_game", mod);

			for (const auto& file : mod_files)
			{
				if (!mod.empty())
				{
					info.set(file.name, get_cached_hash(get_mod_file_path(mod, file)));
				}
			}
		}

		void check_file(const int job, const utils::info_string& info, const fastdl_file& file, const std::string& path,
			std::vector<download::file_t>& files)
		{
			const auto source_hash = info.get(file.name);
			if (source_hash.empty())
			{
				if (!file.optional)
				{
					throw std::runtime_error(utils::string::va("The server still prepares %s. Try again in a moment.", path.data()));
				}

				return;
			}

			if (!utils::hash::has_same_size(path, source_hash) || get_file_hash(path, job) != source_hash)
			{
				files.emplace_back(path, source_hash);
			}
		}

		void check_mod(const int job, const utils::info_string& info, const std::string& current_mod, server_content& content)
		{
			const auto server_mod = info.get("fs_game");
			const auto is_loaded = utils::string::to_lower(server_mod) == utils::string::to_lower(current_mod);
			if (server_mod.empty())
			{
				if (!is_loaded)
				{
					content.mod = "";
				}

				return;
			}

			if (!mods::is_valid(server_mod))
			{
				throw std::runtime_error(utils::string::va("The server uses an invalid mod name: %s", server_mod.data()));
			}

			for (const auto& file : mod_files)
			{
				check_file(job, info, file, get_mod_file_path(server_mod, file), content.files);
			}

			if (!content.files.empty())
			{
				if (!current_mod.empty())
				{
					content.mod = "";
				}
			}
			else if (!is_loaded)
			{
				content.mod = server_mod;
			}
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
			generate_hashes(mapname);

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
					utils::string::va("%c \"\x1F%s\"", 'T', message.data()));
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

		void reconnect_from_match()
		{
			command::execute("disconnect");

			scheduler::schedule([]()
			{
				if (!game::Com_FrontEnd_IsInFrontEnd() || game::Com_GameStart_IsActive() || !*game::luaVM)
				{
					return scheduler::cond_continue;
				}

				connect(server_connection_state.host);
				return scheduler::cond_end;
			}, scheduler::pipeline::main, 1s);
		}

		void apply_content(const game::netadr_t& target, const utils::info_string& info, const server_content& content,
			const std::function<void()>& on_ready)
		{
			if (content.mod)
			{
				mods::load(*content.mod, [=]()
				{
					if (content.files.empty())
					{
						connect(target);
						return;
					}

					download::start_download(target, info, content.files);
				});
				return;
			}

			if (!content.files.empty())
			{
				download::start_download(target, info, content.files);
				return;
			}

			on_ready();
		}

		void prepare_content(const game::netadr_t& target, const utils::info_string& info, const std::function<void()>& on_ready)
		{
			const auto mapname = info.get("mapname");
			const auto is_stock_map = fastfiles::is_stock_map(mapname);
			const auto current_mod = mods::get_current();
			if (is_stock_map && current_mod.empty() && info.get("fs_game").empty())
			{
				on_ready();
				return;
			}

			if (!is_stock_map && !is_valid_map_name(mapname))
			{
				download::show_error("The server uses an invalid map name.");
				return;
			}

			const auto job = download::begin("Checking files");
			utils::thread::create_named_thread("File Check", [=]()
			{
				server_content content{};

				try
				{
					check_mod(job, info, current_mod, content);
					for (const auto& file : get_usermap_files())
					{
						if (!is_stock_map)
						{
							check_file(job, info, file, get_usermap_file_path(mapname, file), content.files);
						}
					}
				}
				catch (const std::exception& e)
				{
					download::fail(job, e.what());
					return;
				}

				scheduler::once([=]()
				{
					if (download::is_aborted(job))
					{
						return;
					}

					download::finish(job);
					apply_content(target, info, content, on_ready);
				}, scheduler::pipeline::main);
			}).detach();
		}

		void net_out_of_band_print_new_map_stub(const game::netadr_t* address, const char* text)
		{
			std::string message = text;
			const auto lines = utils::string::split(message, '\n');
			const auto new_map = lines.size() > 1 ? lines[1] : std::string{};

			if (fastfiles::usermap_exists(new_map))
			{
				message.push_back('\n');
				for (const auto& file : get_usermap_files())
				{
					message.append(get_cached_hash(get_usermap_file_path(new_map, file)) + "\n");
				}
			}

			utils::hook::invoke<void>(0x1410D8BA0, address, message.data());
		}

		char* msg_read_new_map_gametype_stub(game::msg_t* msg, char* string, const unsigned int max_chars)
		{
			new_map_message = msg;
			return game::MSG_ReadStringLine(msg, string, max_chars);
		}

		bool has_usermap_of_server(const std::string& mapname)
		{
			if (!fastfiles::usermap_exists(mapname))
			{
				return false;
			}

			for (const auto& file : get_usermap_files())
			{
				char buffer[0x100]{};
				const std::string source_hash = game::MSG_ReadStringLine(new_map_message, buffer, sizeof(buffer));
				if (source_hash.empty())
				{
					continue;
				}

				const auto path = get_usermap_file_path(mapname, file);
				const auto hash = get_cached_hash(path);
				if (!utils::hash::has_same_size(path, source_hash) || (!hash.empty() && hash != source_hash))
				{
					return false;
				}
			}

			return true;
		}

		void prepare_for_map_restart_stub(const int client_num, const char* mapname, const char* gametype)
		{
			if (!game::SV_Loaded() && !fastfiles::is_stock_map(mapname) && !has_usermap_of_server(mapname))
			{
				console::info("Map %s is not installed, connecting again to download it\n", mapname);
				reconnect_from_match();
				return;
			}

			if (!game::SV_Loaded())
			{
				update_usermap(mapname);
			}

			utils::hook::invoke<void>(0x1415EB7B0, client_num, mapname, gametype);
		}

		void check_usermap_on_map_change()
		{
			utils::hook::call(0x14137B4C9, net_out_of_band_print_new_map_stub);
			utils::hook::call(0x1415E7FA3, msg_read_new_map_gametype_stub);
			utils::hook::call(0x1415E7FB2, prepare_for_map_restart_stub);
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
			download::show_error(error);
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

	void refresh_maps()
	{
		loadscreen::refresh_map_table();

		if (game::DB_FindXAssetHeader(game::ASSET_TYPE_RAWFILE, "mp/basemaps.arena", 0).data)
		{
			game::UI_UpdateArenas();
		}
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
			check_usermap_on_map_change();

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
				game::Dvar_RegisterString("sv_wwwBaseUrl", "", game::DVAR_FLAG_NONE, "Web address of the folder that holds mods and usermaps for downloads");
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
				add_content_info(info, get_dvar_string("mapname"));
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
					prepare_content(target, info, [=]()
					{
						connect_to_party(session, mapname, gametype, sv_maxclients, private_match);
					});
				}, scheduler::pipeline::main);
			});
		}
	};
}

REGISTER_COMPONENT(party::component)
