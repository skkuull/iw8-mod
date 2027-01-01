#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"

#include "game/game.hpp"

namespace client_command
{
	namespace
	{
		game::gentity_s& get_entity(const int client_num)
		{
			return (*game::g_entities)[client_num];
		}

		void toggle_entity_flag(const int client_num, const unsigned int flag, const char* on, const char* off)
		{
			auto& ent = get_entity(client_num);
			ent.m_flags ^= flag;
			game::client_println(client_num, ent.m_flags & flag ? on : off);
		}

		void toggle_client_flag(const int client_num, const int flag, const char* on, const char* off)
		{
			auto* client = get_entity(client_num).client;
			if (!client)
			{
				return;
			}

			client->flags ^= flag;
			game::client_println(client_num, client->flags & flag ? on : off);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			command::add_sv("god", [](const int client_num, const command::params_sv&)
			{
				toggle_entity_flag(client_num, 1, "GOD ON", "GOD OFF");
			}, "Makes player invincible to all damage sources");

			command::add_sv("demigod", [](const int client_num, const command::params_sv&)
			{
				toggle_entity_flag(client_num, 2, "DEMIGOD ON", "DEMIGOD OFF");
			}, "Semi-invincible mode where the player can take damage but cannot die");

			command::add_sv("noclip", [](const int client_num, const command::params_sv&)
			{
				toggle_client_flag(client_num, 1, "NOCLIP ON", "NOCLIP OFF");
			}, "Lets the player freely fly through the map and pass through walls, floors, and other solid objects");

			command::add_sv("ufo", [](const int client_num, const command::params_sv&)
			{
				toggle_client_flag(client_num, 2, "UFO ON", "UFO OFF");
			}, "Similar to noclip, but player still respects gravity and can land on surfaces");
		}
	};
}

REGISTER_COMPONENT(client_command::component)
