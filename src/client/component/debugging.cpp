#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>
#include <utils/flags.hpp>

namespace debugging
{
	namespace
	{
		void raise_exception(const uint32_t code, const uint32_t flags, const uint32_t args_num, const uint64_t* args)
		{
			// Thread naming and engine-internal exceptions would break into an attached debugger
			if (code == 0x1337 || code == 0x1338 || code == 0x406D1388)
			{
				return;
			}

			RaiseException(code, flags, args_num, args);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			if (utils::flags::has_flag("debug"))
			{
				utils::hook::patch_import("kernel32.dll", "RaiseException", raise_exception);
			}
		}
	};
}

REGISTER_COMPONENT(debugging::component)
