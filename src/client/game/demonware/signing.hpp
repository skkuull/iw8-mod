#pragma once

namespace demonware
{
	// MW2019 verifies the Demonware authentication response against a public key baked into
	// the executable (referenced only by bdLoginTaskAuthenticate::processAuthJSON). The check
	// is inlined there with no separate verifier to stub, so instead of a byte patch we swap in
	// our own key and sign the response with its private half. This is the single signature the
	// title insists on; there is no account/session token or identity service behind it.
	const std::string& auth_public_key(); // 294-byte SPKI, copied over the embedded key
	std::string sign_auth_response(const std::string& body);
}
