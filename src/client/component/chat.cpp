#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "dvars.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

namespace chat
{
	namespace
	{
		constexpr auto default_chat_key = game::K_T;

		const game::CL_KeyBindings::ContextData& get_key_bindings()
		{
			return game::cl_keyBindings->m_contextData[game::INPUT_CONTEXT_BIND_COMMAND];
		}

		int get_bound_key(const game::Bind action)
		{
			for (const auto key : get_key_bindings().actionData[action].slotData)
			{
				if (key != game::K_NONE && key < game::K_INHERIT)
				{
					return key;
				}
			}

			return game::K_NONE;
		}

		int get_chat_key()
		{
			const auto key = get_bound_key(game::BIND_CHATMODEPUBLIC);
			return key != game::K_NONE ? key : get_bound_key(game::BIND_CHATMODELASTUSED);
		}

		bool bind_default_chat_key()
		{
			if (game::Com_FrontEnd_IsInFrontEnd())
			{
				return scheduler::cond_continue;
			}

			const auto key = get_chat_key();
			if (key != game::K_NONE)
			{
				console::info("Chat key: %s\n", game::Key_KeynumToString(key));
				return scheduler::cond_end;
			}

			if (get_key_bindings().keyBinds[default_chat_key].action != game::BIND_VOID)
			{
				console::info("No chat key. Use: bind <key> chatmodepublic\n");
				return scheduler::cond_end;
			}

			command::execute("bind t chatmodepublic");
			console::info("Chat key: T\n");
			return scheduler::cond_end;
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
			if (!game::environment::is_dedi())
			{
				scheduler::schedule(bind_default_chat_key, scheduler::pipeline::main, 1s);
			}
		}
	};
}

REGISTER_COMPONENT(chat::component)
