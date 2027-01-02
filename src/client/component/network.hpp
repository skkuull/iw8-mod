#pragma once
#include "game/game.hpp"

namespace network
{
	using callback = std::function<void(const game::netadr_t&, const std::string_view&)>;

	constexpr std::size_t engine_packet_buffer_size = 1264;
	constexpr std::size_t packet_trailer_size = 3;
	constexpr std::size_t max_packet_size = engine_packet_buffer_size - packet_trailer_size;

	void on(const std::string& command, const callback& callback);
	void send(const game::netadr_t& address, const std::string& command, const std::string& data = {}, char separator = ' ');
	void send_data(const game::netadr_t& address, const std::string& data);

	bool resolve_address(const std::string& str, game::netadr_t* address);
	bool are_addresses_equal(const game::netadr_t& a, const game::netadr_t& b);

	const char* net_adr_to_string(const game::netadr_t& a);
	uint16_t get_port();
}

inline bool operator==(const game::netadr_t& a, const game::netadr_t& b)
{
	return network::are_addresses_equal(a, b);
}

inline bool operator!=(const game::netadr_t& a, const game::netadr_t& b)
{
	return !(a == b);
}
