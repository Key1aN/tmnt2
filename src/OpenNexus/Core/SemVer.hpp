#pragma once

#include <string>

namespace opennexus {

inline constexpr const char* kEngineApiVersion = "1.0.0";
inline constexpr const char* kEngineVersion = "0.1.0";

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    std::string prerelease;

    static bool Parse(const std::string& text, SemVer& out);
    static int Compare(const SemVer& a, const SemVer& b);
    static bool SatisfiesRange(const SemVer& version, const std::string& range);

    std::string ToString() const;
};

} // namespace opennexus
