#pragma once

namespace demonware
{
	class bdObjectStore final : public service
	{
	public:
		bdObjectStore();
	private:
		void get_objects(service_server* server, byte_buffer* buffer) const;
		void upload_objects(service_server* server, byte_buffer* buffer) const;
		void publisher_metadata(service_server* server, byte_buffer* buffer) const;
	};
}
