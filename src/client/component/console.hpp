#pragma once

#include <utils/string.hpp>
#include <utils/hook.hpp>

namespace console
{
	void init();
	void set_title(const std::string& title);
	DWORD WINAPI Sys_CreateConsole(LPVOID lp);

	enum console_type
	{
		con_type_error = 1,
		con_type_debug = 2,
		con_type_warning = 3,
		a4 = 4,
		a5 = 5,
		a6 = 6,
		con_type_info = 7,
		a8 = 8,
		a9 = 9,
		a10 = 10
	};

	void print(int type, const char* fmt, ...);
	void print_engine_output(const std::string& text);

	// demonware debugging (prints and the in-game debug overlay): -demonware, or always when built with DW_DEBUG
	bool demonware_debug();

	template <typename... Args>
	void error(const char* fmt, Args&&... args)
	{
		print(con_type_error, utils::string::va("[ERROR]: %s", fmt), std::forward<Args>(args)...);
	}

	template <typename... Args>
	void debug(const char* fmt, Args&&... args)
	{
#ifdef DEBUG
		print(con_type_debug, utils::string::va("[DEBUG]: %s", fmt), std::forward<Args>(args)...);
#endif
	}

	template <typename... Args>
	void warn(const char* fmt, Args&&... args)
	{
		print(con_type_warning, utils::string::va("[WARN]: %s", fmt), std::forward<Args>(args)...);
	}

	template <typename... Args>
	void info(const char* fmt, Args&&... args)
	{
		print(con_type_info, utils::string::va("[INFO]: %s", fmt), std::forward<Args>(args)...);
	}

	template <typename... Args>
	void demonware(const char* fmt, Args&&... args)
	{
		if (demonware_debug())
		{
			print(con_type_debug, utils::string::va("[DW]: %s", fmt), std::forward<Args>(args)...);
		}
	}

	template <typename... Args>
	void branding(const char* fmt, Args&&... args)
	{
		invoke_printf(con_type_debug, utils::string::va("%s", fmt), std::forward<Args>(args)...);
	}
}