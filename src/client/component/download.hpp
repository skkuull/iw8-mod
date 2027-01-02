#pragma once

#include "game/game.hpp"

#include <utils/info_string.hpp>

namespace download
{
	struct file_t
	{
		std::string name;
		std::string hash;
	};

	int begin(const std::string& text);
	void set_progress(int job, std::uint64_t progress, std::uint64_t total);
	void finish(int job);
	void fail(int job, const std::string& error);
	void show_error(const std::string& error);
	bool is_aborted(int job);

	void start_download(const game::netadr_t& target, const utils::info_string& info, const std::vector<file_t>& files);
	void stop_download();
}
