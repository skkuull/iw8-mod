#pragma once

namespace demonware
{
	class bdABTesting final : public service
	{
	public:
		bdABTesting();

	private:
		void enroll(service_server* server, byte_buffer* buffer) const;
	};
}
