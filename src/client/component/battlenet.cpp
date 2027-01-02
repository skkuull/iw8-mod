#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "battlenet.hpp"
#include "console.hpp"

#include "game/game.hpp"
#include "game/demonware/account.hpp"

#include <utils/hook.hpp>
#include <utils/cryptography.hpp>
#include <utils/string.hpp>

namespace battlenet
{
	struct auth3_token_header
	{
		int32_t magic = 0x444C4853;
		int32_t protocol = 1;
	};

	struct auth3_account_token : auth3_token_header
	{
		uint64_t userID;
		char userName[32];
		char additionalData[128];
	};

	namespace
	{
		const game::dvar_t* name_dvar = nullptr;

		void com_register_common_dvars_stub()
		{
			// registered here so the saved name is read from the config
			name_dvar = game::Dvar_RegisterString("name", get_windows_username().data(), game::DVAR_FLAG_SAVED, "Player name.");
			utils::hook::invoke<void>(0x1412B0CD0); // Com_RegisterCommonDvars
		}

		const char* bnet_get_username()
		{
			static thread_local std::string username;
			username = get_username();
			return username.data();
		}

		uint64_t bnet_get_userid()
		{
			return demonware::get_user_id();
		}

		// bdLoginResult::getUsername / getFirstPartyUsername
		const char* Live_GetLocalClientName()
		{
			const char* username = bnet_get_username();

			memcpy(reinterpret_cast<char*>(0x14E5C0734), username, strlen(username) + 1);
			memcpy(reinterpret_cast<char*>(0x14E5C079C), username, strlen(username) + 1);
			memcpy(reinterpret_cast<char*>(0x14F05AD00), username, strlen(username) + 1);

			return username;
		}

		uint64_t getFirstPartyUserID(uintptr_t bdLoginResult)
		{
			auto* userID = reinterpret_cast<uint64_t*>(bdLoginResult + 0x110);
			*userID = bnet_get_userid();
			return *userID;
		}

		char* getPlatformSessionToken(uintptr_t bdLoginResult) // Battle.net session token
		{
			const char* sessionToken = "13846361144650579";

			char* m_platformSessionToken = reinterpret_cast<char*>(bdLoginResult + 0x908D);
			memmove(m_platformSessionToken, sessionToken, strlen(sessionToken) + 1);

			return m_platformSessionToken;
		}

		char* getPlatformAccountToken(uintptr_t bdLoginResult) // Battle.net account token
		{
			const char* username = bnet_get_username();
			const uint64_t userid = bnet_get_userid();

			auth3_account_token token{};
			strncpy_s(token.userName, sizeof(token.userName), username, strlen(username));
			token.userID = userid;

			const auto accountTokenBase64 = utils::cryptography::base64::encode(
				reinterpret_cast<uint8_t*>(&token), sizeof(auth3_account_token));

			char* m_platformAccountToken = reinterpret_cast<char*>(bdLoginResult + 0xB08D);
			memcpy_s(m_platformAccountToken, 0x1000, accountTokenBase64.data(), accountTokenBase64.size() + 1);

			return m_platformAccountToken;
		}

		void set_soString(uintptr_t address, const char* newString)
		{
			static auto setstring = reinterpret_cast<uintptr_t(*)(uintptr_t str, const char* src, size_t len)>(0x14038BAD0);
			setstring(address, newString, strlen(newString));
		}

		bool BattleNet_FindConnectionServer(uintptr_t var) // var = bgs_class + 0x80
		{
			char* dest = *reinterpret_cast<char**>(var);
			size_t* len = reinterpret_cast<size_t*>(var + 0x8);

			const char* fakeDomain = "fukubnet.com";
			*len = strlen(fakeDomain) + 1;
			memmove(dest, fakeDomain, *len);

			return true;
		}

		// Replaces ConnectToBGS_Server_Internal: never dials BGS, writes a signed-in online state.
		void BattleNet_FakeLogIn()
		{
			const uintptr_t bnet_class = 0x144622910; // BattleNetAuth::

			*reinterpret_cast<DWORD*>(bnet_class + 0x0) = 2;
			*reinterpret_cast<DWORD*>(bnet_class + 0x2F4) = 0x795230F0;
			*reinterpret_cast<DWORD*>(bnet_class + 0x2FC) = 0;
			*reinterpret_cast<BYTE*>(bnet_class + 0x2F8) = 31;
			*reinterpret_cast<BYTE*>(bnet_class + 0x2D0) = 1;

			*reinterpret_cast<int*>(0x14E5C0730) = 2;   // pcUserData.m_guardedUserData[0].signinState
			*reinterpret_cast<int*>(0x14F05AC10) = 2;   // bnet connection state

			set_soString(0x144622A00, "1337");          // BattleNet::platformGamertag
			*reinterpret_cast<uint64_t*>(0x1446229D0) = bnet_get_userid(); // BattleNetUser.platformId
			*reinterpret_cast<bool*>(0x14F05ABFB) = true; // BattleNet::accountLoggedIn

			reinterpret_cast<void(*)(int)>(0x1415D7BB0)(0); // GamerProfile_LogIn

			console::debug("[bnet] fake online login complete (user %llu)\n", bnet_get_userid());
		}

