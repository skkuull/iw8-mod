#pragma once

namespace demonware
{
	// The game downloads publisher objects (the playlist) over its own HTTP stack, which our
	// socket hooks don't see, so they're served from a real listener on the loopback address
	namespace publisher_server
	{
		std::string get_url(const std::string& context, const std::string& name);

		void frame();
		void stop();
	}
}
