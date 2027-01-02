#include <std_include.hpp>
#include "progression.hpp"
#include "account.hpp"

#include <utils/io.hpp>

namespace demonware::progression
{
	namespace
	{
		std::mutex mutex;

		std::string get_path()
		{
			return (storage_path() / "progression.json").string();
		}

		uint64_t read_number(const rapidjson::Document& document, const char* key)
		{
			const auto member = document.FindMember(key);
			return member != document.MemberEnd() && member->value.IsUint64() ? member->value.GetUint64() : 0;
		}
	}

	state get()
	{
		std::lock_guard _(mutex);

		std::string data;
		if (!utils::io::read_file(get_path(), &data))
		{
			return {};
		}

		rapidjson::Document document;
		document.Parse(data.data(), data.size());
		if (document.HasParseError() || !document.IsObject())
		{
			return {};
		}

		return {
			read_number(document, "xp"),
			read_number(document, "rank"),
			read_number(document, "season_xp"),
			read_number(document, "season_rank"),
		};
	}

	void set(const state& value)
	{
		std::lock_guard _(mutex);

		rapidjson::Document document(rapidjson::kObjectType);
		auto& allocator = document.GetAllocator();
		document.AddMember("xp", value.xp, allocator);
		document.AddMember("rank", value.rank, allocator);
		document.AddMember("season_xp", value.season_xp, allocator);
		document.AddMember("season_rank", value.season_rank, allocator);

		rapidjson::StringBuffer buffer;
		rapidjson::PrettyWriter writer(buffer);
		document.Accept(writer);
		utils::io::write_file(get_path(), std::string(buffer.GetString(), buffer.GetSize()));
	}
}
