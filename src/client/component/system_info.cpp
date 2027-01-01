#include <std_include.hpp>

#include "console.hpp"
#include "loader/component_loader.hpp"

#include <version.hpp>
#include <utils/hook.hpp>
#include <utils/string.hpp>

#define XFILE_VER 4087

namespace system_info
{
	namespace
	{
		utils::hook::detour boot_check_title_os_version_hook;
		void boot_check_title_os_version_stub()
		{
			boot_check_title_os_version_hook.invoke<void>();

			_OSVERSIONINFOA version_info{};
			MEMORYSTATUSEX memory_info{};
			memory_info.dwLength = sizeof(MEMORYSTATUSEX);

			console::info("------ BUILD INFO ------");
			#ifdef _DEBUG
			console::info("Build type: Debug\n");
#else
			console::info("Build type: Release\n");
#endif
			console::info("Build version: %s\n", VERSION);
			console::info("Playlist version: %u\n", *reinterpret_cast<unsigned int*>(0x14C5484DC));
			console::info("Protocol version: %u\n", *reinterpret_cast<unsigned int*>(0x1413E35D0));
			console::info("XFile version: %u\n", XFILE_VER);
			console::info("Windows version: %s\n", IsWindows10OrGreater() ? "11" : "10");

			if (GlobalMemoryStatusEx(&memory_info))
			{
				console::info("Total Physical Memory: %llu MB\n", memory_info.ullTotalPhys / (1024ull * 1024ull));
				console::info("Free Physical Memory: %llu MB\n", memory_info.ullAvailPhys / (1024ull * 1024ull));
			}

			console::info("------------------------\n");
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			boot_check_title_os_version_hook.create(0x1413FFFB0, boot_check_title_os_version_stub);
		}
	};
}

REGISTER_COMPONENT(system_info::component)