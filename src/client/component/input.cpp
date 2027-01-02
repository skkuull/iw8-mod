#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"

#include "game_console.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace input
{
	namespace
	{
		std::vector<std::string> custom_binds = {};

		utils::hook::detour cl_char_event_hook;
		utils::hook::detour cl_key_event_hook;
		utils::hook::detour cl_execute_key_hook;

		void cl_char_event_stub(const int local_client_num, const int key)
		{
			if (!game_console::console_char_event(local_client_num, key))
			{
				return;
			}

			cl_char_event_hook.invoke<void>(local_client_num, key);
		}

		void cl_key_event_stub(int a1, __int64 a2, unsigned __int8 a3, __int64 a4, unsigned int a5, unsigned int a6)
		{
			if (!game_console::console_key_event(a1, a2, a3))
			{
				return;
			}

			cl_key_event_hook.invoke<void>(a1, a2, a3, a4, a5, a6);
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

			cl_char_event_hook.create(0x1415BD370, cl_char_event_stub);
			cl_key_event_hook.create(0x1415BEB80, cl_key_event_stub); // 0x1415BEB80
		}
	};
}

REGISTER_COMPONENT(input::component)