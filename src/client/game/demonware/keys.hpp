#pragma once

namespace demonware
{
	struct crypto_state
	{
		std::string transcript;
		std::string session_key;
		std::string response;
		std::string client_response;
		std::string hmac_key;
		std::string receive_hmac_key;
		std::string encrypt_key;
		std::string decrypt_key;
		uint32_t send_sequence{};
		uint32_t receive_sequence{};
		bool authenticated{};
	};

	std::string expand_key(const std::string& key, const std::string& label, size_t length);

	// The 24-byte lobby session key, shared by the issued auth ticket and the lobby handshake.
	const std::string& get_session_key();

	// bdLobbyConnectionCrypto210: derive the challenge and traffic keys from the handshake
	// transcript and the session key (direct-key mode, which the native IW8 client selects).
	void derive_keys(crypto_state& state);
}