		int bnet_fence_state_patch(uintptr_t /*inst*/, int /*num*/)
		{
			return 1;
		}

		bool BattleNetAccount_IsMpNotAllowed(uintptr_t /*inst*/)
		{
			return false;
		}

		// Replaces BattleNetAuth::ProcessLoginToken: processes the (fake) tokens locally.
		void BattleNet_ProcessAuthToken(const char* accountToken, const char* sessionToken)
		{
			auto* OwnsBaseGameLicense = reinterpret_cast<bool*>(0x144622BE0);
			auto* s_isContentEnumerationFinished = reinterpret_cast<bool*>(0x14E371231);

			auto Content_EnumerateBNet = reinterpret_cast<void(*)(uintptr_t unk1, int licenses)>(0x1413E44F0);
			auto UnlockPacksByLicenses = reinterpret_cast<void(*)(unsigned int license)>(0x1413E4440);
			auto Dvar_SetBool_Internal = reinterpret_cast<void(*)(uintptr_t dvar, bool value)>(0x1413E8B50);

			auto* DVARBOOL_online_reconcile_killswitch = reinterpret_cast<uintptr_t*>(0x14EE56228);
			auto* DVARBOOL_lui_showDebugLayer = reinterpret_cast<uintptr_t*>(0x151895DD0);
			auto* DVARBOOL_online_challenge_fence_enabled = reinterpret_cast<uintptr_t*>(0x14EE56C10);

			set_soString(0x144622968, sessionToken);
			set_soString(0x144622990, accountToken);
			*OwnsBaseGameLicense = true;
			*s_isContentEnumerationFinished = true;

			// enumerate licenses to unlock contentpacks (see loot/dlc_ids.csv)
			Content_EnumerateBNet(0x144622ADC, 0);
			UnlockPacksByLicenses(43336); // bnet_gamemode_1
			UnlockPacksByLicenses(43356); // bnet_gamemode_2
			UnlockPacksByLicenses(43337); // bnet_gamemode_3

			if (*DVARBOOL_online_reconcile_killswitch)      Dvar_SetBool_Internal(*DVARBOOL_online_reconcile_killswitch, true);
			if (*DVARBOOL_lui_showDebugLayer && console::demonware_debug()) Dvar_SetBool_Internal(*DVARBOOL_lui_showDebugLayer, true);
			if (*DVARBOOL_online_challenge_fence_enabled)   Dvar_SetBool_Internal(*DVARBOOL_online_challenge_fence_enabled, false);

			console::debug("[bnet] processed auth token\n");
		}

		bool ProfanityFilter_IsBadWord(int /*controllerIndex*/, const char* /*testString*/) { return false; }
		bool BG_MatchRulesHistory_IsPreloaded(int /*controllerIndex*/) { return true; }
		bool OnlineLoot_HasInventory(void* /*OnlineLoot*/, int /*controllerIndex*/) { return true; }
	}

	std::string get_windows_username()
	{
		char name[64]{};
		auto length = static_cast<DWORD>(sizeof(name));
		std::string result = GetUserNameA(name, &length) ? name : "";
		if (result.empty())
		{
			result = "Player";
		}

		result.resize(std::min<size_t>(result.size(), 31));
		return result;
	}

