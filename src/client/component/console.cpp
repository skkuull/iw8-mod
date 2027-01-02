#include <std_include.hpp>

#include "console.hpp"
#include "command.hpp"
#include "rcon.hpp"
#include "resource.hpp"
#include "game/game.hpp"
#include "loader/component_loader.hpp"

#include <version.hpp>
#include <utils/hook.hpp>
#include <utils/flags.hpp>
#include <utils/thread.hpp>
#include <utils/concurrency.hpp>

#define OUTPUT_HANDLE get_stream_handle(stdout)

namespace game_console
{
	void print(int type, const std::string& data);
}

namespace console
{
	namespace
	{
		utils::hook::detour printf_hook;

		std::recursive_mutex print_mutex;

		HANDLE get_stream_handle(FILE* stream)
		{
			return reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stream)));
		}

		void share_duplicated_handle(const DWORD standard_handle, FILE* stream)
		{
			const auto process = GetCurrentProcess();
			HANDLE duplicate{};
			if (DuplicateHandle(process, get_stream_handle(stream), process, &duplicate, 0, TRUE, DUPLICATE_SAME_ACCESS))
			{
				SetStdHandle(standard_handle, duplicate);
			}
		}

		void protect_streams_from_other_modules()
		{
			share_duplicated_handle(STD_OUTPUT_HANDLE, stdout);
			share_duplicated_handle(STD_ERROR_HANDLE, stderr);
		}

		bool is_online_service_chatter(const std::string& line)
		{
			static const std::array chatter
			{
				"[BNET]", "OnlineStorage:", "CreateTask", "ResolveTask", "Store download", "FenceManager_Frame",
				"FavoriteFriends_", "friends list", "XPak_AddPackFile", "xpak is missing", ".xpak) does not exist",
				"SpawnString", "Script Callstack:", "DW memory:", "LiveStorage_", "Tracker", "stats upload", "OnStatsWriteComplete",
			};

			return std::ranges::any_of(chatter, [&line](const char* text)
			{
				return line.find(text) != std::string::npos;
			});
		}

		template <typename... Args>
		int invoke_printf(const char* fmt, Args&&... args)
		{
			return printf_hook.invoke<int>(fmt, std::forward<Args>(args)...);
		}

		std::string format(va_list* ap, const char* message)
		{
			static thread_local char buffer[0x1000];

			const auto count = vsnprintf_s(buffer, _TRUNCATE, message, *ap);
			if (count < 0)
			{
				return {};
			}

			return { buffer, static_cast<size_t>(count) };
		}

		uint8_t get_attribute(const int type)
		{
			switch (type)
			{
			case con_type_info:
				return 7; // white
			case con_type_warning:
				return 6; // yellow
			case con_type_error:
				return 4; // red
			case con_type_debug:
				return 3; // cyan
			}

			return 7;
		}

		static bool exit = false;
		void commands()
		{
			while (!exit)
			{
				std::string cmd_input;

			cmd:
				printf("IW8-Mod: %s > ", VERSION);
				std::getline(std::cin, cmd_input);
				printf("\n");

				if (cmd_input == "cls" || cmd_input == "clear")
				{
					system("cls");
					goto cmd;
				}
				else if (cmd_input == "calc")
				{
					std::string calc;

					printf("Enter value: > ");
					std::getline(std::cin, calc);
					printf("\n");

					printf("[INT]: %lld\n", reinterpret_cast<int64_t>(reinterpret_cast<int**>(0x14C6E2020) + atoi(calc.data())));
					printf("[DVA]: %lld\n", reinterpret_cast<int64_t>(reinterpret_cast<game::dvar_t**>(0x14C6E2020) + atoi(calc.data())));
					goto cmd;
				}
				else
				{
					// this runs on the console's input thread: queue it for the game thread
					command::execute(cmd_input);
					goto cmd;
				}
			}
		}

		int dispatch_message(const int type, const std::string& message)
		{
			if (rcon::message_redirect(message))
			{
				return 0;
			}

			std::lock_guard _0(print_mutex);

			SetConsoleTextAttribute(OUTPUT_HANDLE, get_attribute(type));
			const auto res = invoke_printf("%s", message.data());
			SetConsoleTextAttribute(OUTPUT_HANDLE, get_attribute(con_type_info));

			game_console::print(type, message);

			if (message.size() <= 0 || message[message.size() - 1] != '\n')
			{
				invoke_printf("\n");
			}

			return res;
		}

		int __cdecl printf_stub(const char* fmt, ...)
		{
			va_list ap;
			va_start(ap, fmt);
			const auto result = format(&ap, fmt);
			va_end(ap);

			return dispatch_message(con_type_info, result);
		}
	}

	void print(const int type, const char* fmt, ...)
	{
		va_list ap;
		va_start(ap, fmt);
		const auto result = format(&ap, fmt);
		va_end(ap);

		dispatch_message(type, result);
	}

	void print_engine_output(const std::string& text)
	{
		std::lock_guard _0(print_mutex);

		auto current_type = con_type_info;
		std::string section;

		const auto flush_section = [&]()
		{
			if (!section.empty())
			{
				SetConsoleTextAttribute(OUTPUT_HANDLE, get_attribute(current_type));
				invoke_printf("%s", utils::string::strip(section).data());
				section.clear();
			}
		};

		for (const auto& line : utils::string::split(text, '\n'))
		{
			if (game::environment::is_dedi() && is_online_service_chatter(line))
			{
				continue;
			}

			const auto type = line.starts_with("^1") ? con_type_error : line.starts_with("^3") ? con_type_warning : con_type_info;
			if (type != current_type)
			{
				flush_section();
				current_type = type;
			}

			section.append(line).push_back('\n');
		}

		if (!text.ends_with('\n') && !section.empty())
		{
			section.pop_back();
		}

		flush_section();
		SetConsoleTextAttribute(OUTPUT_HANDLE, get_attribute(con_type_info));
	}

	void set_title(const std::string& title)
	{
		SetConsoleTitleA(title.data());
	}

	DWORD WINAPI Sys_CreateConsole(LPVOID)
	{
		commands();
		return 0;
	}

	bool demonware_debug()
	{
#ifdef DW_DEBUG
		return true;
#else
		static const auto enabled = utils::flags::has_flag("demonware");
		return enabled;
#endif
	}

	void init()
	{
		AllocConsole();
		AttachConsole(GetCurrentProcessId());

		SetConsoleTitleA("IW8-Mod: " VERSION);

		FILE* file;
		freopen_s(&file, "CONIN$", "r+", stdin);
		freopen_s(&file, "CONOUT$", "w", stdout);
		freopen_s(&file, "CONOUT$", "w", stderr);

		// Selecting text in the console window (quick edit) pauses every write to it,
		// which froze the game on its next print
		const auto input = get_stream_handle(stdin);
		DWORD mode{};
		if (GetConsoleMode(input, &mode))
		{
			SetConsoleMode(input, (mode | ENABLE_EXTENDED_FLAGS) & ~ENABLE_QUICK_EDIT_MODE);
		}

		protect_streams_from_other_modules();

		// Load and set icon
		auto hwnd = GetConsoleWindow();
		if (hwnd)
		{
			const auto self = utils::nt::library::get_by_address(Sys_CreateConsole);
			const auto hIcon = LoadIconA(self, MAKEINTRESOURCE(ID_ICON));
			SendMessageA(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
			SendMessageA(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			printf_hook.create(printf, printf_stub);
		}

		void post_unpack() override
		{
			const auto thread = CreateThread(nullptr, 0, Sys_CreateConsole, nullptr, 0, nullptr);
			if (thread)
			{
				CloseHandle(thread);
			}
		}

		void pre_destroy() override
		{
			exit = true;
		}
	};
}

REGISTER_COMPONENT(console::component)
