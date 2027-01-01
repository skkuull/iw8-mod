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
		utils::hook::detour client_command_sp_hook;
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

		void client_command_sp(const int client_num, const char* s)
		{
			game::SV_Cmd_TokenizeString(s);
			params_sv params = {};

			const auto command = utils::string::to_lower(s);
			if (handlers_sv.find(command) != handlers_sv.end())
			{
				handlers_sv[command](client_num, params);
			}
			game::SV_Cmd_EndTokenizedString();

			client_command_sp_hook.invoke<void>(client_num, s);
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

					printf("\"%s\" is: \"%s\" default: \"%s\" checksum: %d type: %i\n",
						dvars::dvar_get_name(dvar).data(), current.data(), reset.data(), dvar->checksum, dvar->type);

					const auto dvar_info = dvars::dvar_get_description(dvar);

					if (!dvar_info.empty())
						printf("%s\n", dvar_info.data());

					printf("   %s\n", dvars::dvar_get_domain(dvar->type, dvar->domain).data());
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
		const auto command = std::string(name); // lowercase conversion if needed

		if (handlers.find(command) == handlers.end()) add_raw(name, main_handler);

		handlers[command] = callback;

		if (description && *description) descriptions[command] = description;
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
		add_raw(name, nullptr);

		const auto command = std::string(name); // lowercase conversion if needed

		if (handlers_sv.find(command) == handlers_sv.end()) handlers_sv[command] = std::move(callback);

		if (description && *description) descriptions[command] = description;
	}

	void add_sv(const char* name, std::function<void(int, const params_sv&)> callback)
	{
		add_sv(name, callback, "");
	}

	void execute(std::string command, const bool sync)
	{
		command += "\n";

		if (sync)
		{
			game::Cmd_ExecuteSingleCommand(0, 0, command.data()); // sub_1410B0010 to rebuild
			// ClientCommand
		}
		else
		{
			game::LUI_ExecuteCmd(command.data());
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			utils::hook::jump(0x1412B6B10, dvar_command_stub, true); // IW8
			client_command_mp_hook.create(0x14120B6A0, &client_command_mp); // IW8
			//client_command_sp_hook.create(0x141827C60, &client_command_sp); // IW8

			parse_commandline_hook.create(0x14131B040, parse_commandline); // IW8 SL_Init

			add_commands();
		}

	private:
		static void add_commands()
		{
			add("quit", []()
			{
				printf("quit\n");
				*game::g_quitRequested = true;
			}, "Quit game");

			add("generateHashValue", [](const params& params)
			{
				if (params.size() < 2)
				{
					printf("generateHashValue <dvarName> : print the obfuscated name of a dvar\n");
					return;
				}

				auto dvar = std::string(params.get(1));
				auto hashed = game::Dvar_DevGetObfuscatedName(dvar.data());

				printf("[generateHashValue]: %s -> %s\n", params.get(1), hashed);
				return;
			});

			command::add("crash", []()
			{
				printf("crash\n");
				*reinterpret_cast<int*>(1) = 0;
			}, "Crash your game for testing purposes");

			command::add("noMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_NONE);
			}, "Select no mode");

			command::add("spMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_SP);
			}, "Select singleplayer");

			command::add("mpMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_MP);
			}, "Select multiplayer");

			command::add("cpMode", []()
			{
				game::Com_GameMode_SetDesiredGameMode(game::GAME_MODE_CP);
			}, "Select zombies mode");

			command::add("dvarDump", [](const params& params)
			{
				console::info("================================ DVAR DUMP ========================================\n");
				std::string filename;
				if (params.size() == 3)
				{
					filename = "iw8-mod/";
					filename.append(params[2]);
					if (!filename.ends_with(".txt"))
					{
						filename.append(".txt");
					}
				}
				bool obfuscate = atoi(params[1]);
				if (params.size() < 2)
				{
					console::info("dvarDump <obfuscate> <filename?>: dump all dvars in the game\n");
					return;
				}

				for (auto i = 0; i < *game::dvarCount; i++)
				{
					const auto dvar = game::dvarPool[i];
					if (dvar)
					{
						if (!filename.empty())
						{
							const auto line = std::format("{} \"{}\"\r\n", obfuscate ? dvar->name : game::Dvar_DevGetUnobfuscatedName(dvar->name), game::Dvar_ValueToString(dvar, dvar->current));
							utils::io::write_file(filename, line, i != 0);
						}
						console::info("%s \"%s\"\n", obfuscate ? dvar->name : game::Dvar_DevGetUnobfuscatedName(dvar->name), game::Dvar_ValueToString(dvar, dvar->current));
					}
				}
				console::info("\n%i dvars\n", *game::dvarCount);
				console::info("================================ END DVAR DUMP ====================================\n");
			}, "0=deobfuscate/1=obfuscate <filename?>");

			command::add("commandDump", [](const params& params)
			{
				console::info("================================ COMMAND DUMP =====================================\n");
				game::cmd_function_s* cmd = *game::cmd_functions;
				std::string filename;
				if (params.size() == 2)
				{
					filename = "iw8-mod/";
					filename.append(params[1]);
					if (!filename.ends_with(".txt"))
					{
						filename.append(".txt");
					}
				}
				int i = 0;
				while (cmd)
				{
					if (cmd->name)
					{
						if (!filename.empty())
						{
							const auto line = std::format("{}\r\n", cmd->name);
							utils::io::write_file(filename, line, i != 0);
						}
						console::info("%s\n", cmd->name);
						i++;
					}
					cmd = cmd->next;
				}
				console::info("\n%i commands\n", i);
				console::info("================================ END COMMAND DUMP =================================\n");
			}, "usage: <filename?>");

			add("set_byte", [](const params& params)
			{
				if (params.size() == 3)
				{
					uintptr_t address = atoll(params.get(1));
					address += 0x140000000;
					utils::hook::set<unsigned char>(address, atoi(params.get(2)));
				}
			});

			add("set_short", [](const params& params)
			{
				if (params.size() == 3)
				{
					uintptr_t address = atoll(params.get(1));
					address += 0x140000000;
					utils::hook::set<unsigned short>(address, atol(params.get(2)));
				}
			});

			add("set_int", [](const params& params)
			{
				if (params.size() == 3)
				{
					uintptr_t address = atoll(params.get(1));
					address += 0x140000000;
					utils::hook::set<unsigned int>(address, _atoi64(params.get(2)));
				}
			});

			add("set_float", [](const params& params)
			{
				if (params.size() == 3)
				{
					uintptr_t address = atoll(params.get(1));
					address += 0x140000000;
					utils::hook::set<float>(address, atof(params.get(2)));
				}
			});

			add("set_pointer", [](const params& params)
			{
				if (params.size() == 3)
				{
					uintptr_t address = atoll(params.get(1));
					address += 0x140000000;
					utils::hook::set<unsigned __int64>(address, _atoi64(params.get(2)));
				}
			});

			command::add("get_clan_tag", []()
			{
				// todo add lui popup
				printf("%s\n", game::CL_PlayerData_GetCustomClanTag(0));
			}, "Get player\'s clantag");

			// working
			command::add("set_clan_tag", [](const command::params& params)
			{
				game::CL_PlayerData_SetCustomClanTag(0, params.get(1));
			}, "Set player\'s clantag");

			command::add("get_cmd_desc", [](const command::params& params)
			{
				console::debug("Cmd: %s | Desc: %s\n", params.get(1), get_description(params.get(1)).data());
			}, "this is a description");
		}
	};
}

REGISTER_COMPONENT(command::component)