#pragma once
#include "../service.hpp"

namespace demonware
{
	// Service 10. Serves the publisher files embedded as resources (manifest, pack patch,
	// playlist) and stores per-user files under the local players directory.
	class bdStorage final : public service
	{
	public:
		bdStorage();

	private:
		void list_publisher_files(service_server* server, byte_buffer* buffer) const;
		void get_publisher_file(service_server* server, byte_buffer* buffer) const;
		void upload_files(service_server* server, byte_buffer* buffer) const;
	};
}
