#pragma once

namespace loadscreen
{
	std::vector<std::string> get_preload_zones();
	bool is_preloaded(const std::string& zone);

	bool is_map_table(const char* name);
	void add_map_table(const std::string& zone, const game::StringTable* table);
	game::StringTable* get_map_table(game::StringTable* stock_table);
}
