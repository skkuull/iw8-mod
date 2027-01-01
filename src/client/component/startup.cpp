#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>

namespace startup
{
	class component final : public component_interface
	{
	public:
		component_priority priority() override
		{
			return component_priority::startup;
		}

		void post_load() override
		{
			// skip two startup routines that break with the loader: an unnamed one,
			// and TlsCallback_2, which runs timing checks when the game attaches
			utils::hook::set<uint8_t>(0x1403061A0, 0xC3);
			utils::hook::set<uint8_t>(0x140ADC8E0, 0xC3); // TlsCallback_2
		}
	};
}

REGISTER_COMPONENT(startup::component)
