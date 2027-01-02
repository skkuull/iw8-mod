#include <std_include.hpp>
#include "keys.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	std::string expand_key(const std::string& key, const std::string& label, const size_t length)
	{
		if (length > 255 * 20)
		{
			throw std::runtime_error("Invalid key expansion length");
		}

		// HMAC-SHA1 counter mode: block n = HMAC(key, block n-1 + label + n)
		std::string result, previous;
		for (uint8_t counter = 1; result.size() < length; ++counter)
		{
			previous = utils::cryptography::hmac_sha1::compute(previous + label + std::string(1, static_cast<char>(counter)), key);
			result += previous;
		}

		result.resize(length);
		return result;
	}

	const std::string& get_session_key()
	{
		static const std::string key = []
		{
			std::string result(24, '\0');
			for (auto i = 0u; i < result.size(); ++i)
			{
				result[i] = static_cast<char>(i);
			}

			return result;
		}();

		return key;
	}

	void derive_keys(crypto_state& state)
	{
		const auto hash = utils::cryptography::sha1::compute(state.transcript);
		const auto secret = utils::cryptography::hmac_sha1::compute(state.session_key, hash);
		const auto challenge = expand_key(secret, "CLIENTCHAL", 16);
		const auto data = expand_key(secret, "BDDATA", 72);
		state.client_response = challenge.substr(0, 8);
		state.response = challenge.substr(8, 8);
		// The native key schedule assigns distinct MAC keys per direction:
		// BDDATA[0:20] authenticates client sends, BDDATA[20:40] authenticates server sends.
		state.receive_hmac_key = data.substr(0, 20);
		state.hmac_key = data.substr(20, 20);
		state.decrypt_key = data.substr(40, 16);
		state.encrypt_key = data.substr(56, 16);
	}
}
