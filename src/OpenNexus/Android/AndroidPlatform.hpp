#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

enum class InputDeviceKind {
    KeyboardMouse,
    Xbox,
    PlayStation,
    Switch,
    Touch
};

struct InputRemapProfile {
    InputDeviceKind activeDevice = InputDeviceKind::KeyboardMouse;
    std::unordered_map<std::string, std::string> bindings;

    static const char* DeviceName(InputDeviceKind d);
    static std::string PromptLabelForAction(InputDeviceKind device, const std::string& action);

    bool SaveToFile(const std::filesystem::path& path) const;
    bool LoadFromFile(const std::filesystem::path& path);
};

struct TouchButtonRect {
    std::string action;
    float normX = 0.5f;
    float normY = 0.5f;
    float scale = 1.0f;
    float opacity = 0.7f;
};

struct TouchLayoutConfig {
    bool enabled = true;
    bool gamepadConnected = false;
    std::vector<TouchButtonRect> buttons;

    TouchLayoutConfig();

    // Auto-hides touch controls whenever a Bluetooth/USB gamepad is connected.
    bool ShouldRenderTouchControls() const { return enabled && !gamepadConnected; }

    std::string ToJsonString() const;
    static bool FromJsonString(const std::string& text, TouchLayoutConfig& out, std::string& outError);
};

struct AndroidStorageOptions {
    bool compressBaseForMobile = true;
    bool deleteSourceArchivesAfterVerify = false;

    static bool SafeDeleteSourceAfterVerify(
        const std::filesystem::path& baseDir,
        const std::filesystem::path& sourceArchivePath,
        std::string& outError);
};

} // namespace opennexus
