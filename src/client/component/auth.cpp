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

	/*
	namespace
	{
		bool send_connect_data(game::netsrc_t sock, game::netadr_s* adr, const char* format, const int len)
		{
			std::string connect_string(format, len);
			game::SV_Cmd_TokenizeString(connect_string.data());
			const auto _0 = gsl::finally([]()
			{
				game::SV_Cmd_EndTokenizedString();
			});

			const command::params_sv params;
			if (params.size() < 3)
			{
				return false;
			}

			utils::info_string info_string{ std::string{params[2]} };

			game::dvar_t* password = game::Dvar_FindVar("password");
			info_string.set("password", password && password->current.string && password->current.string[0] != '\0' ? 
				password->current.string : "0");

			auto clanAbbrev = game::GamerProfile_GetClanName(0);
			if (clanAbbrev && *clanAbbrev)
			{
				info_string.set("clanAbbrev", clanAbbrev);
			}

			connect_string.clear();
			connect_string.append(params[0]);
			connect_string.append(" ");
			connect_string.append(params[1]);
			connect_string.append(" ");
			connect_string.append("\"" + info_string.build() + "\"");

			std::string packet_data = "\xFF\xFF\xFF\xFF";
			packet_data.append(connect_string);
			network::send_data(*adr, packet_data);
			return true;
		}

		void direct_connect(game::netadr_s* from, game::msg_t* msg)
		{
			const auto offset = 4;

			if (msg->cursize < offset)
			{
				network::send(*from, "error", "Invalid connect data!", '\n');
				return;
			}

			game::SV_Cmd_EndTokenizedString();
			game::SV_Cmd_TokenizeString(msg->data + offset);

			const command::params_sv params;
			if (params.size() < 3)
			{
				network::send(*from, "error", "Invalid connect string!", '\n');
				return;
			}

			const utils::info_string info_string{ std::string{params[2]} };
			const auto steam_id = info_string.get("xuid");
			const auto challenge = info_string.get("challenge");

			if (steam_id.empty() || challenge.empty())
			{
				network::send(*from, "error", "Invalid connect data!", '\n');
				return;
			}

			game::SV_ClientMP_DirectConnect(from);
		}

		void* get_direct_connect_stub()
		{
			return utils::hook::assemble([](utils::hook::assembler& a)
			{
				a.lea(rcx, qword_ptr(rsp, 0x20));
				a.mov(qword_ptr(rsp, 0x30), eax);
				a.movaps(xmmword_ptr(rsp, 0x20), xmm0);

				a.pushad64();
				a.mov(rdx, rsi);
				a.call_aligned(direct_connect);
				a.popad64();

				a.jmp(0x140C58A7F);
			});
		}
	}
	*/

	uint64_t get_guid()
	{
		// TODO: if (game::environment::is_dedi())

		static const auto guid = 0x1100000000000000ull | (get_key().get_hash() & 0xFFFFFFFFull);
		return guid;
	}

	/*
	utils::hook::detour info_value_for_key_hook;
	char* info_value_for_key_stub(const char* s, const char* key)
	{
		// the server will check hashed password dvar on map rotate instead of the initial plain text one..?
		if (!strcmp(key, "password"))
		{
			key = "-690481622";
		}

		return info_value_for_key_hook.invoke<char*>(s, key);
	}

	void patch_info_string(char* s, const char* key, const char* value)
	{
		auto clanName = game::GamerProfile_GetClanName(0);
		utils::hook::invoke<void>(0x140CFB600, s, "clanAbbrev", clanName);
		utils::hook::invoke<void>(0x140CFB600, s, key, value);
	}
	*/

	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// Loading the key prints, so this has to wait until console's post_load has hooked printf
			demonware::set_user_id(get_guid());

			/*
			utils::hook::call(0x1409B28DD, patch_info_string);

			utils::hook::jump(0x140C58933, get_direct_connect_stub(), true);
			utils::hook::call(0x1409AADFD, send_connect_data);
			
			info_value_for_key_hook.create(0x140CFB9A0, info_value_for_key_stub);
			*/

			command::add("guid", []()
			{
				console::info("Your guid: %llu (%llX)\n", get_guid(), get_guid());
			});
		}
	};
}

REGISTER_COMPONENT(auth::component)
