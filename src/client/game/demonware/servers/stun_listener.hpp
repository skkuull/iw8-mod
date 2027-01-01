#pragma once

namespace demonware
{
	// A real UDP endpoint also serves clients using Winsock registered I/O.
	class stun_listener final
	{
	public:
		stun_listener() = default;
		stun_listener(const stun_listener&) = delete;
		stun_listener& operator=(const stun_listener&) = delete;
		~stun_listener() { this->stop(); }
		void start();
		void stop();
		void frame();
		uint32_t address() const { return address_.sin_addr.s_addr; }
		uint16_t port() const { return ntohs(address_.sin_port); }
	private:
		SOCKET socket_ = INVALID_SOCKET;
		sockaddr_in address_{};
		bool winsock_{};
	};
}
