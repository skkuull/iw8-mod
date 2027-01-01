#pragma once

namespace demonware
{
	std::optional<std::string> load_publisher_file(const std::string& name);
	std::string publish_content(const std::string& context, const std::string& name, const std::string& content);
	std::string publisher_authorization();
	void frame_publisher_server();
	void stop_publisher_server();
}
