#pragma once

namespace ui_scripting
{
	using function = int(*)(uintptr_t state);

	void add_function(const std::string& table, const std::string& name, function callback);
	void push_list(uintptr_t state, const std::vector<std::string>& values);
	std::string get_string(uintptr_t state, int index);
}
