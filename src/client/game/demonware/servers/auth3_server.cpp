#include <std_include.hpp>
#include "auth3_server.hpp"
#include "../account.hpp"
#include "../keys.hpp"
#include "../signing.hpp"
#include "component/battlenet.hpp"
#include "component/console.hpp"
#include <utils/cryptography.hpp>
#include <charconv>

namespace demonware
{
	namespace
	{
#pragma pack(push, 1)
		struct auth_ticket
		{
			uint32_t magic;
			uint8_t type;
			uint32_t title;
			uint32_t issued;
			uint32_t expires;
			uint64_t license;
			uint64_t user;
			char username[64];
			char session_key[24];
			char hash_magic[3];
			char hash[4];
		};
#pragma pack(pop)
		static_assert(sizeof(auth_ticket) == 128);

		uint64_t number(const rapidjson::Value& object, const char* name)
		{
			if (!object.IsObject() || !object.HasMember(name) || !object[name].IsString()) return 0;
			const auto& field = object[name];
			uint64_t result{};
			std::from_chars(field.GetString(), field.GetString() + field.GetStringLength(), result);
			return result;
		}
	}

	// bdAuthService POSTs the authentication request here; the native response-signature
	// check is neutered in demonware.cpp, so the ticket is returned in the clear.
	void auth3_server::request(const http_request& value)
	{
		if (value.method != "POST" || value.target.find("/auth/") == std::string::npos)
		{
			this->respond(404, "{}");
			return;
		}

		rapidjson::Document request;
		request.Parse(value.body.data(), value.body.size());
		if (request.HasParseError() || !request.IsObject())
		{
			this->respond(400, "{}");
			return;
		}

		const auto title = static_cast<uint32_t>(number(request, "title_id"));
		const auto task = number(request, "auth_task");
		const auto seed = static_cast<uint32_t>(number(request, "iv_seed"));

		const auto& session_key = get_session_key();

		auth_ticket ticket{};
		ticket.magic = 0xEFBDADDE;
		ticket.title = title;
		ticket.issued = static_cast<uint32_t>(time(nullptr));
		ticket.expires = ticket.issued + 0x7530;
		ticket.license = title;
		ticket.user = get_user_id();
		strncpy_s(ticket.username, battlenet::get_username().data(), _TRUNCATE);
		memcpy(ticket.session_key, session_key.data(), session_key.size());
		// A zero hash-magic field selects direct session-key derivation in the lobby.

		std::string server_ticket(128, '\0');
		memcpy(server_ticket.data(), session_key.data(), session_key.size());

		const auto client_ticket_b64 = utils::cryptography::base64::encode(reinterpret_cast<const uint8_t*>(&ticket), sizeof(ticket));
		const auto server_ticket_b64 = utils::cryptography::base64::encode(server_ticket);
		const auto reply_task = std::to_string(task + 1);
		const auto seed_str = std::to_string(seed);

		rapidjson::Document doc;
		doc.SetObject();
		auto& allocator = doc.GetAllocator();
		const auto add = [&](const char* key, const std::string& text)
		{
			doc.AddMember(rapidjson::StringRef(key), rapidjson::Value(text.data(), static_cast<rapidjson::SizeType>(text.size()), allocator), allocator);
		};
		add("auth_task", reply_task);
		add("code", "700");
		add("iv_seed", seed_str);
		add("client_ticket", client_ticket_b64);
		add("server_ticket", server_ticket_b64);
		add("client_id", "iw8-mod");
		add("account_type", "bnet");
		doc.AddMember("crossplay_enabled", false, allocator);
		doc.AddMember("loginqueue_enabled", false, allocator);
		doc.AddMember("lsg_endpoint", rapidjson::Value(), allocator);

		rapidjson::StringBuffer buffer;
		rapidjson::Writer<rapidjson::StringBuffer, rapidjson::Document::EncodingType, rapidjson::ASCII<>> writer(buffer);
		doc.Accept(writer);

		const std::string response(buffer.GetString(), buffer.GetLength());
		this->respond(200, response, "application/json", "X-Signature: " + sign_auth_response(response) + "\r\n");
		console::demonware("[auth3] authenticated %s\n", battlenet::get_username().data());
	}
}
