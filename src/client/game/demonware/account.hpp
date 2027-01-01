#pragma once

namespace demonware
{
	// A stable, process-local identity. No remote service issues or checks it; it only
	// has to be consistent across runs so stored player data keeps its owner.
	uint64_t get_user_id();
	void set_user_id(uint64_t id);
	const std::string& get_username();

	// Root for per-user storage written by bdStorage.
	std::filesystem::path storage_path();
}
