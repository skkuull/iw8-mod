#pragma once

namespace demonware
{
	class bdAchievementsEngine final : public service
	{
	public:
		bdAchievementsEngine();
	private:
		void get_states(service_server* server, byte_buffer* buffer) const;
		void get_user_state(service_server* server, byte_buffer* buffer) const;
	};
}
