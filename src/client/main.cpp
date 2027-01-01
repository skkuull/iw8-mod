#include <std_include.hpp>
#include "loader/loader.hpp"
#include "loader/component_loader.hpp"
#include "loader/tls.hpp"
#include "game/game.hpp"

#include "component/console.hpp"
#include "component/filesystem.hpp"

#include <utils/finally.hpp>
#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

DECLSPEC_NORETURN void WINAPI exit_hook(const uint32_t code)
{
	component_loader::pre_destroy();
	ExitProcess(code);
}

HANDLE WINAPI create_file_a(LPCSTR name, DWORD access, DWORD sharing, LPSECURITY_ATTRIBUTES attributes,
	DWORD disposition, DWORD flags, HANDLE template_file)
{
	component_loader::post_unpack();
	MH_ApplyQueued();

	return filesystem::create_file_a(name, access, sharing, attributes, disposition, flags, template_file);
}

FARPROC load_binary(uint64_t* base_address)
{
	loader loader;
	utils::nt::library self;

	loader.set_import_resolver([self](const std::string& library, const std::string& function) -> void*
	{
		if (!_stricmp(library.data(), "discord_game_sdk.dll") && function == "DiscordCreate")
		{
			return self.get_proc<FARPROC>(function);
		}
		else if (!_stricmp(library.data(), "kernel32.dll") && function == "ExitProcess")
		{
			return exit_hook;
		}
		return component_loader::load_import(library, function);
	});

	const std::string binary = "game_dx12_ship_replay.exe";
	if (!utils::io::file_exists(binary))
	{
		throw std::runtime_error(utils::string::va(
			"Failed to find game binary (%s)!\nPlease copy iw8-mod.exe into your Modern Warfare development build folder and run it from there.",
			binary.data()));
	}

	return loader.load_library(binary, base_address);
}

void set_main_module(const uint64_t base_address)
{
	auto* const peb = reinterpret_cast<PPEB>(__readgsqword(0x60));
	static_assert(offsetof(PEB, Reserved3[1]) == 0x10);

	peb->Reserved3[1] = reinterpret_cast<void*>(base_address);
}

void remove_crash_file()
{
	utils::io::remove_file("Data/data/CASCRepair.mrk");
	utils::io::remove_file("__game_dx12_ship_replay");
}

void patch_imports()
{
	utils::hook::patch_import("kernel32.dll", "CreateFileA", create_file_a);
}

void enable_dpi_awareness()
{
	const utils::nt::library user32{"user32.dll"};
	const auto set_dpi = user32
		? user32.get_proc<BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT)>("SetProcessDpiAwarenessContext")
		: nullptr;
	if (set_dpi)
	{
		set_dpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	}
}

int main()
{
	console::init();

	FARPROC entry_point{};
	enable_dpi_awareness();
	srand(uint32_t(time(nullptr)));

	{
		component_loader::sort();

		auto premature_shutdown = true;
		const auto _ = utils::finally([&premature_shutdown]()
		{
			if (premature_shutdown)
			{
				component_loader::pre_destroy();
			}
		});

		try
		{
			const utils::nt::library self;
			std::filesystem::current_path(self.get_folder());
			remove_crash_file();

			if (!component_loader::post_start()) return EXIT_FAILURE;

			uint64_t base_address{};
			entry_point = load_binary(&base_address);
			if (!entry_point)
			{
				throw std::runtime_error("Unable to load binary into memory");
			}

			if (base_address != 0x140000000)
			{
				throw std::runtime_error(utils::string::va(
					"Base address was 0x%llX and not 0x140000000", base_address));
			}

			game::verify_game_version();
			game::base_address = base_address;
			set_main_module(base_address);

			if (!component_loader::post_load()) return EXIT_FAILURE;
			patch_imports();
			MH_ApplyQueued();

			tls::start_callbacks();

			premature_shutdown = false;
		}
		catch (const std::exception& e)
		{
			MessageBoxA(nullptr, e.what(), "ERROR", MB_OK | MB_ICONERROR);
			return EXIT_FAILURE;
		}
	}

	return static_cast<int>(entry_point());
}

int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ PSTR, _In_ int)
{
	return main();
}
