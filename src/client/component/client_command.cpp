#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"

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
				if (game::cheats_ok(client_num, true))
				{
					toggle_entity_flag(client_num, 1, "GOD ON", "GOD OFF");
				}
			}, "Makes player invincible to all damage sources");

			command::add_sv("demigod", [](const int client_num, const command::params_sv&)
			{
				if (game::cheats_ok(client_num, true))
				{
					toggle_entity_flag(client_num, 2, "DEMIGOD ON", "DEMIGOD OFF");
				}
			}, "Player takes damage but cannot die");

			command::add_sv("noclip", [](const int client_num, const command::params_sv&)
			{
				if (game::cheats_ok(client_num, true))
				{
					toggle_client_flag(client_num, 1, "NOCLIP ON", "NOCLIP OFF");
				}
			}, "Fly freely through the map and solid objects");

			command::add_sv("ufo", [](const int client_num, const command::params_sv&)
			{
				if (game::cheats_ok(client_num, true))
				{
					toggle_client_flag(client_num, 2, "UFO ON", "UFO OFF");
				}
			}, "Like noclip, but the player still respects gravity");

			command::add_sv("getviewpos", [](const int client_num, const command::params_sv&)
			{
				const auto* client = get_entity(client_num).client;
				if (client)
				{
					console::info("%f, %f, %f\n", client->ps.origin[0], client->ps.origin[1], client->ps.origin[2]);
				}
			}, "Print your position");

			command::add_sv("setviewpos", [](const int client_num, const command::params_sv& params)
			{
				auto* client = get_entity(client_num).client;
				if (!client || !game::cheats_ok(client_num, true))
				{
					return;
				}

				if (params.size() < 4)
				{
					game::client_println(client_num, "You did not specify the correct number of coordinates");
					return;
				}

				for (auto i = 0; i < 3; ++i)
				{
					client->ps.origin[i] = std::strtof(params.get(i + 1), nullptr);
				}
			}, "Move to a position: setviewpos <x> <y> <z>");

			command::add_sv("getviewang", [](const int client_num, const command::params_sv&)
			{
				const auto* client = get_entity(client_num).client;
				if (client)
				{
					console::info("%f, %f, %f\n", client->ps.delta_angles[0], client->ps.delta_angles[1], client->ps.delta_angles[2]);
				}
			}, "Print your view angles");

			command::add_sv("setviewang", [](const int client_num, const command::params_sv& params)
			{
				auto* client = get_entity(client_num).client;
				if (!client || !game::cheats_ok(client_num, true))
				{
					return;
				}

				if (params.size() < 4)
				{
					game::client_println(client_num, "You did not specify the correct number of angles");
					return;
				}

				for (auto i = 0; i < 3; ++i)
				{
					client->ps.delta_angles[i] = std::strtof(params.get(i + 1), nullptr);
				}
			}, "Set your view angles: setviewang <pitch> <yaw> <roll>");
		}
	};
}

REGISTER_COMPONENT(client_command::component)
