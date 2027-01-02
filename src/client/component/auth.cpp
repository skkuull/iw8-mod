#include <std_include.hpp>
#include "loader/component_loader.hpp"
#include "auth.hpp"

#include "command.hpp"
#include "console.hpp"
#include "network.hpp"
#include "scheduler.hpp"

#include "game/demonware/account.hpp"

#include <utils/hook.hpp>
#include <utils/info_string.hpp>
#include <utils/string.hpp>
#include <utils/smbios.hpp>
#include <utils/cryptography.hpp>
#include <utils/properties.hpp>
#include <utils/io.hpp>

namespace auth
{
	std::string get_player_suffix()
	{
		static const auto suffix = []() -> std::string
		{
			// other player stuff starts at 2, not 1 (giving each user on pc a seperate id)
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

		std::string get_protected_data()
		{
			std::string input = "X-Labs-IW8Mod-Auth"; // TODO: lol

			DATA_BLOB data_in{}, data_out{};
			data_in.pbData = reinterpret_cast<uint8_t*>(input.data());
			data_in.cbData = static_cast<DWORD>(input.size());
			if (CryptProtectData(&data_in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_LOCAL_MACHINE, &data_out) != TRUE)
			{
				return {};
			}

			const auto size = std::min<DWORD>(data_out.cbData, 52);
			std::string result{ reinterpret_cast<char*>(data_out.pbData), size };
			LocalFree(data_out.pbData);

			return result;
		}

		std::string get_key_entropy()
		{
			std::string raw_entropy;
			raw_entropy.append(get_player_suffix());
			raw_entropy.append(utils::smbios::get_uuid());
			raw_entropy.append(get_hw_profile_guid());
			//raw_entropy.append(get_protected_data()); // TODO: iw7-mod does this
			raw_entropy.append(get_hdd_serial());

			std::string random(32, '\0');
			utils::cryptography::random::get_data(random.data(), random.size());
			raw_entropy.append(random);

			// TODO ^^ hmmmm
			/*
			if (raw_entropy.empty())
			{
				raw_entropy.resize(32);
				utils::cryptography::random::get_data(raw_entropy.data(), raw_entropy.size());
			}
			*/

			return utils::cryptography::sha256::compute(raw_entropy);
		}

		bool load_key(utils::cryptography::ecc::key& key)
		{
			std::string data{};
			const auto key_path = get_key_path("private");
			
			if (!utils::io::read_file(key_path, &data))
			{
				console::warn("Private key file not found at: %s\n", key_path.data());
				return false;
			}

			key.deserialize(data);
			if (!key.is_valid())
			{
				console::error("Loaded key is invalid!\n");
				return false;
			}

			return true;
		}

		utils::cryptography::ecc::key generate_key()
		{
			auto key = utils::cryptography::ecc::generate_key(512, get_key_entropy());
			if (!key.is_valid())
			{
				throw std::runtime_error("Failed to generate cryptographic key!");
			}

			utils::io::write_file(get_key_path("private"), key.serialize());
			return key;
		}

		utils::cryptography::ecc::key load_or_generate_key()
		{
			utils::cryptography::ecc::key key{};
			if (load_key(key))
			{
				console::info("Loaded cryptographic key: %llX\n", key.get_hash());
				return key;
			}

			return generate_key();
		}

		utils::cryptography::ecc::key get_key_internal()
		{
			const auto key = load_or_generate_key();
			const auto key_path = get_key_path("public");

			if (!utils::io::write_file(key_path, key.get_public_key()))
			{
				console::error("Failed to write public key to: %s\n", key_path.data());
			}

			return key;
		}

		utils::cryptography::ecc::key& get_key()
		{
			static std::once_flag init_flag;
			static utils::cryptography::ecc::key key{};

			std::call_once(init_flag, []()
			{
				key = get_key_internal();
			});

			return key;
		}
	}

	namespace
	{
		constexpr auto invalid_address_handle = std::numeric_limits<unsigned int>::max();

		std::string get_password()
		{
			const auto* password = game::Dvar_FindVar("password");
			return password && password->current.string && *password->current.string ? password->current.string : "0";
		}

		void add_password_to_userinfo_stub(char* info, const char* key, const char* value)
		{
			game::Info_SetValueForKey(info, "password", get_password().data());
			game::Info_SetValueForKey(info, key, value);
		}

		void sv_client_mp_direct_connect_stub(game::netadr_t* from)
		{
			const command::params_sv params;
			if (params.size() < 3)
			{
				network::send(*from, "error", "Invalid connect string!", '\n');
				return;
			}

			const utils::info_string info_string{std::string{params[2]}};
			if (info_string.get("xuid").empty() || info_string.get("challenge").empty())
			{
				network::send(*from, "error", "Invalid connect data!", '\n');
				return;
			}

			if (from->addrHandleIndex == invalid_address_handle)
			{
				network::send(*from, "error", "EXE/ERR_UNREGISTERED_CONNECTION", '\n');
				return;
			}

			game::SV_ClientMP_DirectConnect(from);
		}
	}

	uint64_t get_guid()
	{
		constexpr auto guid_base = 0x1100000000000000ull;

		if (game::environment::is_dedi())
		{
			static const auto session_guid = guid_base | utils::cryptography::random::get_integer();
			return session_guid;
		}

		static const auto guid = guid_base | (get_key().get_hash() & 0xFFFFFFFFull);
		return guid;
	}

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// Loading the key prints, so this has to wait until console's post_load has hooked printf
			demonware::set_user_id(get_guid());

			utils::hook::call(0x14137D266, sv_client_mp_direct_connect_stub);
			utils::hook::call(0x1415E934B, add_password_to_userinfo_stub);

			scheduler::once([]()
			{
				game::Dvar_RegisterString("password", "", game::DVAR_FLAG_NONE, "Server password");
			}, scheduler::pipeline::main);

			command::add("guid", []()
			{
				console::info("Your guid: %llu (%llX)\n", get_guid(), get_guid());
			});
		}
	};
}

REGISTER_COMPONENT(auth::component)
