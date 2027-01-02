#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "command.hpp"
#include "console.hpp"
#include "fastfiles.hpp"
#include "party.hpp"
#include "scheduler.hpp"

#include "game/game.hpp"

#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace map_rotation
{
	namespace
	{
		DWORD previous_priority{};

		std::string get_dvar_string(const char* name)
		{
			const auto* dvar = game::Dvar_FindVar(name);
			return dvar && dvar->current.string ? dvar->current.string : std::string{};
		}

		void set_gametype(const std::string& gametype)
		{
			game::Dvar_SetStringByName("ui_gametype", gametype.data());
			game::Dvar_SetStringByName("g_gametype", gametype.data());
		}

		void launch_default_map()
		{
			const auto mapname = get_dvar_string("mapname");
			party::start_map(fastfiles::exists(mapname) ? mapname : "mp_rust", false);
		}

		std::string load_current_map_rotation()
		{
			auto rotation = get_dvar_string("sv_mapRotationCurrent");
			if (rotation.empty())
			{
				rotation = get_dvar_string("sv_mapRotation");
				game::Dvar_SetStringByName("sv_mapRotationCurrent", rotation.data());
			}

			return rotation;
		}

		void store_new_rotation(const std::vector<std::string>& elements, const size_t index)
		{
			std::string rotation;
			for (auto i = index; i < elements.size(); ++i)
			{
				if (!rotation.empty())
				{
					rotation.push_back(' ');
				}

				rotation.append(elements[i]);
			}

			game::Dvar_SetStringByName("sv_mapRotationCurrent", rotation.data());
		}

		void change_process_priority()
		{
			static const auto* sv_autoPriority = game::Dvar_FindVar("sv_autoPriority");
			if (!sv_autoPriority || !sv_autoPriority->current.enabled)
			{
				return;
			}

			previous_priority = GetPriorityClass(GetCurrentProcess());

			scheduler::on_game_initialized([]()
			{
				SetPriorityClass(GetCurrentProcess(), previous_priority);
			}, scheduler::pipeline::main, 1s);

			SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
		}

		void perform_map_rotation()
		{
			const auto rotation = utils::string::split(load_current_map_rotation(), ' ');

			for (size_t i = 0; i + 1 < rotation.size(); i += 2)
			{
				const auto& key = rotation[i];
				const auto& value = rotation[i + 1];

				if (key == "gametype")
				{
					set_gametype(value);
				}
				else if (key == "map")
				{
					store_new_rotation(rotation, i + 2);
					change_process_priority();

					if (!fastfiles::exists(value))
					{
						console::error("map_rotation: map '%s' doesn't exist, launching default.\n", value.data());
						break;
					}

					party::start_map(value, false);
					return;
				}
				else
				{
					console::warn("map_rotation: Invalid rotation key '%s'\n", key.data());
				}
			}

			launch_default_map();
		}

		void gscr_exit_level_stub()
		{
			scheduler::once(perform_map_rotation, scheduler::pipeline::main, 1s);
		}
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (!game::environment::is_dedi())
			{
				return;
			}

			scheduler::once([]()
			{
				game::Dvar_RegisterString("sv_mapRotation", "", game::DVAR_FLAG_NONE, "Maps and game types to play in order");
				game::Dvar_RegisterString("sv_mapRotationCurrent", "", game::DVAR_FLAG_NONE, "Rest of the map rotation");
				game::Dvar_RegisterBool("sv_autoPriority", false, game::DVAR_FLAG_NONE, "Lowers the process priority during map changes to not cause lags on other servers");
			}, scheduler::pipeline::main);

			command::add("map_rotate", perform_map_rotation);

			utils::hook::jump(reinterpret_cast<size_t>(game::GScr_ExitLevel.get()), gscr_exit_level_stub, true);
		}
	};
}

REGISTER_COMPONENT(map_rotation::component)
