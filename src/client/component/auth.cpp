#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "auth.hpp"

#include "command.hpp"
#include "console.hpp"

#include "game/demonware/account.hpp"

#include <utils/string.hpp>
#include <utils/smbios.hpp>
#include <utils/cryptography.hpp>
#include <utils/properties.hpp>
#include <utils/io.hpp>

namespace auth
{
	namespace
	{
		std::string get_key_path(const char* name)
		{
			return (utils::properties::get_appdata_path() / utils::string::va("iw8-%s%s.key", name, get_player_suffix().data())).generic_string();
		}

		std::string get_hdd_serial()
		{
			DWORD serial{};
			if (!GetVolumeInformationA("C:\\", nullptr, 0, &serial, nullptr, nullptr, nullptr, 0))
			{
				return {};
			}

			return utils::string::va("%08X", serial);
		}

		std::string get_hw_profile_guid()
		{
			HW_PROFILE_INFO info{};
			if (!GetCurrentHwProfileA(&info))
			{
				return {};
			}

			return std::string{ info.szHwProfileGuid, std::strlen(info.szHwProfileGuid) };
		}

		std::string get_key_entropy()
		{
			std::string raw_entropy;
			raw_entropy.append(get_player_suffix());
			raw_entropy.append(utils::smbios::get_uuid());
			raw_entropy.append(get_hw_profile_guid());
			raw_entropy.append(get_hdd_serial());

			std::string random(32, '\0');
			utils::cryptography::random::get_data(random.data(), random.size());
			raw_entropy.append(random);

			return utils::cryptography::sha256::compute(raw_entropy);
		}

		bool load_key(utils::cryptography::ecc::key& key)
		{
			std::string data{};
			const auto key_path = get_key_path("private");
			if (!utils::io::read_file(key_path, &data))
			{
				return false;
			}

			key.deserialize(data);
			return key.is_valid();
		}

		utils::cryptography::ecc::key generate_key()
		{
			auto key = utils::cryptography::ecc::generate_key(512, get_key_entropy());
			if (!key.is_valid())
			{
				throw std::runtime_error("Failed to generate cryptographic key!");
			}

			// Runs during post_load, before the console can print: report nothing here
			utils::io::write_file(get_key_path("private"), key.serialize());
			return key;
		}

		utils::cryptography::ecc::key& get_key()
		{
			static std::once_flag init_flag;
			static utils::cryptography::ecc::key key{};

			std::call_once(init_flag, []()
			{
				if (!load_key(key))
				{
					key = generate_key();
				}
			});

			return key;
		}
	}

	std::string get_player_suffix()
	{
		static const auto suffix = []() -> std::string
		{
			// Give every game instance running on this PC its own identity
			for (auto i = 1; i <= 8; ++i)
			{
				const auto mutex = CreateMutexA(nullptr, FALSE, utils::string::va("iw8-mod-player-%d", i));
				if (!mutex)
				{
					break;
				}

				if (GetLastError() != ERROR_ALREADY_EXISTS)
				{
					return i == 1 ? std::string{} : utils::string::va("-%d", i);
				}

				CloseHandle(mutex);
			}

			return {};
		}();

		return suffix;
	}

	uint64_t get_guid()
	{
		// Keep the XUID layout the game already accepts; the low bits identify this install's key
		static const auto guid = 0x1100000000000000ull | (get_key().get_hash() & 0xFFFFFFFFull);
		return guid;
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			// The Demonware account (and so the in-game xuid) uses this install's guid
			demonware::set_user_id(get_guid());
		}

		void post_unpack() override
		{
			command::add("guid", []()
			{
				console::info("Your guid: %llu (%llX)\n", get_guid(), get_guid());
			});
		}
	};
}

REGISTER_COMPONENT(auth::component)
