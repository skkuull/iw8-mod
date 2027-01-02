#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include "arena.hpp"
#include "console.hpp"
#include "fastfiles.hpp"
#include "localized_strings.hpp"

#include <utils/hook.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

#define MAX_MAPS 128

namespace arena
{
	namespace
	{
		utils::hook::detour ui_update_arenas_hook;

		const char* read_arenas_stub(const char* name, char* buffer, const int size)
		{
			if (!game::DB_ReadRawFile(name, buffer, size))
			{
				*buffer = 0;
			}

			std::string arenas = buffer;
			for (const auto& map : fastfiles::get_usermaps())
			{
				std::string arena{};
				if (!utils::io::read_file(utils::string::va("usermaps\\%s\\%s.arena", map.data(), map.data()), &arena))
				{
					continue;
				}

				if (arenas.size() + arena.size() + 2 > static_cast<size_t>(size))
				{
					console::warn("No space for the arena of %s\n", map.data());
					continue;
				}

				arenas.append("\n").append(arena);
			}

			strncpy_s(buffer, size, arenas.data(), _TRUNCATE);
			return buffer;
		}

		std::string get_text(const char* text)
		{
			if (!*text || !game::DB_XAssetExists(game::ASSET_TYPE_LOCALIZE_ENTRY, utils::string::to_lower(text).data()))
			{
				return text;
			}

			return game::SEH_StringEd_GetString(text);
		}

		template <size_t Size>
		void set_text(char (&field)[Size], const std::string& key)
		{
			localized_strings::override(key, get_text(field));
			strncpy_s(field, key.data(), _TRUNCATE);
		}

		void ui_update_arenas_stub()
		{
			ui_update_arenas_hook.invoke<void>();

			for (auto i = 0; i < *game::ui_num_maps; ++i)
			{
				auto& info = game::ui_map_infos.get()[i];
				const std::string map = info.mapLoadName;
				if (!fastfiles::usermap_exists(map))
				{
					continue;
				}

				info.isAliensMap |= map.starts_with("cp_");
				set_text(info.mapName, get_title_key(map));
				set_text(info.mapDescription, get_title_key(map) + "_DESC");
				console::info("Added usermap %s to the map list\n", map.data());
			}

			if (*game::ui_num_maps >= MAX_MAPS)
			{
				console::warn("The map list is full (%d maps)\n", MAX_MAPS);
			}
		}
	}

	std::string get_title_key(const std::string& map)
	{
		return "USERMAP/" + utils::string::to_upper(map);
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			utils::hook::call(0x1410C7959, read_arenas_stub);
			ui_update_arenas_hook.create(game::UI_UpdateArenas, ui_update_arenas_stub);
		}
	};
}

REGISTER_COMPONENT(arena::component)
