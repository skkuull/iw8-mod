#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>

namespace logprint
{
	namespace
	{
		utils::hook::detour g_cmds_mp_say_hook;

		void g_cmds_mp_say_stub(game::gentity_s* ent, const game::SayModes mode, const int arg0)
		{
			const std::string message = game::ConcatArgs(1);
			if (ent->client && !message.empty())
			{
				game::Com_Printf(0, "%s%s: %s\n", mode == game::SAY_TEAM ? "(team) " : "", ent->client->sess.name, message.data());
			}

			g_cmds_mp_say_hook.invoke<void>(ent, mode, arg0);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			g_cmds_mp_say_hook.create(game::G_CmdsMP_Say, g_cmds_mp_say_stub);
		}
	};
}

REGISTER_COMPONENT(logprint::component)
