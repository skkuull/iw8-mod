#pragma once

namespace demonware
{
	class bdABTesting final : public service
	{
	public:
		bdABTesting();
	private:
		struct enrollment { std::string token; uint64_t expires{}; };
		mutable std::unordered_map<uint64_t, enrollment> enrollments_;
		void enroll(service_server* server, byte_buffer* buffer) const;
	};
}
