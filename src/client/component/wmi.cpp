#include <std_include.hpp>

#include "game/game.hpp"
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>

namespace wmi
{
	namespace
	{
		HRESULT WINAPI co_initialize_ex_stub(LPVOID pvReserved, DWORD dwCoInit)
		{
			if ((uint64_t)_ReturnAddress() == 0x1421C168B)
			{
				return E_FAIL;
			}

			return CoInitializeEx(pvReserved, dwCoInit);
		}
	}

	class component final : public component_interface
	{
	public:
		void* load_import(const std::string& library, const std::string& function) override
		{
			if (function == "CoInitializeEx")
			{
				return co_initialize_ex_stub;
			}

			return nullptr;
		}

		void post_unpack() override
		{
			// disable WMI and remove Hardware query(uses WMI)
			utils::hook::set<uint8_t>(0x141B39BC0, 0xC3); // WMI
			utils::hook::set<uint8_t>(0x1421C1FB0, 0xC3); // Hardware query
		}
	};
}

REGISTER_COMPONENT(wmi::component)