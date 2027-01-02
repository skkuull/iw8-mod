#include "http.hpp"
#include "nt.hpp"
#include <wininet.h>
#include <atlcomcli.h>

namespace utils::http
{
	namespace
	{
		using internet_handle = std::unique_ptr<void, decltype(&InternetCloseHandle)>;

		const DWORD download_timeout = 30'000;
		const auto download_buffer_size = 256 * 1024;

		internet_handle open_session()
		{
			internet_handle session{ InternetOpenA("iw8-mod", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0), &InternetCloseHandle };
			auto timeout = download_timeout;
			InternetSetOptionA(session.get(), INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
			InternetSetOptionA(session.get(), INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));
			return session;
		}

		DWORD get_status(const HINTERNET request)
		{
			DWORD status{};
			DWORD size = sizeof(status);
			HttpQueryInfoA(request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &size, nullptr);
			return status;
		}

		std::uint64_t get_content_length(const HINTERNET request)
		{
			char length[32]{};
			DWORD size = sizeof(length);
			return HttpQueryInfoA(request, HTTP_QUERY_CONTENT_LENGTH, length, &size, nullptr) ? std::strtoull(length, nullptr, 10) : 0;
		}
	}

	bool download_result::succeeded() const
	{
		return this->error == ERROR_SUCCESS && this->status == HTTP_STATUS_OK;
	}

	download_result download(const std::string& url, const data_callback& callback)
	{
		const DWORD flags = INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_UI | INTERNET_FLAG_NO_COOKIES;
		const auto session = open_session();
		const internet_handle request{ InternetOpenUrlA(session.get(), url.data(), nullptr, 0, flags, 0), &InternetCloseHandle };
		if (!request)
		{
			return { GetLastError(), 0, false };
		}

		download_result result{ ERROR_SUCCESS, get_status(request.get()), false };
		if (result.status != HTTP_STATUS_OK)
		{
			return result;
		}

		const auto total = get_content_length(request.get());
		std::vector<char> buffer(download_buffer_size);
		std::uint64_t received = 0;

		while (true)
		{
			DWORD size{};
			if (!InternetReadFile(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &size))
			{
				result.error = GetLastError();
				return result;
			}

			if (!size)
			{
				return result;
			}

			received += size;
			if (!callback(buffer.data(), size, received, total))
			{
				result.aborted = true;
				return result;
			}
		}
	}

	std::optional<std::string> get_data(const std::string& url)
	{
		CComPtr<IStream> stream;

		if (FAILED(URLOpenBlockingStreamA(nullptr, url.data(), &stream, 0, nullptr)))
		{
			return {};
		}

		char buffer[0x1000];
		std::string result;

		HRESULT status{};

		do
		{
			DWORD bytes_read = 0;
			status = stream->Read(buffer, sizeof(buffer), &bytes_read);

			if (bytes_read > 0)
			{
				result.append(buffer, bytes_read);
			}
		}
		while (SUCCEEDED(status) && status != S_FALSE);

		if (FAILED(status))
		{
			return {};
		}

		return {result};
	}

	std::future<std::optional<std::string>> get_data_async(const std::string& url)
	{
		return std::async(std::launch::async, [url]()
		{
			return get_data(url);
		});
	}

    std::optional<std::string> post_data(const std::string& url, const std::string& data, const std::string& headers)
    {
        HINTERNET hInternet = InternetOpenA("MyApp", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
        if (!hInternet) return {};

        URL_COMPONENTSA urlComp{};
        char hostName[256]{};
        char urlPath[1024]{};

        urlComp.dwStructSize = sizeof(urlComp);
        urlComp.lpszHostName = hostName;
        urlComp.dwHostNameLength = sizeof(hostName);
        urlComp.lpszUrlPath = urlPath;
        urlComp.dwUrlPathLength = sizeof(urlPath);

        if (!InternetCrackUrlA(url.data(), 0, 0, &urlComp))
        {
            InternetCloseHandle(hInternet);
            return {};
        }

        HINTERNET hConnect = InternetConnectA(hInternet, hostName, urlComp.nPort, nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
        if (!hConnect)
        {
            InternetCloseHandle(hInternet);
            return {};
        }

        const char* acceptTypes[] = { "*/*", nullptr };
        HINTERNET hRequest = HttpOpenRequestA(hConnect, "POST", urlPath, nullptr, nullptr, acceptTypes, (urlComp.nPort == INTERNET_DEFAULT_HTTPS_PORT ? INTERNET_FLAG_SECURE : 0), 0);
        if (!hRequest)
        {
            InternetCloseHandle(hConnect);
            InternetCloseHandle(hInternet);
            return {};
        }

        if (!HttpSendRequestA(hRequest, headers.data(), headers.size(), (LPVOID)data.data(), data.size()))
        {
            InternetCloseHandle(hRequest);
            InternetCloseHandle(hConnect);
            InternetCloseHandle(hInternet);
            return {};
        }

        std::string response;
        char buffer[4096];
        DWORD bytesRead = 0;

        while (InternetReadFile(hRequest, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0)
        {
            response.append(buffer, bytesRead);
        }

        InternetCloseHandle(hRequest);
        InternetCloseHandle(hConnect);
        InternetCloseHandle(hInternet);

        return response;
    }

    std::future<std::optional<std::string>> post_data_async(const std::string& url, const std::string& data)
    {
        return std::async(std::launch::async, [url, data]()
        {
            return post_data(url, data);
        });
    }
}
