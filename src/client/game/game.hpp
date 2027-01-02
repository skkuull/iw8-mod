#pragma once

#include "engine/engine.hpp"

#include "structs.hpp"

namespace game
{
	extern uint64_t base_address;

	template <typename T>
	class symbol
	{
	public:
		symbol(const size_t address)
			: address_(reinterpret_cast<T*>(address))
		{
		}

		T* get() const
		{
			return address_;
		}

		operator T* () const
		{
			return this->get();
		}

		T* operator->() const
		{
			return this->get();
		}

	private:
		T* address_;
	};

	// Global game types
	constexpr auto CRITSECT_CBUF = 0x23;

	// Engine stuff..
	using namespace engine::client::screen_placement;

	using namespace engine::database::db_assetenum;
	using namespace engine::database::db_assetnames;
	using namespace engine::database::db_registery;

	using namespace engine::luashared::luashared_dvar;
	using namespace engine::luiscript::luiscript;

	using namespace engine::server::sv_client;

	using namespace engine::qcommon::cmd;
	using namespace engine::qcommon::com_frontend_scene;
	using namespace engine::qcommon::com_storage;

	using namespace engine::win32::win_syscon;

	int R_TextWidth_fake(const char* text, int maxChars, GfxFont* font);
	void client_println(int client_num, const std::string& text);
	bool cheats_ok(int client_num = -1, bool print = false);
	bool IsPartySystemActive();
	BgStatic*& BgStatic_GetActiveStatics();
	bool CL_IsGameClientActive(int localClientNum);

	extern const char* G_GAME_MODE_STRINGS_FORMATTED[];

	bool is_supported_version();
	void verify_game_version();

	namespace environment
	{
		bool is_dedi();
	}
}

#include "symbols.hpp"
