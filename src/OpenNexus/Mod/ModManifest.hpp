#pragma once

#include <string>
#include <vector>

namespace opennexus {

struct ModDependency {
    std::string id;
    std::string versionRange;
    bool optional = false;
};

struct ModSupersededBy {
    bool isSet = false;
    std::string engineVersion;
    std::string coreModule;
};

struct ModManifest {
    std::string id;
    std::string name;
    std::string version;
    std::string author = "Unknown";
    std::string summary;
    std::string description;
    std::string category = "other";
    std::vector<std::string> tags;

    // Rich mod card fields (Section 6.1)
    std::string icon;
    std::string banner;
    std::vector<std::string> screenshots;
    std::string homepage;
    std::string changelog;

    std::string engineApi;
    std::string updateUrl;
    std::string configSchema;

    std::vector<ModDependency> dependencies;
    std::vector<std::string> conflicts;
    std::vector<std::string> supersedes;
    ModSupersededBy supersededBy;

    // Transparent AI-Assisted flagging & disclosure (Sections 6.1 & 9.2)
    bool aiAssisted = false;
    std::string aiDisclosure;

    static bool Parse(const std::string& jsonText, ModManifest& out, std::vector<std::string>& outErrors);
    std::string ToJsonString(int indent = 2) const;
};

} // namespace opennexus
