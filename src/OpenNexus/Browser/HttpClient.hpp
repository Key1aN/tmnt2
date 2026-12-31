#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace opennexus {

struct HttpResponse {
    bool ok = false;
    int statusCode = 0;
    std::vector<uint8_t> body;
    std::string error;

    std::string BodyAsString() const {
        return std::string(reinterpret_cast<const char*>(body.data()), body.size());
    }
};

using HttpTransportFn = std::function<HttpResponse(const std::string& url)>;

class HttpClient {
public:
    static HttpResponse Get(const std::string& url, const HttpTransportFn& mockOverride = {});
    static bool DownloadToFile(
        const std::string& url,
        const std::filesystem::path& outPath,
        std::string& outError,
        const HttpTransportFn& mockOverride = {});

    static std::string FileUrlToPath(const std::string& url);
};

} // namespace opennexus
