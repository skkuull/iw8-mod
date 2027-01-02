#include <std_include.hpp>

#include "dvars.hpp"
#include "version.hpp"
#include "game/game.hpp"
#include "game/dvars.hpp"
#include "localized_strings.hpp"
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>
#include "command.hpp"
#include "console.hpp"
#include "scheduler.hpp"
#include "fastfiles.hpp"
#include "filesystem.hpp"

namespace patches
{
	namespace
	{
		utils::hook::detour com_error_hook;
		utils::hook::detour db_read_raw_file_hook;
		utils::hook::detour com_register_common_dvars_hook;
		utils::hook::detour sv_update_user_info_hook;
		utils::hook::detour com_game_mode_supports_feature_hook;

		std::vector<std::string> dvar_save_variables;

		void set_unavailable_localize()
		{
			const char* text = "^1NOT AVAILABLE";
			constexpr std::array<const char*, 26> map_list =
			{
				"LUA_MENU/MAPNAME_ANIYAH",
				"LUA_MENU/MAPNAME_DEADZONE",
				"LUA_MENU/MAPNAME_M_CAGE",
				"LUA_MENU/MAPNAME_CAVE_AM",
				"LUA_MENU/MAPNAME_CAVE",
				"LUA_MENU/MAPNAME_M_CARGO",
				"LUA_MENU/MAPNAME_CRASH2",
				"LUA_MENU/MAPNAME_M_OVERUNDER",
				"LUA_MENU/MAPNAME_EUPHRATES",
				"LUA_MENU/MAPNAME_RAID",
				"LUA_MENU/MAPNAME_M_SHOWERS",
				"LUA_MENU/MAPNAME_RUNNER_AM",
				"LUA_MENU/MAPNAME_RUNNER",
				"LUA_MENU/MAPNAME_HACKNEY_AM",
				"LUA_MENU/MAPNAME_HACKNEY_YARD",
				"LUA_MENU/MAPNAME_M_HILL",
				"LUA_MENU/MAPNAME_PICCADILLY",
				"LUA_MENU/MAPNAME_M_PINE",
				"LUA_MENU/MAPNAME_SPEAR_AM",
				"LUA_MENU/MAPNAME_SPEAR",
				"LUA_MENU/MAPNAME_PETROGRAD",
				"LUA_MENU/MAPNAME_M_STACK",
				"LUA_MENU/MAPNAME_VACANT",
				"LUA_MENU/LOCAL_COOP_DESC",
				"MENU/CAMPAIGN",
				"LUA_MENU/CAMPAIGN_DESC"
			};

			for (const auto &map : map_list)
			{
				localized_strings::override(map, text);
			}

			localized_strings::override("MENU_SP/CAMPAIGN", "^1CAMPAIGN^7");
			localized_strings::override("LUA_MENU/LOCAL_COOP_CAPS", "^1CO-OP^7");
			localized_strings::override("LUA_MENU/LOCAL_MULTIPLAYER_CAPS", "^-MULTIPLAYER^7");
			localized_strings::override("LUA_MENU/LOCAL_MULTIPLAYER_DESC", "Play ^-IW8-Mod^7 Multiplayer!");
		}

		void com_error_stub(const int error, const char* msg, ...)
		{
			char buffer[2048]{};
			va_list ap;

			va_start(ap, msg);
			vsnprintf_s(buffer, _TRUNCATE, msg, ap);
			va_end(ap);

			console::error("Com_Error: %s (called from 0x%llX)\n", buffer, reinterpret_cast<uintptr_t>(_ReturnAddress()));

			com_error_hook.invoke<void>(error, "%s", buffer);
		}

		const char* db_read_raw_file_stub(const char* filename, char* buffer, const int size)
		{
			std::string data{};
			if (filesystem::read_file(filename, &data))
			{
				snprintf(buffer, size, "%s\n", data.data());
				return buffer;
			}

			return db_read_raw_file_hook.invoke<const char*>(filename, buffer, size);
		}

		std::string get_login_username()
		{
			char username[UNLEN + 1];
			DWORD username_len = UNLEN + 1;
			if (!GetUserNameA(username, &username_len))
			{
				return "UnnamedPlayer";
			}

			return std::string{ username, username_len - 1 };
		}

		void com_register_common_dvars_stub()
		{
			game::dvar_t* name_dvar = nullptr;
			game::dvar_t* com_maxfps = nullptr;

			// Register name dvar
			name_dvar = game::Dvar_RegisterString("name", get_login_username().data(), game::DVAR_FLAG_SAVED, "Player name.");

			// Register com_maxfpx dvar
			com_maxfps = game::Dvar_RegisterInt("com_maxfps", 0, 0, 1000, game::DVAR_FLAG_SAVED, "Cap frames per second");

			return com_register_common_dvars_hook.invoke<void>();
		}

		const char* live_get_local_client_name()
		{
			static const auto* name = game::Dvar_FindVar("name");
			return name->current.string;
		}

		void sv_update_user_info_stub(void* client)
		{
			if (!strlen(game::Info_ValueForKey(game::SV_Cmd_Argv(1), "platform")))
			{
				return;
			}

			return sv_update_user_info_hook.invoke<void>(client);
		}

		void dvar_write_single_variable(const game::dvar_t* dvar, int* user_data)
		{
			if ((dvar->flags & game::DVAR_FLAG_SAVED) != 0)
			{
				const char* val = game::Dvar_DisplayableLatchedValue(dvar);
				auto h = *user_data;

				std::string dvar_name = dvars::dvar_get_name(dvar);
				if (dvar_name.empty())
				{
					game::FS_Printf(h, "setcl %d \"%s\"\n", dvar->checksum, val);
				}
				else
				{
					dvar_save_variables.push_back(dvar_name);
				}
			}
		}

