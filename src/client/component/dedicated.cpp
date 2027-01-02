#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include "command.hpp"
#include "console.hpp"
#include "dvars.hpp"
#include "network.hpp"
#include "party.hpp"
#include "scheduler.hpp"
#include "server_list.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace dedicated
{
	namespace
	{
		void disable_function(const std::size_t address)
		{
			utils::hook::set<std::uint8_t>(address, 0xC3);
		}

		template <typename T>
		void disable_function(const game::symbol<T>& function)
		{
			disable_function(reinterpret_cast<std::size_t>(function.get()));
		}

		template <typename T>
		void replace_function(const game::symbol<T>& function, void* replacement)
		{
			utils::hook::jump(reinterpret_cast<std::size_t>(function.get()), replacement, true);
		}

		void init_texture_pools()
		{
			utils::hook::invoke<void>(0x140EE1550);
		}

		void init_dedicated_server()
		{
			*game::cls_rendererStarted = 1;

			static auto initialized = false;
			if (initialized)
			{
				return;
			}

			initialized = true;

			game::R_RegisterDvars();
			game::R_RegisterCmds();
			init_texture_pools();
			game::R_LoadGraphicsAssets();
		}

		bool are_server_fences_complete()
		{
			const auto playlists_pending = 1u << 2;
			const auto patch_manifest_pending = 1u << 16;
			const auto daily_login_pending = 1u << 19;
			const auto client_only_fences = playlists_pending | patch_manifest_pending | daily_login_pending;

			return (game::Live_SyncOnlineDataFlags(0) & ~client_only_fences) == 0;
		}

		void send_heartbeat()
		{
			static const auto* sv_lanOnly = game::Dvar_FindVar("sv_lanOnly");
			if (sv_lanOnly->current.enabled)
			{
				return;
			}

			server_list::request_master_server([](const game::netadr_t& address)
			{
				network::send(address, "heartbeat", "IW8");
			});
		}

		void start_heartbeat()
		{
			scheduler::once(send_heartbeat, scheduler::pipeline::main);
			scheduler::loop(send_heartbeat, scheduler::pipeline::main, 1min);
			command::add("heartbeat", send_heartbeat);
		}

		void start_server()
		{
			command::execute("exec default_mp.cfg", true);

			game::Com_Printf(0, "==================================\n");
			game::Com_Printf(0, "Server started!\n");
			game::Com_Printf(0, "==================================\n");

			game::Cmd_RemoveCommand("disconnect");
			game::Com_AddStartupCommands();

			start_heartbeat();
		}

		void com_add_startup_commands_stub()
		{
			scheduler::schedule([]()
			{
				if (!are_server_fences_complete())
				{
					return scheduler::cond_continue;
				}

				scheduler::once(start_server, scheduler::pipeline::main, 1s);
				return scheduler::cond_end;
			}, scheduler::pipeline::main);
		}

		void update_server_state()
		{
			static auto running_level = -1;

			if (!party::is_server_running())
			{
				running_level = -1;
				console::set_title("IW8-Mod Dedicated Server");
				return;
			}

			static const auto* sv_hostname = game::Dvar_FindVar("sv_hostname");

			const std::string mapname = game::Dvar_FindVar("mapname")->current.string;
			const std::string gametype = game::Dvar_FindVar("g_gametype")->current.string;
			const auto hostname = utils::string::strip(sv_hostname->current.string);
			const auto max_clients = static_cast<int>(*game::svs_numclients);

			console::set_title(utils::string::va("%s on %s (%i/%i)", hostname.data(), mapname.data(), party::get_client_count(), max_clients));

			const auto restart_count_bits = 4;
			const auto level = *game::sv_serverId_value >> restart_count_bits;
			if (running_level != level)
			{
				running_level = level;
				game::DB_BackendCallbacks_CancelAllAndFlush();
				game::Com_Printf(0, "Server is running: %s, %s, %i slots, port %u\n", mapname.data(), gametype.data(), max_clients, network::get_port());
				game::Com_Printf(0, "Join on this PC with: connect 127.0.0.1:%u\n", network::get_port());
				game::Com_Printf(0, "Type 'status' for the player list, 'quit' to stop the server\n");
			}
		}

		bool party_is_server_dedicated_stub()
		{
			return true;
		}

		void gscr_is_using_match_rules_data_stub(game::scrContext_t* context)
		{
			game::Scr_AddInt(context, 0);
		}

		void kill_server()
		{
			game::SV_MainMP_KillLocalServer();
			*game::g_quitRequested = true;
		}

		void defer_startup_commands()
		{
			utils::hook::call(0x1412AF2D6, com_add_startup_commands_stub);
		}

		void disable_gpu_hang_detection()
		{
			utils::hook::set<std::uint8_t>(0x1412D0A20, 0xEB);
		}

		void disable_renderer()
		{
			replace_function(game::CL_Main_InitRenderer, init_dedicated_server);
			replace_function(game::CL_Screen_Update, game::Com_SleepToFrameEnd.get());

			disable_function(game::R_InitOnce);
			disable_function(game::R_LoadWorld);
			disable_function(game::R_UnloadWorld);
			disable_function(game::R_Shutdown);
			disable_function(game::Com_FastFile_Frame_FrontEnd);
			disable_function(game::Com_CheckRecommendedSettings);
		}

		void skip_render_frame_wait_in_level_load()
		{
			utils::hook::nop(0x140F63944, 2);
		}

		void skip_pipeline_state_creation()
		{
			disable_function(0x140ECE7E0);
			disable_function(0x140ECE720);
			disable_function(0x14194BEE0);
		}

		void write_null_buffer(game::GfxWrappedBuffer* buffer)
		{
			utils::hook::invoke<void>(0x1418DD120, buffer);
			buffer->dataFlags = 0;
		}

		void write_null_rw_buffer(game::GfxWrappedRWBuffer* buffer)
		{
			write_null_buffer(buffer);
			utils::hook::invoke<void>(0x1418BCA10, &buffer->rwView);
		}

		void skip_gpu_buffer_creation()
		{
			utils::hook::nop(0x1418D9F34, 2);
			utils::hook::nop(0x1418D9FC3, 2);
			utils::hook::jump(0x1418D9B45, 0x1418D9BDD);

			utils::hook::jump(0x1418D9C30, write_null_buffer, true);
			utils::hook::jump(0x1418D9CD0, write_null_rw_buffer, true);
			utils::hook::jump(0x1418DAAE0, write_null_buffer, true);
			utils::hook::jump(0x1418DABF0, write_null_rw_buffer, true);

			disable_function(0x1418C8170);
			disable_function(0x14194B9D0);
		}

		void skip_descriptor_release()
		{
			disable_function(0x1418BE410);
		}

		void write_null_texture_views(const void*, const void*, void* views)
		{
			std::memcpy(views, reinterpret_cast<const void*>(0x14732FB20), 0x40);
		}

		void skip_texture_creation()
		{
			utils::hook::jump(0x140EE09B0, write_null_texture_views, true);
			disable_function(0x141937C60);
		}

		void skip_renderer_memory_release_on_quit()
		{
			disable_function(0x141942D20);
		}

		void skip_video_reconfiguration()
		{
			utils::hook::jump(0x1415C2687, 0x1415C26A8);
		}

		void skip_safe_mode_dialog()
		{
			utils::hook::set<std::uint8_t>(0x1413FF3D7, 0xEB);
		}

		void free_upload_memory_without_gpu_wait()
		{
			utils::hook::nop(0x140D88BFB, 2);
		}

		void allow_remote_client_in_first_slot()
		{
			utils::hook::nop(0x14136F10D, 3);
		}

		void resend_dropped_gamestate_to_remote_clients()
		{
			utils::hook::nop(0x14136FFC6, 2);
		}

		void add_client_at_accepted_address_stub(game::netadr_t* from, const unsigned int client_num)
		{
			if (from->type != game::NA_LOOPBACK)
			{
				game::netadr_t accepted_address{};
				game::NetConnection_GetNetadr(&game::svs_clients[client_num]->clientConnection, &accepted_address);
				from->addrHandleIndex = accepted_address.addrHandleIndex;
			}

			game::SvClientMP_AddClientAtAddress(from, client_num);
		}

		void register_remote_clients_at_accepted_address()
		{
			utils::hook::call(0x14136F2F0, add_client_at_accepted_address_stub);
			utils::hook::call(0x141372D0F, add_client_at_accepted_address_stub);
		}

		void skip_client_config_load()
		{
			disable_function(0x1410AEEC0);
		}

		void disable_local_client()
		{
			disable_function(game::PartyHost_AddLocalPlayer);
			disable_function(game::CL_MainMP_CheckForResend);
			disable_function(game::CL_MainMP_Frame);
			disable_function(game::LUI_CoD_Init);
			disable_function(game::Voice_Init);
			disable_function(game::Com_WriteConfig);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (!game::environment::is_dedi())
			{
				return;
			}

			dvars::override::register_int("party_maxplayers", 18, 1, 18, game::DVAR_FLAG_NONE);

			scheduler::once([]()
			{
				game::Dvar_RegisterBool("dedicated", true, game::DVAR_FLAG_READ, "Dedicated server");
				game::Dvar_RegisterBool("sv_lanOnly", true, game::DVAR_FLAG_NONE, "Don't send heartbeat");
				game::Dvar_RegisterString("sv_hostname", "IW8-Mod Default Server", game::DVAR_FLAG_REPLICATED, "Host name of the server");
				game::Dvar_RegisterString("sv_motd", "", game::DVAR_FLAG_NONE, "Description in the server browser");
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_MP);
			}, scheduler::pipeline::main);

			console::info("Starting dedicated server, map load takes up to 2 minutes\n");
			scheduler::loop(update_server_state, scheduler::pipeline::main, 1s);

			disable_gpu_hang_detection();
			disable_renderer();
			skip_render_frame_wait_in_level_load();
			skip_pipeline_state_creation();
			skip_gpu_buffer_creation();
			skip_descriptor_release();
			skip_texture_creation();
			free_upload_memory_without_gpu_wait();
			skip_renderer_memory_release_on_quit();
			skip_video_reconfiguration();
			skip_safe_mode_dialog();
			disable_local_client();
			skip_client_config_load();
			allow_remote_client_in_first_slot();
			resend_dropped_gamestate_to_remote_clients();
			register_remote_clients_at_accepted_address();
			defer_startup_commands();

			replace_function(game::Party_IsServerDedicated, party_is_server_dedicated_stub);
			replace_function(game::GScr_IsUsingMatchRulesData, gscr_is_using_match_rules_data_stub);

			command::add("killserver", kill_server);
		}
	};
}

REGISTER_COMPONENT(dedicated::component)
