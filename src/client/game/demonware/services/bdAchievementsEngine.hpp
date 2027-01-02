#pragma once

namespace demonware
{
	class bdAchievementsEngine final : public service
	{
	public:
		bdAchievementsEngine();

	private:
		void getAchievementStates(service_server* server, byte_buffer* buffer) const;
		void getUserState(service_server* server, byte_buffer* buffer) const;
	};
}