	std::string get_username()
	{
		if (!name_dvar || !name_dvar->current.string || !*name_dvar->current.string)
		{
			return get_windows_username();
		}

		std::string result = name_dvar->current.string;
		result.resize(std::min<size_t>(result.size(), 31));
		return result;
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// player name
			utils::hook::call(0x1412AF9FA, com_register_common_dvars_stub);
			utils::hook::call(0x1412AFDC0, com_register_common_dvars_stub);

			// identity / tokens
			utils::hook::jump(0x1413FD3A0, Live_GetLocalClientName);
			utils::hook::jump(0x1420F8BE0, bnet_get_username);   // bdLoginResult::getFirstPartyUsername
			utils::hook::jump(0x1420F9040, bnet_get_username);   // bdLoginResult::getUsername
			utils::hook::jump(0x1420F8FA0, bnet_get_userid);     // bdLoginResult::getUserID
			utils::hook::jump(0x1420F8BD0, getFirstPartyUserID); // bdLoginResult::getFirstPartyUserID
			utils::hook::jump(0x1420F8B00, getPlatformSessionToken);
			utils::hook::jump(0x1420F8AF0, getPlatformAccountToken);

			// bgs: fake the online login instead of connecting; feed a fake connection server
			utils::hook::call(0x141662D71, BattleNet_FindConnectionServer);
			utils::hook::jump(0x1403E2C20, BattleNet_FakeLogIn);      // ConnectToBGS_Server_Internal
			utils::hook::jump(0x141661430, BattleNet_ProcessAuthToken); // BattleNetAuth::ProcessLoginToken

			// don't run the real Battle.net auth
			utils::hook::set<uint32_t>(0x14165FFA0, 0xC3u); // BattleNetAuth::BeginAuth -> ret

			// skip fetching bnet tokens
			{
				const uint8_t bytes[] = { 0x90, 0x41, 0xB8, 0x02, 0x00, 0x00, 0x00 };
				utils::hook::copy(0x1421616BD, bytes, sizeof(bytes));
				utils::hook::nop(0x1421616C8, 4);
			}

			// login status (27) BNET task
			utils::hook::set<uint8_t>(0x142162640, 0xEB);
			utils::hook::set<uint8_t>(0x142162685, 0xEB);

			// online gates / fences
			utils::hook::jump(0x141670370, bnet_fence_state_patch);
			utils::hook::jump(0x14165DE40, BattleNetAccount_IsMpNotAllowed);
			utils::hook::nop(0x1413FD921, 11);                        // Bnet-related check for Live
			utils::hook::set<uint16_t>(0x140F19DAD, 0x10EB);          // ReconciliationFence::UpdateIsPassingInternal
			utils::hook::set<uint32_t>(0x1416659B0, 0x90C301B0);      // Live_CanUserPlayOnline -> mov al,1; ret
			utils::hook::set<uint32_t>(0x140F19CC0, 0x90C301B0);      // AchievementEngineFence
			utils::hook::set<uint32_t>(0x141B322BF, 2);               // BattleNet commerce
			{
				const uint8_t bytes[] = { 0xE9, 0x86, 0x00, 0x00, 0x00 }; // InGameStore_CoPlatformFetchProducts
				utils::hook::copy(0x1421AB73D, bytes, sizeof(bytes));
			}
			utils::hook::jump(0x140CC95A0, BG_MatchRulesHistory_IsPreloaded);
			utils::hook::jump(0x141B3C350, OnlineLoot_HasInventory);

			// stub the BGS/DW token signature checks (no signing backend needed)
			utils::hook::set<uint32_t>(0x1420F1AD0, 0xC301B0u);          // bdRSAKey::importKey -> mov al,1; ret
			utils::hook::set<uint64_t>(0x1420F1CB0, 0xC300000001B8ULL);  // bdRSAKey::verifySignatureSHA256 -> mov eax,1; ret
			// note: bdAuthPC::processPlatformData (0x14216CB90) is already neutered in demonware.cpp

			// http header check (belongs emu-side; cheap client patch for now)
			{
				const uint8_t bytes[] = { 0x40, 0xB0, 0x01 };
				utils::hook::copy(0x14216C55C, bytes, sizeof(bytes));
			}
			utils::hook::set<uint8_t>(0x14216C636, 0xEB);

			// ignore umbrella login + ReportExtendedAuthInfo DW tasks (handled by fake tokens, not our
			// umbrella/anticheat servers). TODO: drop these to exercise umbrella_server/bdAnticheat.
			utils::hook::nop(0x142162204, 2);
			utils::hook::set<uint8_t>(0x142162209, 0xEB);
			utils::hook::set<uint8_t>(0x140F74A40, 0xC3);  // DWStandaloneUmbrella::pump -> ret
			utils::hook::set<uint8_t>(0x142162318, 0xEB);  // ignore ReportExtendedAuthInfo task

			// clan + profanity
			utils::hook::set<uint8_t>(0x140F470D0, 0xC3);
			utils::hook::jump(0x1416094C0, ProfanityFilter_IsBadWord);
		}
	};
}

REGISTER_COMPONENT(battlenet::component)
