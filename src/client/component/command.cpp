#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "command.hpp"

#include "game/game.hpp"
#include "game/dvars.hpp"

#include "console.hpp"
#include "scheduler.hpp"
#include "dvars.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>
#include <utils/memory.hpp>
#include <utils/io.hpp>

namespace command
{
	namespace
	{
		utils::hook::detour client_command_mp_hook;
		utils::hook::detour parse_commandline_hook;

		std::unordered_map<std::string, std::function<void(params&)>> handlers;
		std::unordered_map<std::string, std::function<void(int, params_sv&)>> handlers_sv;
		std::unordered_map<std::string, std::string> descriptions;

		void main_handler()
		{
			params params = {};

			const auto command = utils::string::to_lower(params[0]);
			if (handlers.find(command) != handlers.end())
			{
				handlers[command](params);
			}
		}

		void client_command_mp(const int client_num)
		{
			params_sv params = {};

			const auto command = utils::string::to_lower(params[0]);
			if (handlers_sv.find(command) != handlers_sv.end())
			{
				handlers_sv[command](client_num, params);
			}

			client_command_mp_hook.invoke<void>(client_num);
		}

		void parse_command_line()
		{
			static auto parsed = false;
			if (parsed)
			{
				return;
			}

			static std::string comand_line_buffer = GetCommandLineA();
			auto* command_line = comand_line_buffer.data();

			auto& com_num_console_lines = *game::com_num_console_lines;
			auto* com_console_lines = game::com_console_lines.get();

			auto inq = false;
			com_console_lines[0] = command_line;
			com_num_console_lines = 0;

			while (*command_line)
			{
				if (*command_line == '"')
				{
					inq = !inq;
				}
				// look for a + separating character
				// if commandLine came from a file, we might have real line seperators
				if ((*command_line == '+' && !inq) || *command_line == '\n' || *command_line == '\r')
				{
					if (com_num_console_lines == 0x20) // MAX_CONSOLE_LINES
					{
						break;
					}
					com_console_lines[com_num_console_lines] = command_line + 1;
					com_num_console_lines++;
					*command_line = '\0';
				}
				command_line++;
			}
			parsed = true;
		}

		void parse_startup_variables()
		{
			auto& com_num_console_lines = *game::com_num_console_lines;
			auto* com_console_lines = game::com_console_lines.get();

			for (int i = 0; i < com_num_console_lines; i++)
			{
				game::Cmd_TokenizeString(com_console_lines[i]);

				// only +set dvar value
				if (game::Cmd_Argc() >= 3 && (game::Cmd_Argv(0) == "set"s || game::Cmd_Argv(0) == "seta"s))
				{
					const std::string& key = game::Cmd_Argv(1);
					const std::string& value = game::Cmd_Argv(2);

					const auto* dvar = game::Dvar_FindVar(key.data());
					if (dvar)
					{
						game::Dvar_SetCommand(key.data(), value.data());
					}
					else
					{
						dvars::callback::on_register(key, [key, value]()
						{
							game::Dvar_SetCommand(key.data(), value.data());
						});
					}
				}

				game::Cmd_EndTokenizedString();
			}
		}

		void parse_commandline()
		{
			parse_command_line();
			parse_startup_variables();

			parse_commandline_hook.invoke<void>();
		}

		game::dvar_t* dvar_command_stub()
		{
			const params args;

			if (args.size() <= 0)
			{
				return 0;
			}

			auto* dvar = game::Dvar_FindVar(args[0]);
			if (dvar == nullptr)
			{
				dvar = game::Dvar_FindMalleableVar(atoi(args[0]));
			}

			if (dvar)
			{
				if (args.size() == 1)
				{
					const std::string current = game::Dvar_ValueToString(dvar, dvar->current);
					const std::string reset = game::Dvar_ValueToString(dvar, dvar->reset);

					console::info("\"%s\" is: \"%s\" default: \"%s\" checksum: %d type: %i\n",
						dvars::dvar_get_name(dvar).data(), current.data(), reset.data(), dvar->checksum, dvar->type);

					const auto dvar_info = dvars::dvar_get_description(dvar);

					if (!dvar_info.empty())
						console::info("%s\n", dvar_info.data());

					console::info("   %s\n", dvars::dvar_get_domain(dvar->type, dvar->domain).data());
				}
				else
				{
					char command[0x1000]{};
					game::Dvar_GetCombinedString(command, 1);
					game::Dvar_SetCommand(args[0], command);
				}

				return dvar;
			}

			return 0;
		}

