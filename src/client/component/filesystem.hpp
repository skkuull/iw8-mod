#pragma once

namespace filesystem
{
	std::string read_file(const std::string& path);
	bool read_file(const std::string& path, std::string* data, std::string* real_path = nullptr);
	bool find_file(const std::string& path, std::string* real_path);
	bool exists(const std::string& path);

	std::vector<std::string> list_files(const std::string& dir, bool override_by_priority = false);

	void register_path(const std::filesystem::path& path);
	void unregister_path(const std::filesystem::path& path);
	void update_mod_path();

	std::vector<std::string> get_search_paths();
	std::vector<std::string> get_search_paths_rev();

	// the game's CreateFileA (main.cpp owns that import); redirects per-instance files
	HANDLE WINAPI create_file_a(LPCSTR name, DWORD access, DWORD sharing, LPSECURITY_ATTRIBUTES attributes,
		DWORD disposition, DWORD flags, HANDLE template_file);
}