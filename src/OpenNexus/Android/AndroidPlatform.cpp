#include "Android/AndroidPlatform.hpp"

#include "Assets/RetailUsaInstaller.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

namespace opennexus {

const char* InputRemapProfile::DeviceName(InputDeviceKind d) {
    switch (d) {
    case InputDeviceKind::KeyboardMouse: return "Keyboard & Mouse";
    case InputDeviceKind::Xbox:          return "Xbox";
    case InputDeviceKind::PlayStation:   return "PlayStation";
    case InputDeviceKind::Switch:        return "Switch";
    case InputDeviceKind::Touch:         return "Touch";
    }
    return "Unknown";
}

std::string InputRemapProfile::PromptLabelForAction(InputDeviceKind device, const std::string& action) {
    if (action == "jump") {
        switch (device) {
        case InputDeviceKind::KeyboardMouse: return "Space";
        case InputDeviceKind::Xbox:          return "A";
        case InputDeviceKind::PlayStation:   return "Cross";
        case InputDeviceKind::Switch:        return "B";
        case InputDeviceKind::Touch:         return "Jump";
        }
    } else if (action == "attack") {
        switch (device) {
        case InputDeviceKind::KeyboardMouse: return "LMB";
        case InputDeviceKind::Xbox:          return "X";
        case InputDeviceKind::PlayStation:   return "Square";
        case InputDeviceKind::Switch:        return "Y";
        case InputDeviceKind::Touch:         return "Atk";
        }
    }
    return action;
}

bool InputRemapProfile::SaveToFile(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    nlohmann::ordered_json b = nlohmann::ordered_json::object();
    for (const auto& [k, v] : bindings) b[k] = v;
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << nlohmann::ordered_json{
        {"schema_version", 1},
        {"device", static_cast<int>(activeDevice)},
        {"bindings", b}
    }.dump(2) + "\n";
    return true;
}

bool InputRemapProfile::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    try {
        nlohmann::json j;
        ifs >> j;
        activeDevice = static_cast<InputDeviceKind>(j.value("device", 0));
        bindings.clear();
        if (j.contains("bindings") && j["bindings"].is_object()) {
            for (auto it = j["bindings"].begin(); it != j["bindings"].end(); ++it) {
                if (it.value().is_string()) bindings[it.key()] = it.value().get<std::string>();
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

TouchLayoutConfig::TouchLayoutConfig() {
    buttons = {
        {"move_stick", 0.16f, 0.72f, 1.0f, 0.65f},
        {"attack",     0.78f, 0.72f, 1.0f, 0.75f},
        {"jump",       0.89f, 0.62f, 1.0f, 0.75f},
        {"special",    0.84f, 0.46f, 0.9f, 0.70f}
    };
}

std::string TouchLayoutConfig::ToJsonString() const {
    nlohmann::ordered_json arr = nlohmann::ordered_json::array();
    for (const auto& b : buttons) {
        arr.push_back({{"action", b.action}, {"x", b.normX}, {"y", b.normY}, {"scale", b.scale}, {"opacity", b.opacity}});
    }
    return nlohmann::ordered_json{
        {"schema_version", 1},
        {"enabled", enabled},
        {"buttons", arr}
    }.dump(2) + "\n";
}

bool TouchLayoutConfig::FromJsonString(const std::string& text, TouchLayoutConfig& out, std::string& outError) {
    out = {};
    try {
        auto j = nlohmann::json::parse(text);
        out.enabled = j.value("enabled", true);
        out.buttons.clear();
        if (j.contains("buttons") && j["buttons"].is_array()) {
            for (const auto& b : j["buttons"]) {
                out.buttons.push_back({
                    b.value("action", "btn"),
                    b.value("x", 0.5f),
                    b.value("y", 0.5f),
                    b.value("scale", 1.0f),
                    b.value("opacity", 0.7f)
                });
            }
        }
        return true;
    } catch (const std::exception& e) {
        outError = e.what();
        return false;
    }
}

bool AndroidStorageOptions::SafeDeleteSourceAfterVerify(
    const std::filesystem::path& baseDir,
    const std::filesystem::path& sourceArchivePath,
    std::string& outError) {
    auto vr = RetailUsaInstaller::VerifyBase(baseDir);
    if (!vr.ok) {
        outError = "Refusing to delete source archive: base verification failed.";
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(sourceArchivePath, ec)) return true;
    if (!std::filesystem::remove(sourceArchivePath, ec)) {
        outError = "Failed deleting source archive: " + ec.message();
        return false;
    }
    return true;
}

} // namespace opennexus
