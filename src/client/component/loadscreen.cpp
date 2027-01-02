#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "game/game.hpp"

#include "arena.hpp"
#include "console.hpp"
#include "dvars.hpp"
#include "fastfiles.hpp"
#include "loadscreen.hpp"

#include <utils/concurrency.hpp>
#include <utils/string.hpp>

namespace loadscreen
{
	namespace
	{
		enum map_table_column
		{
			COLUMN_REF = 0,
			COLUMN_NAME = 1,
			COLUMN_CAPS = 2,
			COLUMN_NIGHT_MAP = 3,
			COLUMN_COMPASS = 18,
			COLUMN_LOADING_IMAGE = 22,
			COLUMN_BASE_NAME = 24,
			COLUMN_HIDE_IN_MAP_SELECT = 28,
			COLUMN_COUNT,
		};

		using table_row = std::vector<std::string>;

		struct map_table
		{
			game::StringTable table{};
			std::vector<unsigned short> indices{};
			std::vector<unsigned int> hashes{};
			std::vector<const char*> strings{};
			std::deque<std::string> added_strings{};

			unsigned short add_string(const std::string& text)
			{
				for (size_t i = 0; i < this->strings.size(); ++i)
				{
					if (text == this->strings[i])
					{
						return static_cast<unsigned short>(i);
					}
				}

				unsigned int hash = 0;
				for (const auto c : utils::string::to_lower(text))
				{
					hash = hash * 31 + static_cast<unsigned char>(c);
				}

				this->strings.emplace_back(this->added_strings.emplace_back(text).data());
				this->hashes.emplace_back(hash);
				return static_cast<unsigned short>(this->strings.size() - 1);
			}
		};

		struct map_tables
		{
			std::unordered_map<std::string, table_row> usermap_rows{};
			const unsigned short* stock_cells{};
			bool changed{};
			std::vector<std::unique_ptr<map_table>> tables_in_use{};
		};

		utils::concurrency::container<map_tables> tables;
		utils::concurrency::container<std::unordered_set<std::string>> preloaded_zones;

		std::string get_cell(const game::StringTable* table, const int row, const int column)
		{
			const auto* text = table->strings[table->cellIndices[row * table->columnCount + column]];
			return text ? text : "";
		}

		int find_row(const game::StringTable* table, const std::string& map)
		{
			for (auto row = 0; row < table->rowCount; ++row)
			{
				if (get_cell(table, row, COLUMN_REF) == map)
				{
					return row;
				}
			}

			return -1;
		}

		void add_map(map_table& target, const game::StringTable* stock_table, const int template_row, const std::string& map, const table_row* usermap_row)
		{
			const auto columns = stock_table->columnCount;
			const auto* template_cells = &stock_table->cellIndices[template_row * columns];
			std::vector<unsigned short> cells(template_cells, template_cells + columns);

			const auto title = target.add_string(arena::get_title_key(map));
			cells[COLUMN_REF] = target.add_string(map);
			cells[COLUMN_NAME] = title;
			cells[COLUMN_CAPS] = title;
			cells[COLUMN_NIGHT_MAP] = target.add_string("");
			cells[COLUMN_COMPASS] = target.add_string("compass_map_" + map);
			cells[COLUMN_LOADING_IMAGE] = target.add_string("");
			cells[COLUMN_BASE_NAME] = title;
			cells[COLUMN_HIDE_IN_MAP_SELECT] = target.add_string("0");

			for (auto i = 1; usermap_row && i < columns && i < static_cast<int>(usermap_row->size()); ++i)
			{
				if (!usermap_row->at(i).empty())
				{
					cells[i] = target.add_string(usermap_row->at(i));
				}
			}

			target.indices.insert(target.indices.end(), cells.begin(), cells.end());
			++target.table.rowCount;
		}

		std::unique_ptr<map_table> build_table(game::StringTable* stock_table, const std::unordered_map<std::string, table_row>& usermap_rows)
		{
			const auto template_row = find_row(stock_table, "mp_hackney_yard");
			if (stock_table->columnCount < COLUMN_COUNT || template_row < 0)
			{
				console::warn("mapInfo.csv has an unknown layout, usermaps are not in the map list\n");
				return {};
			}

			auto result = std::make_unique<map_table>();
			result->table = *stock_table;
			result->indices.assign(stock_table->cellIndices, stock_table->cellIndices + stock_table->columnCount * stock_table->rowCount);
			result->hashes.assign(stock_table->hashes, stock_table->hashes + stock_table->uniqueCellCount);
			result->strings.assign(stock_table->strings, stock_table->strings + stock_table->uniqueCellCount);

			for (const auto& map : fastfiles::get_usermaps())
			{
				if (find_row(stock_table, map) < 0)
				{
					const auto row = usermap_rows.find(map);
					add_map(*result, stock_table, template_row, map, row == usermap_rows.end() ? nullptr : &row->second);
				}
			}

			result->table.cellIndices = result->indices.data();
			result->table.hashes = result->hashes.data();
			result->table.strings = result->strings.data();
			result->table.uniqueCellCount = static_cast<int>(result->strings.size());
			return result;
		}
	}

	std::vector<std::string> get_preload_zones()
	{
		std::vector<std::string> zones{};
		if (game::environment::is_dedi())
		{
			return zones;
		}

		for (const auto& map : fastfiles::get_usermaps())
		{
			const auto zone = map + "_load";
			if (fastfiles::exists(zone))
			{
				zones.emplace_back(zone);
			}
		}

		preloaded_zones.access([&](std::unordered_set<std::string>& preloaded)
		{
			preloaded.clear();
		});

		return zones;
	}

	bool is_preloaded(const std::string& zone)
	{
		return preloaded_zones.access<bool>([&](const std::unordered_set<std::string>& preloaded)
		{
			return preloaded.contains(zone);
		});
	}

	void refresh_map_table()
	{
		tables.access([](map_tables& state)
		{
			state.changed = true;
		});
	}

	bool is_map_table(const char* name)
	{
		return name && !_stricmp(name, "mp/mapinfo.csv");
	}

	void add_map_table(const std::string& zone, const game::StringTable* table)
	{
		if (!zone.ends_with("_load") || !table || !is_map_table(table->name))
		{
			return;
		}

		const auto map = zone.substr(0, zone.size() - "_load"s.size());
		const auto row = find_row(table, map);
		if (row < 0)
		{
			return;
		}

		table_row cells{};
		for (auto i = 0; i < table->columnCount; ++i)
		{
			cells.emplace_back(get_cell(table, row, i));
		}

		tables.access([&](map_tables& state)
		{
			state.usermap_rows[map] = std::move(cells);
			state.changed = true;
		});

		preloaded_zones.access([&](std::unordered_set<std::string>& preloaded)
		{
			preloaded.emplace(zone);
		});
	}

	game::StringTable* get_map_table(game::StringTable* stock_table)
	{
		return tables.access<game::StringTable*>([&](map_tables& state)
		{
			if (!state.tables_in_use.empty() && !state.changed && state.stock_cells == stock_table->cellIndices)
			{
				return &state.tables_in_use.back()->table;
			}

			auto table = build_table(stock_table, state.usermap_rows);
			if (!table)
			{
				return stock_table;
			}

			state.stock_cells = stock_table->cellIndices;
			state.changed = false;
			return &state.tables_in_use.emplace_back(std::move(table))->table;
		});
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			if (game::environment::is_dedi())
			{
				return;
			}

			dvars::override::register_bool("frontEndUseLoadFastfiles", true, game::DVAR_FLAG_NONE);
		}
	};
}

REGISTER_COMPONENT(loadscreen::component)
