#pragma once

#include <string>
#include <optional>
#include <future>
#include <functional>
#pragma comment(lib, "wininet.lib")

namespace utils::http
{
	struct download_result
	{
		unsigned long error;
		unsigned long status;
		bool aborted;

		bool succeeded() const;
	};

	using data_callback = std::function<bool(const char* data, size_t size, std::uint64_t received, std::uint64_t total)>;

	download_result download(const std::string& url, const data_callback& callback);

	std::optional<std::string> get_data(const std::string& url);
	std::future<std::optional<std::string>> get_data_async(const std::string& url);

	std::optional<std::string> post_data(const std::string& url, const std::string& data, const std::string& headers = "Content-Type: application/json\r\n");
	std::future<std::optional<std::string>> post_data_async(const std::string& url, const std::string& data);
}