		std::string get_dump_path(std::string filename)
		{
			if (!filename.ends_with(".txt"))
			{
				filename.append(".txt");
			}

			return "iw8-mod/" + filename;
		}
	}

	params::params()
		: nesting_(game::cmd_args->nesting)
	{
	}

	int params::size() const
	{
		return game::cmd_args->argc[this->nesting_];
	}

	const char* params::get(const int index) const
	{
		if (index >= this->size())
		{
			return "";
		}

		return game::cmd_args->argv[this->nesting_][index];
	}

	std::string params::join(const int index) const
	{
		std::string result = {};

		for (auto i = index; i < this->size(); i++)
		{
			if (i > index) result.append(" ");
			result.append(this->get(i));
		}
		return result;
	}

	std::vector<std::string> params::get_all() const
	{
		std::vector<std::string> params_;
		for (auto i = 0; i < this->size(); i++)
		{
			params_.push_back(this->get(i));
		}
		return params_;
	}

	params_sv::params_sv()
		: nesting_(game::sv_cmd_args->nesting)
	{
	}

	int params_sv::size() const
	{
		return game::sv_cmd_args->argc[this->nesting_];
	}

	const char* params_sv::get(const int index) const
	{
		if (index >= this->size())
		{
			return "";
		}

		return game::sv_cmd_args->argv[this->nesting_][index];
	}

	std::string params_sv::join(const int index) const
	{
		std::string result = {};

		for (auto i = index; i < this->size(); i++)
		{
			if (i > index) result.append(" ");
			result.append(this->get(i));
		}
		return result;
	}

	std::vector<std::string> params_sv::get_all() const
	{
		std::vector<std::string> params_;
		for (auto i = 0; i < this->size(); i++)
		{
			params_.push_back(this->get(i));
		}
		return params_;
	}

	std::string get_description(const std::string& name)
	{
		const auto command = utils::string::to_lower(name);
		auto offset = descriptions.find(command);

		if (offset != descriptions.end())
		{
			return descriptions[command];
		}

		return "";
	}

	void add_raw(const char* name, void (*callback)())
	{
		game::Cmd_AddCommandInternal(name, callback, utils::memory::get_allocator()->allocate<game::cmd_function_s>());
	}

	// Client commands
	void add(const char* name, const std::function<void(const params&)>& callback, const char* description)
	{
		const auto command = utils::string::to_lower(name);

		if (handlers.find(command) == handlers.end())
		{
			add_raw(name, main_handler);
		}

		handlers[command] = callback;

		if (description && *description)
		{
			descriptions[command] = description;
		}
	}

	void add(const char* name, const std::function<void(const params&)>& callback)
	{
		add(name, callback, "");
	}

	void add(const char* name, const std::function<void()>& callback, const char* description)
	{
		add(name, [callback](const params&)
		{
			callback();
		}, description);
	}

	void add(const char* name, const std::function<void()>& callback)
	{
		add(name, callback, "");
	}

	// Server commands
	void add_sv(const char* name, std::function<void(int, const params_sv&)> callback, const char* description)
	{
		// doing this so the sv command would show up in the console
		add_raw(name, nullptr);

		const auto command = utils::string::to_lower(name);

		if (handlers_sv.find(command) == handlers_sv.end())
		{
			handlers_sv[command] = std::move(callback);
		}

		if (description && *description)
		{
			descriptions[command] = description;
		}
	}

	void add_sv(const char* name, std::function<void(int, const params_sv&)> callback)
	{
		add_sv(name, callback, "");
	}

