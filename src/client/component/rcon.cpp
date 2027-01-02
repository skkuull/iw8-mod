#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include "command.hpp"
#include "console.hpp"
#include "network.hpp"
#include "party.hpp"
#include "rcon.hpp"
#include "scheduler.hpp"

#include <utils/string.hpp>

namespace rcon
{
	namespace
	{
		bool is_redirecting = false;
		game::netadr_t redirect_target{};
		std::string redirect_buffer;
		std::recursive_mutex redirect_lock;

		void send_print(const game::netadr_t& target, std::string_view text)
		{
			const std::size_t max_text_size = 1200;
			static_assert(max_text_size + 10 <= network::max_packet_size);

			do
			{
				auto size = std::min(text.size(), max_text_size);
				if (size < text.size())
				{
					const auto line_end = text.substr(0, size).find_last_of('\n');
					if (line_end != std::string_view::npos)
					{
						size = line_end + 1;
					}
				}

				network::send(target, "print", std::string(text.substr(0, size)), '\n');
				text.remove_prefix(size);
			}
			while (!text.empty());
		}

		void print_server_reply(const game::netadr_t& from, const std::string_view& data)
		{
			const auto* connection = party::get_server_connection_state();
			if (!connection->hostDefined || connection->host != from)
			{
				return;
			}

			const std::string text{ data };
			console::info("%s%s", text.data(), text.ends_with('\n') ? "" : "\n");
		}

		void setup_redirect(const game::netadr_t& target)
		{
			std::lock_guard _(redirect_lock);

			is_redirecting = true;
			redirect_target = target;
			redirect_buffer.clear();
		}

		void clear_redirect()
		{
			std::lock_guard _(redirect_lock);

			send_print(redirect_target, redirect_buffer);

			is_redirecting = false;
			redirect_target = {};
			redirect_buffer.clear();
		}

		void send_rcon_command(const std::string& password, const std::string& data)
		{
			if (party::is_server_running())
			{
				command::execute(data);
				return;
			}

			if (password.empty())
			{
				console::info("You must login first to use RCON\n");
				return;
			}

			const auto* connection = party::get_server_connection_state();
			if (!connection->hostDefined)
			{
				console::warn("You need to be connected to a server!\n");
				return;
			}

			network::send(connection->host, "rcon", password + " " + data);
		}

		std::string get_ping_text(const int client_num, const game::SvClientMP& client)
		{
			if (client.state == game::CS_RECONNECTING)
			{
				return "CNCT";
			}

			if (client.state == game::CS_ZOMBIE)
			{
				return "ZMBI";
			}

			return std::to_string(game::SV_ClientMP_GetClientPing(client_num));
		}

		std::string build_status_buffer()
		{
			const auto max_clients = static_cast<int>(*game::svs_numclients);

			std::string buffer;
			buffer.append(utils::string::va("map: %s\n", game::Dvar_FindVar("mapname")->current.string));
			buffer.append(utils::string::va("gametype: %s\n", game::Dvar_FindVar("g_gametype")->current.string));
			buffer.append(utils::string::va("players: %i/%i\n", party::get_client_count(), max_clients));
			buffer.append("num score bot ping guid                 name             address\n");
			buffer.append("--- ----- --- ---- -------------------- ---------------- ---------------------\n");

			for (auto i = 0; i < max_clients; ++i)
			{
				const auto& client = game::svs_clients[i];
				if (client->state == game::CS_FREE)
				{
					continue;
				}

				const auto is_bot = client->testClient != game::TC_NONE;
				buffer.append(utils::string::va("%3i %5i %3s %4s %20s %16s %s\n",
					i,
					game::G_MainMP_GetClientScore(i),
					is_bot ? "Yes" : "No",
					get_ping_text(i, *client).data(),
					game::SV_GameMP_GetGuid(i),
					party::clean_name(client->name).data(),
					is_bot ? "bot" : game::NetConnection_GetString(&client->clientConnection)));
			}

			return buffer;
		}

		void print_status()
		{
			if (!party::is_server_running())
			{
				console::error("Server is not running\n");
				return;
			}

			console::info("%s", build_status_buffer().data());
		}

		void execute_remote_command(const game::netadr_t& from, const std::string_view& data)
		{
			static const auto* rcon_password = game::Dvar_FindVar("rcon_password");
			if (!rcon_password || !rcon_password->current.string || !*rcon_password->current.string)
			{
				return;
			}

			const std::string message{ data };
			const auto separator = message.find_first_of(' ');
			if (separator == std::string::npos || separator + 1 == message.size())
			{
				network::send(from, "print", "Invalid RCon request", '\n');
				console::info("Invalid RCon request from %s\n", network::net_adr_to_string(from));
				return;
			}

			if (message.substr(0, separator) != rcon_password->current.string)
			{
				network::send(from, "print", "Invalid rcon password", '\n');
				console::error("Invalid rcon password from %s\n", network::net_adr_to_string(from));
				return;
			}

			setup_redirect(from);
			command::execute(message.substr(separator + 1), true);
			clear_redirect();
		}
	}

	bool message_redirect(const std::string& message)
	{
		std::lock_guard _(redirect_lock);

		if (is_redirecting)
		{
			redirect_buffer.append(message);
		}

		return is_redirecting;
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			scheduler::once([]()
			{
				game::Dvar_RegisterString("rcon_password", "", game::DVAR_FLAG_NONE, "The password for remote console");
			}, scheduler::pipeline::main);

			command::add("status", print_status);

			if (game::environment::is_dedi())
			{
				network::on("rcon", execute_remote_command);
				return;
			}

			network::on("print", print_server_reply);

			command::add("rcon", [](const command::params& params)
			{
				static std::string rcon_password;

				if (params.size() < 2)
				{
					return;
				}

				const std::string operation = params.get(1);
				if (operation == "login")
				{
					if (params.size() > 2)
					{
						rcon_password = params.get(2);
					}
				}
				else if (operation == "logout")
				{
					rcon_password.clear();
				}
				else
				{
					send_rcon_command(rcon_password, params.join(1));
				}
			});
		}
	};
}

REGISTER_COMPONENT(rcon::component)
