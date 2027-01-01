#pragma once
#include "http_server.hpp"

namespace demonware
{
	// The uno/umbrella identity endpoint. The native legacy login POSTs its issued auth
	// ticket to .../v1.0/tokens/lsg/ and expects the account/session identity JSON back.
	class umbrella_server final : public http_server
	{
	public:
		using http_server::http_server;

	private:
		void request(const http_request& value) override;
	};
}
