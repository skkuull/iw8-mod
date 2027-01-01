#include <std_include.hpp>
#include "relay_tokens.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		std::string random_bytes(size_t size)
		{
			std::string bytes(size, '\0');
			utils::cryptography::random::get_data(bytes.data(), bytes.size());
			return bytes;
		}
	}

	relay_token_authority::relay_token_authority() : key_(random_bytes(32)) {}

	std::string relay_token_authority::signature(const std::string& payload) const
	{
		hmac_state state{};
		std::string output(32, '\0');
		unsigned long length = 32;
		if (hmac_init(&state, find_hash("sha256"), reinterpret_cast<const unsigned char*>(key_.data()), static_cast<unsigned long>(key_.size())) != CRYPT_OK ||
			hmac_process(&state, reinterpret_cast<const unsigned char*>(payload.data()), static_cast<unsigned long>(payload.size())) != CRYPT_OK ||
			hmac_done(&state, reinterpret_cast<unsigned char*>(output.data()), &length) != CRYPT_OK || length != 32)
			throw std::runtime_error("Could not sign relay credentials");
		return output;
	}

	std::string relay_token_authority::issue(const uint64_t user, const uint64_t now)
	{
		std::lock_guard lock(mutex_);
		std::erase_if(tokens_, [now](const auto& item) { return item.second.expires <= now; });
		const auto expires = now + 3600;
		std::string opaque;
		opaque.append(reinterpret_cast<const char*>(&user), sizeof(user));
		opaque.append(reinterpret_cast<const char*>(&expires), sizeof(expires));
		opaque += random_bytes(8);
		opaque += this->signature(opaque);
		const auto secret = random_bytes(16);
		tokens_[opaque] = {user, expires, opaque, secret};
		// Native bdClientAuthToken v1: opaque server token[56], shared secret[16],
		// and a uint32 expiry delta. The relay validates the opaque token separately.
		std::string wire(1, '\x01');
		wire += opaque;
		wire += secret;
		const uint32_t delta = 3600;
		wire.append(reinterpret_cast<const char*>(&delta), sizeof(delta));
		return wire;
	}

	std::optional<relay_client_credentials> relay_token_authority::authenticate(const std::string& opaque, const uint64_t now) const
	{
		if (opaque.size() != 56) return std::nullopt;
		const auto expected = this->signature(opaque.substr(0, 24));
		unsigned difference{};
		for (size_t i = 0; i < expected.size(); ++i)
			difference |= static_cast<unsigned char>(expected[i]) ^ static_cast<unsigned char>(opaque[24 + i]);
		if (difference) return std::nullopt;
		std::lock_guard lock(mutex_);
		const auto found = tokens_.find(opaque);
		if (found == tokens_.end() || found->second.expires <= now) return std::nullopt;
		return found->second;
	}

	relay_token_authority& relay_tokens()
	{
		static relay_token_authority authority;
		return authority;
	}
}