	void set_startup_variable(const std::string& name)
	{
		parse_command_line();

		for (auto i = 0; i < *game::com_num_console_lines; ++i)
		{
			game::Cmd_TokenizeString(game::com_console_lines.get()[i]);

			if (game::Cmd_Argc() >= 3 && game::Cmd_Argv(0) == "set"s && game::Cmd_Argv(1) == name)
			{
				game::Dvar_SetCommand(game::Cmd_Argv(1), game::Cmd_Argv(2));
			}

			game::Cmd_EndTokenizedString();
		}
	}

	void execute(std::string command, const bool sync)
	{
		command += "\n";

		if (sync)
		{
			game::Cmd_ExecuteSingleCommand(0, 0, command.data());
		}
		else
		{
			game::Cbuf_AddText(0, command.data());
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			utils::hook::jump(0x1412B6B10, dvar_command_stub, true);
			client_command_mp_hook.create(0x14120B6A0, &client_command_mp);

			parse_commandline_hook.create(0x14131B040, parse_commandline); // SL_Init

			add_commands();
		}

	private:
		static void add_commands()
		{
			add("quit", []()
			{
				*game::g_quitRequested = true;
			}, "Quit the game");

			add("crash", []()
			{
				*reinterpret_cast<int*>(1) = 0;
			}, "Crash the game for testing");

			add("noMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_NONE);
			}, "Select no mode");

			add("spMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_SP);
			}, "Select singleplayer");

			add("mpMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_MP);
			}, "Select multiplayer");

			add("cpMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_CP);
			}, "Select co-op");

			add("generateHashValue", [](const params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: generateHashValue <dvarName>\n");
					return;
				}

				console::info("%s -> %s\n", params.get(1), game::Dvar_DevGetObfuscatedName(params.get(1)));
			}, "Print the obfuscated name of a dvar");

			add("dvarDump", [](const params& params)
			{
				if (params.size() < 2)
				{
					console::info("usage: dvarDump <0 = real names, 1 = obfuscated names> [filename]\n");
					return;
				}

				const auto obfuscated = atoi(params.get(1)) != 0;
				const auto filename = params.size() > 2 ? get_dump_path(params.get(2)) : std::string{};

				console::info("================================ DVAR DUMP ========================================\n");
				for (auto i = 0; i < *game::dvarCount; ++i)
				{
					auto* dvar = game::dvarPool[i];
					if (!dvar)
					{
						continue;
					}

					const auto* name = obfuscated ? dvar->name : game::Dvar_DevGetUnobfuscatedName(dvar->name);
					const auto* value = game::Dvar_ValueToString(dvar, dvar->current);

					if (!filename.empty())
					{
						utils::io::write_file(filename, std::format("{} \"{}\"\r\n", name, value), i != 0);
					}

					console::info("%s \"%s\"\n", name, value);
				}
				console::info("\n%i dvars\n", *game::dvarCount);
				console::info("================================ END DVAR DUMP ====================================\n");
			}, "Dump all dvars, optionally to iw8-mod/<filename>.txt");

			add("commandDump", [](const params& params)
			{
				const auto filename = params.size() > 1 ? get_dump_path(params.get(1)) : std::string{};

				console::info("================================ COMMAND DUMP =====================================\n");
				auto count = 0;
				for (auto* cmd = *game::cmd_functions; cmd; cmd = cmd->next)
				{
					if (!cmd->name)
					{
						continue;
					}

					if (!filename.empty())
					{
						utils::io::write_file(filename, std::format("{}\r\n", cmd->name), count != 0);
					}

					console::info("%s\n", cmd->name);
					++count;
				}
				console::info("\n%i commands\n", count);
				console::info("================================ END COMMAND DUMP =================================\n");
			}, "Dump all commands, optionally to iw8-mod/<filename>.txt");
			add("set_clan_tag", [](const params& params)
			{
				game::CL_PlayerData_SetCustomClanTag(0, params.get(1));
			}, "Set your clan tag");
		}
	};
}

REGISTER_COMPONENT(command::component)