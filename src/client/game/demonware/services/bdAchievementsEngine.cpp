#include <std_include.hpp>
#include "../dw_include.hpp"
#include "bdAchievementsEngine.hpp"
#include "../structured_reply.hpp"
#include "../progression.hpp"
#include "component/console.hpp"

#include <set>

namespace demonware
{
	namespace
	{
		// OnlineProgression reads the player's rank from this achievement and the officer rank from one per season
		constexpr uint64_t player_progression_id = 1000000;
		constexpr uint64_t season_progression_id = 1001001;
		constexpr uint64_t season_count = 7;

		constexpr uint64_t player_progression_kind = 0;
		constexpr uint64_t season_progression_kind = 6;

		struct filter
		{
			std::set<uint64_t> kinds;
			std::set<uint64_t> ids;
			std::set<std::string> names;

			bool matches(const uint64_t kind, const uint64_t id, const std::string& name) const
			{
				return (kinds.empty() || kinds.contains(kind))
					&& (ids.empty() || ids.contains(id))
					&& (names.empty() || names.contains(name));
			}
		};

		// repeated numbers come either one per field or packed into one length prefixed field
		void add_numbers(std::set<uint64_t>& values, const protobuf::field& field)
		{
			if (field.wire != 2)
			{
				values.insert(field.number);
				return;
			}

			size_t offset{};
			while (offset < field.bytes.size())
			{
				values.insert(protobuf::read_varint(field.bytes, offset));
			}
		}

		filter read_filter(const protobuf::message& request)
		{
			filter result;
			for (const auto& field : request.fields())
			{
				switch (field.tag)
				{
				case 2:
					add_numbers(result.kinds, field);
					break;
				case 6:
					result.names.insert(field.bytes);
					break;
				case 7:
					add_numbers(result.ids, field);
					break;
				}
			}

			return result;
		}

		// bdAchievementProgress: name, current and target progress; the game rejects the reply if any field is missing
		std::string progress(const std::string_view name, const uint64_t value)
		{
			std::string result;
			protobuf::bytes(result, 1, name);
			protobuf::number(result, 2, value);
			protobuf::number(result, 3, 0);
			return result;
		}

		// bdAchievementState: every field is required, only the kind, the progress values and the id are read here
		std::string achievement(const std::string& name, const uint64_t kind, const uint64_t id, const std::vector<std::string>& progresses)
		{
			std::string result;
			protobuf::bytes(result, 1, name);
			protobuf::number(result, 2, kind);
			protobuf::number(result, 3, 0); // progress
			protobuf::number(result, 4, 0); // progress target
			protobuf::number(result, 5, 1); // status: active, the game rejects anything outside 1 to 5
			protobuf::number(result, 6, 0); // completion timestamp
			protobuf::number(result, 7, 0); // activation timestamp
			protobuf::number(result, 8, 0); // expiration timestamp
			protobuf::number(result, 9, 0); // completion count
			for (const auto& value : progresses)
			{
				protobuf::bytes(result, 10, value);
			}

			protobuf::number(result, 11, id);
			return result;
		}
	}

	bdAchievementsEngine::bdAchievementsEngine() : service(125, "bdAchievementsEngine")
	{
		this->register_task(3, &bdAchievementsEngine::getAchievementStates);
		this->register_task(9, &bdAchievementsEngine::getUserState);
	}

	void bdAchievementsEngine::getAchievementStates(service_server* server, byte_buffer* buffer) const
	{
		const auto request = read_structured_request(buffer);
		const auto filter = read_filter(request);
		const auto state = progression::get();

		std::string response;
		if (filter.matches(player_progression_kind, player_progression_id, "player_progression"))
		{
			protobuf::bytes(response, 1, achievement("player_progression", player_progression_kind, player_progression_id, {
				progress("xp", state.xp),
				progress("rank", state.rank),
			}));
		}

		for (uint64_t season = 0; season < season_count; ++season)
		{
			const auto name = "season" + std::to_string(season);
			if (filter.matches(season_progression_kind, season_progression_id + season, name))
			{
				protobuf::bytes(response, 1, achievement(name, season_progression_kind, season_progression_id + season, {
					progress("xp", state.season_xp),
					progress("rank", state.season_rank),
					progress("level_xp", 0),
					progress("level", 0),
				}));
			}
		}

		if (console::demonware_debug())
		{
			std::string requested;
			for (const auto kind : filter.kinds) requested += " kind " + std::to_string(kind);
			for (const auto id : filter.ids) requested += " id " + std::to_string(id);
			for (const auto& name : filter.names) requested += " name " + name;
			console::demonware("[achievements] states requested:%s\n", requested.data());
		}

		// an empty page token (field 2) so the game stops paging
		protobuf::bytes(response, 2, {});
		send_structured_reply(server, this->task_id(), std::move(response));
	}

	void bdAchievementsEngine::getUserState(service_server* server, byte_buffer* /*buffer*/) const
	{
		std::string response;
		protobuf::bytes(response, 1, "{}");
		send_structured_reply(server, this->task_id(), std::move(response));
	}
}
