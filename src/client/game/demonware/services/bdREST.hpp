#pragma once

namespace demonware
{
	class bdREST final : public service
	{
	public:
		bdREST();

	private:
		void request(service_server* server, byte_buffer* buffer) const;
	};
}
