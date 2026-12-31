#include "Browser/HttpClient.hpp"

#include <fstream>
#include <sstream>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace opennexus {

std::string HttpClient::FileUrlToPath(const std::string& url) {
    if (url.rfind("file:///", 0) == 0) {
        std::string rest = url.substr(8);
#if !defined(_WIN32)
        if (!rest.empty() && rest[0] != '/') rest.insert(rest.begin(), '/');
#endif
        std::string decoded;
        for (std::size_t i = 0; i < rest.size(); ++i) {
            if (rest[i] == '%' && i + 2 < rest.size()) {
                try {
                    int val = std::stoi(rest.substr(i + 1, 2), nullptr, 16);
                    decoded.push_back(static_cast<char>(val));
                    i += 2;
                    continue;
                } catch (...) {}
            }
            decoded.push_back(rest[i]);
        }
        return decoded;
    }
    if (url.rfind("file://", 0) == 0) {
        return url.substr(7);
    }
    return url;
}

HttpResponse HttpClient::Get(const std::string& url, const HttpTransportFn& mockOverride) {
    if (mockOverride) return mockOverride(url);

    HttpResponse resp;
    if (url.rfind("file://", 0) == 0) {
        std::filesystem::path p = FileUrlToPath(url);
        std::ifstream ifs(p, std::ios::binary | std::ios::ate);
        if (!ifs.is_open()) {
            resp.error = "Local file not found: " + p.string();
            return resp;
        }
        auto sz = ifs.tellg();
        resp.body.resize(sz > 0 ? static_cast<std::size_t>(sz) : 0);
        ifs.seekg(0, std::ios::beg);
        if (!resp.body.empty()) {
            ifs.read(reinterpret_cast<char*>(resp.body.data()), static_cast<std::streamsize>(resp.body.size()));
        }
        resp.ok = true;
        resp.statusCode = 200;
        return resp;
    }

#if defined(_WIN32)
    int wlen = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, nullptr, 0);
    std::wstring wurl(static_cast<std::size_t>(wlen > 0 ? wlen - 1 : 0), L'\0');
    if (wlen > 1) MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, wurl.data(), wlen);

    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{};
    wchar_t path[2048]{};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;

    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) {
        resp.error = "Invalid URL.";
        return resp;
    }

    HINTERNET hSession = WinHttpOpen(L"OpenNexus/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!hSession) { resp.error = "WinHttpOpen failed."; return resp; }
    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); resp.error = "WinHttpConnect failed."; return resp; }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        resp.error = "WinHttpOpenRequest failed.";
        return resp;
    }

    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD status = 0, ssz = sizeof(status);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
        resp.statusCode = static_cast<int>(status);
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
            std::size_t off = resp.body.size();
            resp.body.resize(off + avail);
            DWORD read = 0;
            WinHttpReadData(hRequest, resp.body.data() + off, avail, &read);
            resp.body.resize(off + read);
        }
        resp.ok = (resp.statusCode >= 200 && resp.statusCode < 300);
    } else {
        resp.error = "HTTP request failed.";
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return resp;
#elif defined(__linux__) && !defined(__ANDROID__)
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        resp.error = "pipe() failed.";
        return resp;
    }
    pid_t pid = fork();
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        char* const args[] = {
            const_cast<char*>("curl"),
            const_cast<char*>("-fsSL"),
            const_cast<char*>("--max-time"),
            const_cast<char*>("15"),
            const_cast<char*>(url.c_str()),
            nullptr
        };
        execvp("curl", args);
        _exit(127);
    }
    close(pipefd[1]);
    char buf[4096];
    ssize_t n = 0;
    while ((n = read(pipefd[0], buf, sizeof(buf))) > 0) {
        resp.body.insert(resp.body.end(), reinterpret_cast<uint8_t*>(buf), reinterpret_cast<uint8_t*>(buf) + n);
    }
    close(pipefd[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
        resp.ok = true;
        resp.statusCode = 200;
    } else {
        resp.error = "curl fetch failed.";
    }
    return resp;
#else
    resp.error = "Offline: HTTP transport unavailable on this platform build.";
    return resp;
#endif
}

bool HttpClient::DownloadToFile(
    const std::string& url,
    const std::filesystem::path& outPath,
    std::string& outError,
    const HttpTransportFn& mockOverride) {
    auto r = Get(url, mockOverride);
    if (!r.ok) {
        outError = r.error.empty() ? ("HTTP " + std::to_string(r.statusCode)) : r.error;
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(outPath.parent_path(), ec);
    std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing download to: " + outPath.string();
        return false;
    }
    if (!r.body.empty()) {
        ofs.write(reinterpret_cast<const char*>(r.body.data()), static_cast<std::streamsize>(r.body.size()));
    }
    return true;
}

} // namespace opennexus
