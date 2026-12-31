#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

enum class AiClientKind {
    Antigravity,
    Claude,
    ChatGPTCodex,
    Gemini,
    CursorWindsurfVSCode,
    GenericMcp
};

enum class StarterPromptGoal {
    CustomMove,
    Difficulty,
    TextureModel,
    BossAi,
    CustomStage,
    CustomIdea
};

class AiClientConfigurator {
public:
    static const char* ClientDisplayName(AiClientKind kind);
    static const char* GoalDisplayName(StarterPromptGoal goal);

    static std::string BuildMcpJsonSnippet(
        AiClientKind kind,
        const std::filesystem::path& mcpExecutable,
        const std::filesystem::path& dataRoot,
        int httpPort = 39471);

    static std::string BuildSetupInstructions(
        AiClientKind kind,
        const std::filesystem::path& mcpExecutable,
        const std::filesystem::path& dataRoot,
        const std::filesystem::path& modkitDir);

    static bool AutoConfigure(
        AiClientKind kind,
        const std::filesystem::path& configFilePath,
        const std::filesystem::path& mcpExecutable,
        const std::filesystem::path& dataRoot,
        std::filesystem::path& outBackupPath,
        std::string& outError);

    static bool Disconnect(
        const std::filesystem::path& configFilePath,
        std::string& outError);

    static std::string BuildStarterPrompt(
        StarterPromptGoal goal,
        const std::filesystem::path& modkitDir,
        const std::string& customIdea = "");
};

} // namespace opennexus
