#include <std_include.hpp>
#include "signing.hpp"
#include <utils/cryptography.hpp>

namespace demonware
{
	namespace
	{
		rsa_key& signing_key()
		{
			// utils::cryptography's static initializer has already registered the math
			// descriptor, prng and hashes by the time this runs at component load.
			static rsa_key key = []
			{
				rsa_key value{};
				if (rsa_make_key(nullptr, find_prng("sprng"), 256, 65537, &value) != CRYPT_OK)
				{
					throw std::runtime_error("Could not create the Demonware signing key");
				}

				return value;
			}();

			return key;
		}
	}

	const std::string& auth_public_key()
	{
		static const std::string key = []
		{
			unsigned char buffer[512]{};
			auto size = static_cast<unsigned long>(sizeof(buffer));
			if (rsa_export(buffer, &size, PK_PUBLIC | PK_STD, &signing_key()) != CRYPT_OK || size != 294)
			{
				throw std::runtime_error("Could not export the Demonware signing key");
			}

			return std::string(reinterpret_cast<char*>(buffer), size);
		}();

		return key;
	}

	std::string sign_auth_response(const std::string& body)
	{
		const auto hash = utils::cryptography::sha256::compute(body);
		unsigned char signature[256]{};
		auto size = static_cast<unsigned long>(sizeof(signature));
		// The native verifier expects RSA-PSS over SHA-256 with a zero-length salt.
		if (rsa_sign_hash_ex(reinterpret_cast<const unsigned char*>(hash.data()), static_cast<unsigned long>(hash.size()),
			signature, &size, LTC_PKCS_1_PSS, nullptr, find_prng("sprng"), find_hash("sha256"), 0, &signing_key()) != CRYPT_OK)
		{
			throw std::runtime_error("Could not sign the Demonware response");
		}

		return utils::cryptography::base64::encode(signature, size);
	}
}
