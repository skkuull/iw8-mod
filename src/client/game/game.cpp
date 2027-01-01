#include <std_include.hpp>

#include "loader/component_loader.hpp"
#include "game.hpp"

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

	int R_TextWidth_fake(const char* text, int maxChars, GfxFont* font)
	{
		return static_cast<int>(strlen(text) * 10);
	}

    void client_println(int client_num, const std::string& text)
    {
        SV_Game_SendServerCommand(client_num, game::SV_CMD_RELIABLE, utils::string::va("f \"%s\"", text.data()));
    }

	void verify_game_version()
	{
		const auto value = *reinterpret_cast<DWORD*>(0x140006666);
		if (value != 0x68A94424)
		{
			throw std::runtime_error("Unsupported Call of Duty: Modern Warfare version");
		}
	}
}
