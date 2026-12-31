#include "Browser/UriHandler.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace opennexus {

namespace {

std::string UrlDecode(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '+') {
            out.push_back(' ');
        } else if (in[i] == '%' && i + 2 < in.size()) {
            try {
                out.push_back(static_cast<char>(std::stoi(in.substr(i + 1, 2), nullptr, 16)));
                i += 2;
            } catch (...) {
                out.push_back(in[i]);
            }
        } else {
            out.push_back(in[i]);
        }
    }
    return out;
}

} // namespace

OpenNexusUri UriHandler::Parse(const std::string& uri) {
    OpenNexusUri out;
    constexpr const char* kScheme = "opennexus://";
    if (uri.rfind(kScheme, 0) != 0) return out;

    std::string rest = uri.substr(12);
    auto qpos = rest.find('?');
    out.action = (qpos == std::string::npos) ? rest : rest.substr(0, qpos);
    while (!out.action.empty() && out.action.back() == '/') out.action.pop_back();
    if (out.action != "install" && out.action != "open") return out;

    if (qpos != std::string::npos) {
        std::istringstream iss(rest.substr(qpos + 1));
        std::string pair;
        while (std::getline(iss, pair, '&')) {
            auto eq = pair.find('=');
            if (eq == std::string::npos) continue;
            std::string k = pair.substr(0, eq);
            std::string v = UrlDecode(pair.substr(eq + 1));
            if (k == "url") out.url = v;
            else if (k == "id" || k == "mod") out.id = v;
            else if (k == "sha256") out.sha256 = v;
            else if (k == "source") out.source = v;
        }
    }

    out.valid = (out.action == "install" ? !out.url.empty() : !out.id.empty());
    return out;
}

bool UriHandler::RegisterDesktopHandler(const std::string&, std::string& outError) {
    // Registration is intentionally opt-in from Launcher UI so unit tests never mutate host registry.
    outError = "Desktop URI handler registration is opt-in via the Launcher settings.";
    return true;
}

} // namespace opennexus
