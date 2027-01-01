#pragma once

namespace demonware
{
	struct relay_client_credentials
	{
		uint64_t user{};
		uint64_t expires{};
		std::string opaque;
		std::string secret;
	};

	class relay_token_authority final
	{
	public:
		relay_token_authority();
		std::string issue(uint64_t user, uint64_t now);
		std::optional<relay_client_credentials> authenticate(const std::string& opaque, uint64_t now) const;
	private:
		std::string signature(const std::string& payload) const;
		std::string key_;
		mutable std::mutex mutex_;
		std::unordered_map<std::string, relay_client_credentials> tokens_;
	};

	relay_token_authority& relay_tokens();
}
