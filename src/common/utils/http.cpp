#include "http.hpp"
#include "nt.hpp"
#include <wininet.h>
#include <atlcomcli.h>

namespace utils::http
{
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
