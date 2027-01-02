#pragma once

namespace demonware
{
	class bdObjectStore final : public service
	{
	public:
		bdObjectStore();

	private:
		void getUserObjects(service_server* server, byte_buffer* buffer) const;
		void uploadUserObjects(service_server* server, byte_buffer* buffer) const;
		void getPublisherObjectMetadata(service_server* server, byte_buffer* buffer) const;
		void getPublisherObjects(service_server* server, byte_buffer* buffer) const;

		void get_objects(service_server* server, byte_buffer* buffer, bool user_objects) const;
	};
}
