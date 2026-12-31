#include "Core/SemVer.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace opennexus {

namespace {

std::string Trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

bool ParseUint(const std::string& s, int& out) {
    if (s.empty()) return false;
    int val = 0;
    for (char ch : s) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
        val = val * 10 + (ch - '0');
    }
    out = val;
    return true;
}

std::vector<std::string> Split(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim)) {
        parts.push_back(Trim(item));
    }
    return parts;
}

bool ParsePartial(const std::string& raw, int& major, int& minor, int& patch, int& specified) {
    std::string s = Trim(raw);
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(s.begin());
    auto plus = s.find('+');
    if (plus != std::string::npos) s = s.substr(0, plus);
    auto dash = s.find('-');
    if (dash != std::string::npos) s = s.substr(0, dash);

    auto parts = Split(s, '.');
    if (parts.empty() || parts.size() > 3) return false;

    major = 0;
    minor = 0;
    patch = 0;
    specified = 0;

    if (parts[0] == "x" || parts[0] == "X" || parts[0] == "*") {
        return true;
    }
    if (!ParseUint(parts[0], major)) return false;
    specified = 1;

    if (parts.size() >= 2) {
        if (parts[1] == "x" || parts[1] == "X" || parts[1] == "*") {
            return true;
        }
        if (!ParseUint(parts[1], minor)) return false;
        specified = 2;
    }

    if (parts.size() >= 3) {
        if (parts[2] == "x" || parts[2] == "X" || parts[2] == "*") {
            return true;
        }
        if (!ParseUint(parts[2], patch)) return false;
        specified = 3;
    }
    return true;
}

bool MatchSingleToken(const SemVer& v, const std::string& tokenRaw) {
    std::string t = Trim(tokenRaw);
    if (t.empty() || t == "*" || t == "x" || t == "X") return true;

    if (t.rfind(">=", 0) == 0) {
        SemVer rhs;
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(2), maj, min, pat, spec)) return false;
        rhs = {maj, min, pat, {}};
        return SemVer::Compare(v, rhs) >= 0;
    }
    if (t.rfind("<=", 0) == 0) {
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(2), maj, min, pat, spec)) return false;
        SemVer rhs{maj, min, pat, {}};
        return SemVer::Compare(v, rhs) <= 0;
    }
    if (t[0] == '>') {
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(1), maj, min, pat, spec)) return false;
        SemVer rhs{maj, min, pat, {}};
        return SemVer::Compare(v, rhs) > 0;
    }
    if (t[0] == '<') {
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(1), maj, min, pat, spec)) return false;
        SemVer rhs{maj, min, pat, {}};
        return SemVer::Compare(v, rhs) < 0;
    }
    if (t[0] == '^') {
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(1), maj, min, pat, spec) || spec == 0) return false;
        SemVer low{maj, min, pat, {}};
        SemVer high = low;
        if (maj > 0) {
            high = {maj + 1, 0, 0, {}};
        } else if (min > 0) {
            high = {0, min + 1, 0, {}};
        } else {
            high = {0, 0, pat + 1, {}};
        }
        return SemVer::Compare(v, low) >= 0 && SemVer::Compare(v, high) < 0;
    }
    if (t[0] == '~') {
        int maj, min, pat, spec;
        if (!ParsePartial(t.substr(1), maj, min, pat, spec) || spec == 0) return false;
        SemVer low{maj, min, pat, {}};
        SemVer high = (spec == 1) ? SemVer{maj + 1, 0, 0, {}} : SemVer{maj, min + 1, 0, {}};
        return SemVer::Compare(v, low) >= 0 && SemVer::Compare(v, high) < 0;
    }
    if (t[0] == '=') {
        t = Trim(t.substr(1));
    }

    int maj, min, pat, spec;
    if (!ParsePartial(t, maj, min, pat, spec)) return false;
    if (spec == 0) return true;
    if (spec == 1) return v.major == maj;
    if (spec == 2) return v.major == maj && v.minor == min;
    return v.major == maj && v.minor == min && v.patch == pat;
}

} // namespace

bool SemVer::Parse(const std::string& text, SemVer& out) {
    std::string s = Trim(text);
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(s.begin());

    auto plus = s.find('+');
    if (plus != std::string::npos) s = s.substr(0, plus);

    std::string pre;
    auto dash = s.find('-');
    if (dash != std::string::npos) {
        pre = s.substr(dash + 1);
        s = s.substr(0, dash);
    }

    auto parts = Split(s, '.');
    if (parts.size() != 3) return false;
    int maj = 0, min = 0, pat = 0;
    if (!ParseUint(parts[0], maj) || !ParseUint(parts[1], min) || !ParseUint(parts[2], pat)) {
        return false;
    }
    out = SemVer{maj, min, pat, pre};
    return true;
}

int SemVer::Compare(const SemVer& a, const SemVer& b) {
    if (a.major != b.major) return (a.major < b.major) ? -1 : 1;
    if (a.minor != b.minor) return (a.minor < b.minor) ? -1 : 1;
    if (a.patch != b.patch) return (a.patch < b.patch) ? -1 : 1;
    if (a.prerelease == b.prerelease) return 0;
    if (a.prerelease.empty()) return 1;
    if (b.prerelease.empty()) return -1;
    return (a.prerelease < b.prerelease) ? -1 : 1;
}

bool SemVer::SatisfiesRange(const SemVer& version, const std::string& range) {
    std::string trimmed = Trim(range);
    if (trimmed.empty()) return true;

    // Support simple whitespace-separated AND constraints (e.g. ">=1.0.0 <2.0.0").
    std::stringstream ss(trimmed);
    std::string token;
    bool anyToken = false;
    while (ss >> token) {
        anyToken = true;
        if (!MatchSingleToken(version, token)) {
            return false;
        }
    }
    return anyToken;
}

std::string SemVer::ToString() const {
    std::string s = std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
    if (!prerelease.empty()) s += "-" + prerelease;
    return s;
}

} // namespace opennexus
