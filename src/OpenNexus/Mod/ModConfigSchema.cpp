#include "Mod/ModConfigSchema.hpp"

#include <algorithm>
#include <fstream>

namespace opennexus {

bool ModConfigSchema::Parse(const std::string& jsonText, ModConfigSchema& out, std::vector<std::string>& outErrors) {
    out = {};
    outErrors.clear();
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonText);
    } catch (const std::exception& e) {
        outErrors.push_back(std::string("Invalid JSON: ") + e.what());
        return false;
    }
    if (!j.is_object() || !j.contains("settings") || !j["settings"].is_array()) {
        outErrors.push_back("config_schema.json must contain a 'settings' array.");
        return false;
    }
    for (std::size_t i = 0; i < j["settings"].size(); ++i) {
        const auto& s = j["settings"][i];
        if (!s.is_object() || !s.contains("key") || !s.contains("label") ||
            !s.contains("type") || !s.contains("default")) {
            outErrors.push_back("settings[" + std::to_string(i) + "] missing key/label/type/default.");
            continue;
        }
        ConfigFieldSchema f;
        f.key = s["key"].get<std::string>();
        f.label = s["label"].get<std::string>();
        f.description = s.value("description", "");
        f.category = s.value("category", "General");
        f.defaultValue = s["default"];
        const std::string t = s["type"].get<std::string>();
        if (t == "boolean") f.type = ConfigFieldType::Boolean;
        else if (t == "integer") f.type = ConfigFieldType::Integer;
        else if (t == "number") f.type = ConfigFieldType::Number;
        else if (t == "string") f.type = ConfigFieldType::String;
        else if (t == "enum") f.type = ConfigFieldType::Enum;
        else {
            outErrors.push_back("settings[" + f.key + "] has invalid type '" + t + "'.");
            continue;
        }
        if (s.contains("min") && s["min"].is_number()) { f.hasMin = true; f.minValue = s["min"].get<double>(); }
        if (s.contains("max") && s["max"].is_number()) { f.hasMax = true; f.maxValue = s["max"].get<double>(); }
        if (s.contains("step") && s["step"].is_number()) { f.step = s["step"].get<double>(); }
        if (s.contains("options") && s["options"].is_array()) {
            for (const auto& o : s["options"]) if (o.is_string()) f.options.push_back(o.get<std::string>());
        }
        if (f.type == ConfigFieldType::Enum && f.options.empty()) {
            outErrors.push_back("settings[" + f.key + "] enum requires non-empty 'options'.");
            continue;
        }
        out.fields.push_back(std::move(f));
    }
    return outErrors.empty();
}

nlohmann::ordered_json ModConfigSchema::BuildDefaults() const {
    nlohmann::ordered_json j = nlohmann::ordered_json::object();
    for (const auto& f : fields) j[f.key] = f.defaultValue;
    return j;
}

bool ModConfigSchema::ValidateValues(const nlohmann::json& values, std::vector<std::string>& outErrors) const {
    outErrors.clear();
    if (!values.is_object()) {
        outErrors.push_back("Config values must be a JSON object.");
        return false;
    }
    for (const auto& f : fields) {
        if (!values.contains(f.key)) continue;
        const auto& v = values[f.key];
        switch (f.type) {
        case ConfigFieldType::Boolean:
            if (!v.is_boolean()) outErrors.push_back(f.key + ": expected boolean");
            break;
        case ConfigFieldType::Integer:
            if (!v.is_number_integer()) outErrors.push_back(f.key + ": expected integer");
            else {
                double d = v.get<double>();
                if (f.hasMin && d < f.minValue) outErrors.push_back(f.key + ": below minimum");
                if (f.hasMax && d > f.maxValue) outErrors.push_back(f.key + ": above maximum");
            }
            break;
        case ConfigFieldType::Number:
            if (!v.is_number()) outErrors.push_back(f.key + ": expected number");
            else {
                double d = v.get<double>();
                if (f.hasMin && d < f.minValue) outErrors.push_back(f.key + ": below minimum");
                if (f.hasMax && d > f.maxValue) outErrors.push_back(f.key + ": above maximum");
            }
            break;
        case ConfigFieldType::String:
            if (!v.is_string()) outErrors.push_back(f.key + ": expected string");
            break;
        case ConfigFieldType::Enum:
            if (!v.is_string() || std::find(f.options.begin(), f.options.end(), v.get<std::string>()) == f.options.end()) {
                outErrors.push_back(f.key + ": value not in allowed options");
            }
            break;
        }
    }
    return outErrors.empty();
}

bool ModConfigSchema::LoadUserValues(
    const std::filesystem::path& configDir,
    const std::string& modId,
    nlohmann::ordered_json& outValues) {
    outValues = nlohmann::ordered_json::object();
    std::ifstream ifs(configDir / "mod_configs" / (modId + ".json"), std::ios::binary);
    if (!ifs.is_open()) return false;
    try {
        ifs >> outValues;
        return outValues.is_object();
    } catch (...) {
        outValues = nlohmann::ordered_json::object();
        return false;
    }
}

bool ModConfigSchema::SaveUserValues(
    const std::filesystem::path& configDir,
    const std::string& modId,
    const nlohmann::ordered_json& values) {
    std::error_code ec;
    const auto dir = configDir / "mod_configs";
    std::filesystem::create_directories(dir, ec);
    std::ofstream ofs(dir / (modId + ".json"), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << values.dump(2) << "\n";
    return true;
}

} // namespace opennexus
