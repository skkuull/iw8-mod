#pragma once

namespace demonware
{
	struct nat_introduction
	{
		sockaddr_in target{};
		std::string packet;
	};

	inline std::optional<nat_introduction> introduce_peer(const std::string& packet, const sockaddr_in& observed)
	{
		// v2: type, version16, opaque HMAC[10], identifier32, initiator addr[6],
		// peer addr[6]. Forward the authenticated challenge unchanged to
		// the requested peer, which replies directly to the initiator as type12.
		if (packet.size() != 29 || static_cast<uint8_t>(packet[0]) != 10 || packet[1] != 2 || packet[2] != 0)
			return std::nullopt;
		sockaddr_in peer{}, initiator{};
		peer.sin_family = initiator.sin_family = AF_INET;
		uint16_t peer_port{}, initiator_port{};
		memcpy(&initiator.sin_addr.s_addr, packet.data() + 17, 4);
		memcpy(&initiator_port, packet.data() + 21, 2);
		memcpy(&peer.sin_addr.s_addr, packet.data() + 23, 4);
		memcpy(&peer_port, packet.data() + 27, 2);
		peer.sin_port = htons(peer_port);
		initiator.sin_port = htons(initiator_port);
		if (initiator.sin_addr.s_addr != observed.sin_addr.s_addr || initiator.sin_port != observed.sin_port || peer_port == 0)
			return std::nullopt;
		auto forwarded = packet;
		forwarded[0] = 11;
		return nat_introduction{peer, std::move(forwarded)};
	}
}
