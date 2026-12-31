#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

enum class ConfigFieldType {
    Boolean,
    Integer,
    Number,
    String,
    Enum
};

struct ConfigFieldSchema {
    std::string key;
    std::string label;
    std::string description;
    std::string category = "General";
    ConfigFieldType type = ConfigFieldType::Boolean;
    nlohmann::json defaultValue;
    bool hasMin = false;
    bool hasMax = false;
    double minValue = 0.0;
    double maxValue = 0.0;
    double step = 0.1;
    std::vector<std::string> options;
};

class ModConfigSchema {
public:
    std::vector<ConfigFieldSchema> fields;

    static bool Parse(const std::string& jsonText, ModConfigSchema& out, std::vector<std::string>& outErrors);
    nlohmann::ordered_json BuildDefaults() const;
    bool ValidateValues(const nlohmann::json& values, std::vector<std::string>& outErrors) const;

    static bool LoadUserValues(const std::filesystem::path& configDir, const std::string& modId, nlohmann::ordered_json& outValues);
    static bool SaveUserValues(const std::filesystem::path& configDir, const std::string& modId, const nlohmann::ordered_json& values);
};

} // namespace opennexus
