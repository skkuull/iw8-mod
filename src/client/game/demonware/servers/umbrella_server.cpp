#include <std_include.hpp>
#include "umbrella_server.hpp"
#include "../account.hpp"
#include "component/battlenet.hpp"
#include "component/console.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		std::string token()
		{
			std::string data(32, '\0');
			utils::cryptography::random::get_data(data.data(), data.size());
			return utils::cryptography::base64::encode(data);
		}
	}

	void umbrella_server::request(const http_request& value)
	{
		if (value.target.find("/tokens/lsg/") == std::string::npos)
		{
			this->respond(404, "{}");
			return;
		}

		const auto id = std::to_string(get_user_id());
		const auto now = static_cast<uint32_t>(time(nullptr));

		rapidjson::Document doc;
		doc.SetObject();
		auto& allocator = doc.GetAllocator();
		const auto add_string = [&](const char* key, const std::string& text)
		{
			doc.AddMember(rapidjson::StringRef(key), rapidjson::Value(text.data(), static_cast<rapidjson::SizeType>(text.size()), allocator), allocator);
		};
		const auto account_object = [&](rapidjson::Value& parent)
		{
			rapidjson::Value account(rapidjson::kObjectType);
			account.AddMember("accountID", rapidjson::Value(id.data(), static_cast<rapidjson::SizeType>(id.size()), allocator), allocator);
			account.AddMember("accountType", "bnet", allocator);
			const auto username = battlenet::get_username();
			account.AddMember("username", rapidjson::Value(username.data(), static_cast<rapidjson::SizeType>(username.size()), allocator), allocator);
			parent.PushBack(account, allocator);
		};

		add_string("umbrellaID", id);
		add_string("userID", id);
		add_string("accountType", "bnet");
		add_string("username", battlenet::get_username());
		doc.AddMember("expires", now + 0xE10, allocator);
		doc.AddMember("refreshTokenExpires", now + 0x15180, allocator);
		add_string("refreshToken", token());
		add_string("accessToken", token());
		add_string("token", token());
		add_string("accountID", id);
		add_string("secondaryAccountID", "0");

		rapidjson::Value accounts(rapidjson::kArrayType);
		account_object(accounts);
		doc.AddMember("accounts", accounts, allocator);

		rapidjson::StringBuffer buffer;
		rapidjson::Writer<rapidjson::StringBuffer, rapidjson::Document::EncodingType, rapidjson::ASCII<>> writer(buffer);
		doc.Accept(writer);

		this->respond(200, std::string(buffer.GetString(), buffer.GetLength()));
		console::demonware("[umbrella] issued identity for %s\n", id.data());
	}
}
