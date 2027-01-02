#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "console.hpp"
#include "dvars.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>

namespace chat
{
	namespace
	{
		constexpr auto default_chat_key = game::K_T;

		int get_bound_key(const game::InputContext context, const game::Bind action)
		{
			for (const auto key : game::cl_keyBindings->m_contextData[context].actionData[action].slotData)
			{
				if (key != game::K_NONE && key < game::K_INHERIT)
				{
					return key;
				}
			}

			return game::K_NONE;
		}

		int get_chat_key(const game::InputContext context)
		{
			const auto key = get_bound_key(context, game::BIND_CHATMODEPUBLIC);
			return key != game::K_NONE ? key : get_bound_key(context, game::BIND_CHATMODELASTUSED);
		}

		void bind_default_chat_key()
		{
			if (get_chat_key(game::INPUT_CONTEXT_GLOBAL) != game::K_NONE)
			{
				return;
			}

			const auto key = get_chat_key(game::INPUT_CONTEXT_ONFOOT);
			game::CL_Keys_BindKey(0, game::INPUT_CONTEXT_GLOBAL, game::BIND_CHATMODEPUBLIC, 0,
				key != game::K_NONE ? key : default_chat_key, nullptr);
		}

		bool update_chat_key()
		{
			bind_default_chat_key();

			if (game::Com_FrontEnd_IsInFrontEnd())
			{
				return scheduler::cond_continue;
			}

			console::info("Chat key: %s\n", game::Key_KeynumToString(get_chat_key(game::INPUT_CONTEXT_GLOBAL)));
			return scheduler::cond_end;
		}

		void block_menu_keys_while_typing()
		{
			utils::hook::set<std::uint8_t>(0x1415BEEC0, game::KEYCATCH_CONSOLE | game::KEYCATCH_MESSAGE);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			dvars::override::register_bool("cl_textChatEnabled", true, game::DVAR_FLAG_SAVED);
			dvars::override::register_int("cg_chatHeight", 5, 0, 8, game::DVAR_FLAG_SAVED);
			dvars::override::register_int("cg_chatTime", 15000, 0, 60000, game::DVAR_FLAG_SAVED);
		}

		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			block_menu_keys_while_typing();
			scheduler::schedule(update_chat_key, scheduler::pipeline::main, 1s);
		}
	};
}

REGISTER_COMPONENT(chat::component)
