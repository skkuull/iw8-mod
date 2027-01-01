#pragma once

#include <string>
#include <optional>
#include <future>
#pragma comment(lib, "wininet.lib")

namespace utils::http
{
	std::optional<std::string> get_data(const std::string& url);
	std::future<std::optional<std::string>> get_data_async(const std::string& url);

	std::optional<std::string> post_data(const std::string& url, const std::string& data, const std::string& headers = "Content-Type: application/json\r\n");
	std::future<std::optional<std::string>> post_data_async(const std::string& url, const std::string& data);
}
