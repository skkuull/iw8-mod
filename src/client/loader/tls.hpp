#pragma once
#include <utils/nt.hpp>

namespace tls
{
	PIMAGE_TLS_DIRECTORY allocate_tls_index();
	void prepare_game_tls(const utils::nt::library& library, PIMAGE_TLS_DIRECTORY tls_directory);
	void start_callbacks();
}
