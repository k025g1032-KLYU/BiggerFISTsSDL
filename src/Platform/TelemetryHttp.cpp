#include "Platform/TelemetryHttp.h"

#include <fstream>
#include <string>
#include <windows.h>
#include <winhttp.h>

namespace {
struct InternetHandle {
    HINTERNET value = nullptr;
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
    explicit InternetHandle(HINTERNET handle) : value(handle) {}
};
}

std::string LoadTelemetryEndpoint(const std::filesystem::path& path) {
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.starts_with("endpoint ")) continue;
        std::string endpoint = line.substr(9);
        if (!endpoint.empty() && endpoint.back() == '\r')
            endpoint.pop_back();
        if (endpoint.starts_with("https://") &&
            endpoint.find_first_of(" \t\r\n") == std::string::npos &&
            endpoint.ends_with("/v1/events"))
            return endpoint;
    }
    return {};
}

bool SendTelemetryBatch(std::string_view endpoint, std::string_view body) {
    if (!endpoint.starts_with("https://") || body.size() > 65536) return false;
    const std::wstring url(endpoint.begin(), endpoint.end());
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0,
            &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS)
        return false;
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength)
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    InternetHandle session(WinHttpOpen(L"BiggerFISTs Play Data/1",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.value) return false;
    WinHttpSetTimeouts(session.value, 2000, 2000, 2000, 2000);
    InternetHandle connection(WinHttpConnect(session.value, host.c_str(),
        parts.nPort, 0));
    if (!connection.value) return false;
    InternetHandle request(WinHttpOpenRequest(connection.value, L"POST",
        path.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!request.value) return false;
    DWORD disableRedirects = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE,
        &disableRedirects, sizeof(disableRedirects));
    const wchar_t* headers = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request.value, headers, static_cast<DWORD>(-1),
            const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
            static_cast<DWORD>(body.size()), 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) return false;
    DWORD status = 0;
    DWORD size = sizeof(status);
    return WinHttpQueryHeaders(request.value,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
        WINHTTP_NO_HEADER_INDEX) && status >= 200 && status < 300;
}
