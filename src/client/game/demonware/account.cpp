#include <std_include.hpp>
#include "account.hpp"

#include <utils/cryptography.hpp>
#include <utils/properties.hpp>

namespace demonware
{
	namespace
	{
		std::string resolve_username()
		{
			char name[64]{};
			auto length = static_cast<DWORD>(sizeof(name));
			std::string result = GetUserNameA(name, &length) ? std::string(name) : "Player";
			if (result.empty())
			{
				result = "Player";
			}

			if (result.size() > 31)
			{
				result.resize(31);
			}

			return result;
		}
	}

	const std::string& get_username()
	{
		static const std::string username = resolve_username();
		return username;
	}

	namespace
	{
		uint64_t user_id_override{};

		uint64_t get_legacy_user_id()
		{
			const auto hash = utils::cryptography::jenkins_one_at_a_time::compute(get_username());
			return 0x1100000000000000ull | static_cast<uint64_t>(hash);
		}

		std::filesystem::path get_players_path()
		{
			return utils::properties::get_appdata_path() / "players";
		}
	}

	void set_user_id(const uint64_t id)
	{
		user_id_override = id;

		// Keep the player's data when moving from the old username-based id
		const auto legacy = get_players_path() / std::to_string(get_legacy_user_id());
		const auto current = get_players_path() / std::to_string(id);

		std::error_code ec;
		if (id != get_legacy_user_id() && std::filesystem::exists(legacy, ec) && !std::filesystem::exists(current, ec))
		{
			std::filesystem::copy(legacy, current, std::filesystem::copy_options::recursive, ec);
		}
	}

	uint64_t get_user_id()
	{
		return user_id_override ? user_id_override : get_legacy_user_id();
	}

	std::filesystem::path storage_path()
	{
		return get_players_path() / std::to_string(get_user_id());
	}
}
