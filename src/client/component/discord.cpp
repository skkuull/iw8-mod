#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "console.hpp"
#include "network.hpp"
#include "party.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

#include <utils/cryptography.hpp>
#include <utils/string.hpp>

#include <discord_rpc.h>

namespace discord
{
	namespace
	{
		struct discord_presence_strings_t
		{
			std::string state;
			std::string details;
			std::string small_image_key;
			std::string small_image_text;
			std::string large_image_key;
			std::string party_id;
			std::string join_secret;
		};

		DiscordRichPresence discord_presence{};
		discord_presence_strings_t discord_strings;

		const char* get_large_image_name()
		{
			switch (game::Com_GameMode_GetActiveGameMode())
			{
			case game::GAME_MODE_SP:
				return "menu_singleplayer";
			case game::GAME_MODE_CP:
				return "menu_coop";
			case game::GAME_MODE_MP:
			default:
				return "menu_multiplayer";
			}
		}

		void update_discord_frontend()
		{
			auto mode = game::Com_GameMode_GetActiveGameMode();
			if (mode == game::GAME_MODE_NONE)
			{
				mode = game::GAME_MODE_MP;
			}

			discord_presence.details = game::G_GAME_MODE_STRINGS_FORMATTED[mode];
			discord_presence.state = "Main Menu";
			discord_presence.largeImageKey = get_large_image_name();
			discord_presence.startTimestamp = 0;

			Discord_UpdatePresence(&discord_presence);
		}

		int get_snapshot_client_count()
		{
			const auto* client = game::ms_activeClients[0];
			return client && client->snap.state[0] == 1 ? static_cast<int>(client->snap.numClients) : 0;
		}

		void set_private_match_presence()
		{
			static const auto* ui_maxclients = game::Dvar_FindVar("ui_maxclients");

			discord_strings.state = "Private Match";
			discord_presence.partyMax = ui_maxclients ? ui_maxclients->current.integer : 12;
			discord_presence.partyPrivacy = DISCORD_PARTY_PRIVATE;
		}

		void set_server_presence()
		{
			const auto* server_connection_state = party::get_server_connection_state();
			if (!server_connection_state->hostDefined)
			{
				return;
			}

			const std::string server_ip_port = network::net_adr_to_string(server_connection_state->host);

			discord_strings.state = utils::string::strip(server_connection_state->hostname);
			discord_strings.party_id = utils::cryptography::sha1::compute(server_ip_port, true).substr(0, 8);
			discord_strings.join_secret = server_ip_port;
			discord_presence.partyMax = server_connection_state->max_clients;
			discord_presence.partyPrivacy = DISCORD_PARTY_PUBLIC;

			const auto server_discord_info = party::get_server_discord_info();
			if (server_discord_info.has_value())
			{
				discord_strings.small_image_key = server_discord_info->image;
				discord_strings.small_image_text = server_discord_info->image_text;
			}
		}

		void update_discord_ingame()
		{
			static const auto* ui_mapname = game::Dvar_FindVar("ui_mapname");
			static const auto* ui_gametype = game::Dvar_FindVar("ui_gametype");

			const std::string mapname = ui_mapname ? ui_mapname->current.string : "";
			const std::string gametype = ui_gametype ? ui_gametype->current.string : "";

			discord_strings.large_image_key = mapname;

			const auto mode = game::Com_GameMode_GetActiveGameMode();
			if (mode == game::GAME_MODE_CP || mode == game::GAME_MODE_MP)
			{
				discord_strings.details = game::UI_GetGameTypeDisplayName(gametype.data());
				discord_strings.details.append(" on ");
				discord_strings.details.append(game::UI_GetMapDisplayName(mapname.data()));

				discord_presence.partySize = get_snapshot_client_count();

				if (party::is_server_running())
				{
					set_private_match_presence();
				}
				else
				{
					set_server_presence();
				}
			}
			else if (mode == game::GAME_MODE_SP)
			{
				discord_strings.details = mapname;
			}

			if (discord_presence.startTimestamp == 0)
			{
				discord_presence.startTimestamp = std::chrono::duration_cast<std::chrono::seconds>(
					std::chrono::system_clock::now().time_since_epoch()).count();
			}

			discord_presence.state = discord_strings.state.data();
			discord_presence.details = discord_strings.details.data();
			discord_presence.smallImageKey = discord_strings.small_image_key.data();
			discord_presence.smallImageText = discord_strings.small_image_text.data();
			discord_presence.largeImageKey = discord_strings.large_image_key.data();
			discord_presence.partyId = discord_strings.party_id.data();
			discord_presence.joinSecret = discord_strings.join_secret.data();

			Discord_UpdatePresence(&discord_presence);
		}

		void update_discord()
		{
			const auto saved_time = discord_presence.startTimestamp;
			discord_presence = {};
			discord_presence.startTimestamp = saved_time;
			discord_strings = {};

			if (!game::CL_IsGameClientActive(0) || game::Com_FrontEndScene_IsActive())
			{
				update_discord_frontend();
			}
			else
			{
				update_discord_ingame();
			}
		}

		void ready(const DiscordUser* request)
		{
			DiscordRichPresence presence{};
			presence.instance = 1;
			presence.state = "";
			console::info("Discord: Ready on %s (%s)\n", request->username, request->userId);
			Discord_UpdatePresence(&presence);
		}

		void errored(const int error_code, const char* message)
		{
			console::error("Discord: %s (%i)\n", message, error_code);
		}

		void join_game(const char* join_secret)
		{
			scheduler::once([secret = std::string{ join_secret }]()
			{
				if (!game::Com_FrontEnd_IsInFrontEnd())
				{
					console::info("Discord: Leave the current match before you join a server.\n");
					return;
				}

				game::netadr_t target{};
				if (!network::resolve_address(secret, &target))
				{
					console::error("Discord: Could not resolve address \"%s\"\n", secret.data());
					return;
				}

				console::info("Discord: Connecting to server '%s'\n", secret.data());
				party::connect(target);
			}, scheduler::pipeline::main);
		}

		void join_request(const DiscordUser* request)
		{
			console::debug("Discord: Join request from %s (%s)\n", request->username, request->userId);
			Discord_Respond(request->userId, DISCORD_REPLY_IGNORE);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			DiscordEventHandlers handlers{};
			handlers.ready = ready;
			handlers.errored = errored;
			handlers.disconnected = errored;
			handlers.joinGame = join_game;
			handlers.joinRequest = join_request;

			Discord_Initialize("1215500480873103400", &handlers, 1, nullptr);

			scheduler::loop(Discord_RunCallbacks, scheduler::pipeline::async, 500ms);
			scheduler::loop(update_discord, scheduler::pipeline::main, 5s);

			initialized_ = true;
		}

		void pre_destroy() override
		{
			if (initialized_)
			{
				Discord_Shutdown();
			}
		}

	private:
		bool initialized_ = false;
	};
}

REGISTER_COMPONENT(discord::component)
