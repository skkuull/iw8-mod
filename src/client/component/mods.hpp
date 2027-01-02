#pragma once

namespace mods
{
	std::string get_current();
	bool is_valid(const std::string& mod);
	bool is_mod_zone(const std::string& zone);
	std::vector<std::string> get_list();
	std::string get_description(const std::string& mod);
	unsigned int get_zone_flags();

	void load(const std::string& mod, const std::function<void()>& on_loaded = {});
}