		void dvar_write_variables_stub(int handle)
		{
			dvar_save_variables.clear();

			int* user_data = &handle;
			game::Dvar_ForEach(dvar_write_single_variable, user_data);

			std::sort(dvar_save_variables.begin(), dvar_save_variables.end()); // alphabetize sort
			for (size_t i = 0; i < dvar_save_variables.size(); i++)
			{
				const auto* dvar_name = dvar_save_variables.at(i).data();
				const auto* dvar = game::Dvar_FindVar(dvar_name);
				const char* val = game::Dvar_DisplayableLatchedValue(dvar);
				game::FS_Printf(handle, "seta %s \"%s\"\n", game::Dvar_DevGetUnobfuscatedName(dvar_name), val);
			}
		}

		void missing_content_error_stub(int, const char*)
		{
			game::Com_Error(game::ERR_DROP, utils::string::va("MISSING FILE\n%s.ff", fastfiles::get_current_fastfile().data()));
		}

		bool com_game_mode_supports_feature_stub(game::Com_GameMode_Feature feature, game::GameModeType mode)
		{
			if (feature == game::FEATURE_GRAVITY)
			{
				return true;
			}
			else if (feature == game::FEATURE_TIMESCALE)
			{
				return true;
			}
			else if (feature == 0x38 || feature == 0x54 || feature == (0x54 | 0x54))
			{
				return true;
			}
			else if (feature == 80)
			{
				return true;
			}

			return com_game_mode_supports_feature_hook.invoke<bool>(feature, mode);
		}

		void just_print_typedef(int a1, const char* txt, ...)
		{
			char buffer[2048]{};
			va_list ap;

			va_start(ap, txt);
			vsnprintf_s(buffer, _TRUNCATE, txt, ap);
			va_end(ap);

			console::error("Com_PrintError: %s\n", buffer);
		}

		void init_network_dvars_stub(game::dvar_t* /*dvar*/)
		{
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			// Change window title
			utils::hook::copy_wstring(0x1425D6188, L"IW8-Mod: " VERSION);
		}

		void post_unpack() override
		{
			// Register custom dvars
			com_register_common_dvars_hook.create(0x1412B0CD0, com_register_common_dvars_stub);

			// Patch some features
			com_game_mode_supports_feature_hook.create(game::Com_GameMode_SupportsFeature, com_game_mode_supports_feature_stub);

			// Patch unavailable map and mode names
			set_unavailable_localize();

			// Reiterate Com_Error to our own
			com_error_hook.create(0x1412AB4A0, com_error_stub);

			db_read_raw_file_hook.create(game::DB_ReadRawFile, db_read_raw_file_stub);

			// Get client name from dvar
			utils::hook::jump(0x1413FD3A0, live_get_local_client_name);

			// Patch game platform
			sv_update_user_info_hook.create(0x14136D0C0, sv_update_user_info_stub);

			// Write better config
			utils::hook::jump(0x1412B7D40, dvar_write_variables_stub);

			// Show missing fastfiles
			utils::hook::call(0x1410B3CCA, missing_content_error_stub);
			utils::hook::call(0x1410B6515, missing_content_error_stub);

			// Patch some [data validation] anti tamper thing that kills performance
			dvars::override::register_int("dvl", 0, 0, 0, game::DVAR_FLAG_READ);
			dvars::override::register_int("data_validation_allow_drop", 0, 0, 0, game::DVAR_FLAG_READ);

			dvars::override::register_bool("xp_dec_dc", false, game::DVAR_FLAG_WRITE);

			// announcer packs
			dvars::override::register_bool("killswitch_announcers", false, game::DVAR_FLAG_READ);
			dvars::override::register_int("igs_announcer", 0x1F, 0, 0x7FFFFFFF, game::DVAR_FLAG_READ); // show all announcer packs

			// Unprotect gamepad-related dvars
			dvars::override::register_float("gpad_button_deadzone", 0.13f, 0, 1, game::DVAR_FLAG_SAVED);
			dvars::override::register_float("gpad_stick_deadzone_min", 0.2f, 0, 1, game::DVAR_FLAG_SAVED);
			dvars::override::register_float("gpad_stick_deadzone_max", 0.01f, 0, 1, game::DVAR_FLAG_SAVED);
			dvars::override::register_float("gpad_stick_pressed", 0.4f, 0, 1, game::DVAR_FLAG_SAVED);
			dvars::override::register_float("gpad_stick_pressed_hysteresis", 0.1f, 0, 1, game::DVAR_FLAG_SAVED);

			// disable host migration: ignore the request instead of ending the match
			utils::hook::set<uint8_t>(0x14137F4C0, 0xC3);

			// precache is always allowed
			utils::hook::set(0x1410F1190, 0xC301B0); // NetConstStrings_IsPrecacheAllowed

			// don't register every replicated dvar as a network dvar
			utils::hook::jump(0x141294E10, init_network_dvars_stub);

			command::add("player_respawn", [](const command::params& params)
			{
				if (params.size() < 3)
				{
					console::info("usage: player_respawn <spectate> <resetStance>\n");
					return;
				}

				utils::hook::invoke<void>(0x14179DF50, 0, params.get(1), params.get(2));
			}, "");
		}
	};
}

REGISTER_COMPONENT(patches::component)
