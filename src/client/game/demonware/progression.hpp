#pragma once

namespace demonware::progression
{
	// what the game reads from the achievements engine: the military rank and the current season's officer rank
	struct state
	{
		uint64_t xp{};
		uint64_t rank{};
		uint64_t season_xp{};
		uint64_t season_rank{};
	};

	state get();
	void set(const state& value);
}
