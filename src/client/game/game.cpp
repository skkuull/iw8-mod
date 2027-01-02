#include <std_include.hpp>

#include "loader/component_loader.hpp"
#include "game.hpp"

#include <utils/flags.hpp>
#include <utils/hook.hpp>
#include <utils/string.hpp>
#include "component/console.hpp"

namespace game
{
	uint64_t base_address = 0x140000000;

    auto* party_systemActive = reinterpret_cast<int32_t*>(0x14C7E23D0);
    bool IsPartySystemActive()
    {
        return *party_systemActive != 0;
    }

	const char* G_GAME_MODE_STRINGS_FORMATTED[] =
	{
		"None",
		"Singleplayer",
		"Multiplayer",
		"Co-Op",
	};

	bool CL_IsGameClientActive(const int localClientNum)
	{
		const auto& client = clientUIActives[localClientNum];
		return !client.frontEndSceneState[0] && client.cgameInitialized;
	}

	BgStatic*& BgStatic_GetActiveStatics()
	{
		auto* const* tls_blocks = reinterpret_cast<GameThreadLocalData**>(__readgsqword(0x58));
		return tls_blocks[*TlsIndex]->activeStatics;
	}

	int R_TextWidth_fake(const char* text, int maxChars, GfxFont* font)
	{
		return static_cast<int>(strlen(text) * 10);
	}

    void client_println(int client_num, const std::string& text)
    {
        SV_Game_SendServerCommand(client_num, game::SV_CMD_RELIABLE, utils::string::va("f \"%s\"", text.data()));
    }

    bool cheats_ok(const int client_num, const bool print)
    {
        if (Com_GameMode_GetActiveGameMode() == GAME_MODE_SP)
        {
            return true;
        }

        static const auto* sv_cheats = Dvar_FindVar("sv_cheats");
        if (!sv_cheats || !sv_cheats->current.enabled)
        {
            if (print && client_num >= 0)
            {
                client_println(client_num, "Cheats are not enabled on this server");
            }

            return false;
        }

        return true;
    }

	namespace environment
	{
		bool is_dedi()
		{
			static const auto dedicated = utils::flags::has_flag("dedicated");
			return dedicated;
		}
	}

	bool is_supported_version()
	{
		const auto value = *reinterpret_cast<DWORD*>(0x140006666);
		return value == 0x68A94424;
	}

	void verify_game_version()
	{
		if (!is_supported_version())
		{
			throw std::runtime_error("Unsupported Call of Duty: Modern Warfare version");
		}
	}
}
