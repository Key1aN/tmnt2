#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct ValidationIssue {
    std::string file;
    int line = 0;
    std::string code;
    std::string message;
    std::string suggestedFix;
};

struct ValidationReport {
    bool ok = false;
    std::string modId;
    double durationMs = 0.0;
    std::vector<ValidationIssue> errors;
    std::vector<ValidationIssue> warnings;

    std::string ToJsonString(int indent = 2) const;
};

class ModValidator {
public:
    static ValidationReport Validate(
        const std::filesystem::path& modPath,
        const std::filesystem::path& modkitDir = {},
        bool strictRetailCheck = true);
};

} // namespace opennexus
