#pragma once

namespace demonware
{
	class bdMessaging final : public service
	{
	public:
		bdMessaging();
	private:
		mutable std::unordered_map<uint64_t, std::unordered_set<std::string>> categories_;
		void unsubscribe_category(service_server* server, byte_buffer* buffer) const;
	};
}
