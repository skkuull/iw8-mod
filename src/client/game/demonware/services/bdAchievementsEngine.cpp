#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdAchievementsEngine.hpp"
#include "../structured_reply.hpp"
#include "../account.hpp"
#include <utils/io.hpp>
#include <charconv>
#include <set>

namespace demonware
{
	bdAchievementsEngine::bdAchievementsEngine() : service(125, "bdAchievementsEngine")
	{
		this->register_task(3, &bdAchievementsEngine::get_states);
		this->register_task(9, &bdAchievementsEngine::get_user_state);
	}

	void bdAchievementsEngine::get_states(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer, 8192);
		const auto context = request.string(1);
		if (context.empty() || context.size() > 128 || !std::all_of(context.begin(), context.end(),
			[](unsigned char c) { return isalnum(c) || c == '_' || c == '-'; }))
			throw std::runtime_error("Invalid achievement context");

		std::set<uint64_t> kinds, statuses, ids;
		std::set<std::string> names;
		size_t limit = 100;
		for (const auto& field : request.fields())
		{
			switch (field.tag)
			{
			case 2: case 3: case 5: case 7:
				if (field.wire != 0) throw std::runtime_error("Invalid achievement filter");
				if (field.tag == 2) kinds.insert(field.number);
				if (field.tag == 5) statuses.insert(field.number);
				if (field.tag == 7) ids.insert(field.number);
				if (field.tag == 3)
				{
					if (!field.number || field.number > 100) throw std::runtime_error("Invalid achievement page size");
					limit = field.number;
				}
				break;
			case 6: names.insert(field.bytes); break;
			case 9: case 10:
				server->create_reply(this->task_id(), BD_ACCESS_DENIED).send_struct();
				return;
			}
		}
		const auto token = request.string(4);
		size_t start{};
		if (!token.empty())
		{
			const auto parsed = std::from_chars(token.data(), token.data() + token.size(), start);
			if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size()) throw std::runtime_error("Invalid achievement page");
		}
		const auto path = storage_path() / "achievements" / (context + "-states.json");
		std::string data = "[]";
		if (utils::io::file_exists(path.string()) && !utils::io::read_file(path.string(), &data)) throw std::runtime_error("Achievement storage unavailable");
		rapidjson::Document rows;
		rows.Parse(data.data(), data.size());
		if (data.size() > 1048576 || rows.HasParseError() || !rows.IsArray() || start > rows.Size()) throw std::runtime_error("Invalid achievement state list");
		std::string response, next;
		size_t count{};
		for (size_t i = start; i < rows.Size(); ++i)
		{
			const auto& row = rows[static_cast<unsigned>(i)];
			if (!row.IsObject() || !row.HasMember("name") || !row["name"].IsString() || row["name"].GetStringLength() > 100)
				throw std::runtime_error("Invalid stored achievement");
			const std::string name(row["name"].GetString(), row["name"].GetStringLength());
			std::string state;
			protobuf::bytes(state, 1, name);
			const char* keys[] = {"kind", "progress", "progressTarget", "status", "completionTimestamp", "activationTimestamp", "expirationTimestamp", "completionCount", "id"};
			for (unsigned k = 0; k < 9; ++k)
			{
				if (!row.HasMember(keys[k]) || !row[keys[k]].IsUint64()) throw std::runtime_error("Incomplete achievement state");
				protobuf::number(state, k == 8 ? 11 : k + 2, row[keys[k]].GetUint64());
			}
			if ((!kinds.empty() && !kinds.contains(row["kind"].GetUint64())) ||
				(!statuses.empty() && !statuses.contains(row["status"].GetUint64())) ||
				(!ids.empty() && !ids.contains(row["id"].GetUint64())) || (!names.empty() && !names.contains(name))) continue;
			if (count == limit) { next = std::to_string(i); break; }
			protobuf::bytes(response, 1, state);
			++count;
		}
		protobuf::bytes(response, 2, next);
		send_structured_reply(server, this->task_id(), std::move(response));
	}

	void bdAchievementsEngine::get_user_state(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer, 4096);
		const auto context = request.string(1);
		if (context.empty() || context.size() > 128 || !std::all_of(context.begin(), context.end(), [](const unsigned char c)
			{ return isalnum(c) || c == '_' || c == '-'; }))
			throw std::runtime_error("Invalid achievement context");
		std::string state = "{}";
		const auto path = storage_path() / "achievements" / (context + ".json");
		if (utils::io::file_exists(path.string()) && !utils::io::read_file(path.string(), &state))
			throw std::runtime_error("Could not read achievement state");
		if (state.size() > 4096) throw std::runtime_error("Achievement state exceeds native limit");
		rapidjson::Document document;
		document.Parse(state.data(), state.size());
		if (document.HasParseError() || !document.IsObject()) throw std::runtime_error("Invalid saved achievement state");
		std::string response;
		protobuf::bytes(response, 1, state);
		send_structured_reply(server, this->task_id(), std::move(response));
	}
}
