#include "Modkit/AiClientConfigurator.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

namespace opennexus {

const char* AiClientConfigurator::ClientDisplayName(AiClientKind kind) {
    switch (kind) {
    case AiClientKind::Antigravity:          return "Antigravity";
    case AiClientKind::Claude:               return "Claude (Desktop / Code CLI)";
    case AiClientKind::ChatGPTCodex:         return "ChatGPT & Codex";
    case AiClientKind::Gemini:               return "Gemini (CLI / Web)";
    case AiClientKind::CursorWindsurfVSCode: return "Cursor / Windsurf / VS Code";
    case AiClientKind::GenericMcp:           return "Any Other AI (Generic MCP)";
    }
    return "Generic MCP";
}

const char* AiClientConfigurator::GoalDisplayName(StarterPromptGoal goal) {
    switch (goal) {
    case StarterPromptGoal::CustomMove:   return "Custom Move";
    case StarterPromptGoal::Difficulty:   return "Difficulty";
    case StarterPromptGoal::TextureModel: return "Texture / Model";
    case StarterPromptGoal::BossAi:       return "Boss AI";
    case StarterPromptGoal::CustomStage:  return "Custom Stage";
    case StarterPromptGoal::CustomIdea:   return "Custom Idea";
    }
    return "Custom Idea";
}

std::string AiClientConfigurator::BuildMcpJsonSnippet(
    AiClientKind,
    const std::filesystem::path& mcpExecutable,
    const std::filesystem::path& dataRoot,
    int httpPort) {
    nlohmann::ordered_json j = {
        {"mcpServers", {
            {"opennexus", {
                {"command", mcpExecutable.string()},
                {"args", nlohmann::ordered_json::array({"--root", dataRoot.string(), "--http-url", "http://127.0.0.1:" + std::to_string(httpPort) + "/mcp"})}
            }}
        }}
    };
    return j.dump(2) + "\n";
}

std::string AiClientConfigurator::BuildSetupInstructions(
    AiClientKind kind,
    const std::filesystem::path& mcpExecutable,
    const std::filesystem::path& dataRoot,
    const std::filesystem::path& modkitDir) {
    std::ostringstream oss;
    switch (kind) {
    case AiClientKind::Antigravity:
        oss << "1. Open Antigravity MCP settings and add the 'opennexus' server below.\n"
            << "2. Open workspace: " << modkitDir.string() << "\n"
            << "3. Call opennexus_ping to verify the connection.";
        break;
    case AiClientKind::Claude:
        oss << "Claude Desktop: Use 'Auto-Configure for Me' or paste JSON into claude_desktop_config.json.\n"
            << "Claude Code CLI:\n"
            << "  claude mcp add opennexus -- \"" << mcpExecutable.string() << "\" --root \"" << dataRoot.string() << "\"";
        break;
    case AiClientKind::ChatGPTCodex:
        oss << "Codex CLI / Desktop: Register the opennexus MCP stdio server below.\n"
            << "Browser ChatGPT: Click 'Export AI Context Pack' and drop the generated .md file into chat.";
        break;
    case AiClientKind::Gemini:
        oss << "Gemini CLI: Add the 'opennexus' entry below to ~/.gemini/settings.json.\n"
            << "Browser Gemini: Click 'Export AI Context Pack' and attach the generated .md file.";
        break;
    case AiClientKind::CursorWindsurfVSCode:
        oss << "Add the 'opennexus' server to .cursor/mcp.json, .codeium/windsurf/mcp_config.json, or .vscode/mcp.json.\n"
            << "Open " << modkitDir.string() << " for onx_api.d.luau autocomplete.";
        break;
    case AiClientKind::GenericMcp:
        oss << "Works with Ollama, LM Studio, Cline, OpenCode, or any stdio/HTTP MCP client.\n"
            << "Point your client to AGENTS.md inside: " << modkitDir.string();
        break;
    }
    return oss.str();
}

bool AiClientConfigurator::AutoConfigure(
    AiClientKind,
    const std::filesystem::path& configFilePath,
    const std::filesystem::path& mcpExecutable,
    const std::filesystem::path& dataRoot,
    std::filesystem::path& outBackupPath,
    std::string& outError) {
    std::error_code ec;
    nlohmann::ordered_json root = nlohmann::ordered_json::object();

    if (std::filesystem::exists(configFilePath, ec)) {
        outBackupPath = configFilePath;
        outBackupPath += ".opennexus.bak";
        std::filesystem::copy_file(configFilePath, outBackupPath,
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            outError = "Failed creating backup: " + ec.message();
            return false;
        }
        std::ifstream ifs(configFilePath, std::ios::binary);
        if (ifs.is_open()) {
            try {
                ifs >> root;
            } catch (const std::exception& e) {
                outError = std::string("Existing config is not valid JSON (backup preserved): ") + e.what();
                return false;
            }
        }
    } else {
        std::filesystem::create_directories(configFilePath.parent_path(), ec);
    }

    if (!root.is_object()) root = nlohmann::ordered_json::object();
    if (!root.contains("mcpServers") || !root["mcpServers"].is_object()) {
        root["mcpServers"] = nlohmann::ordered_json::object();
    }
    root["mcpServers"]["opennexus"] = {
        {"command", mcpExecutable.string()},
        {"args", nlohmann::ordered_json::array({"--root", dataRoot.string()})}
    };

    std::ofstream ofs(configFilePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing config file: " + configFilePath.string();
        return false;
    }
    ofs << root.dump(2) << "\n";
    return true;
}

bool AiClientConfigurator::Disconnect(
    const std::filesystem::path& configFilePath,
    std::string& outError) {
    std::error_code ec;
    if (!std::filesystem::exists(configFilePath, ec)) return true;

    nlohmann::ordered_json root;
    {
        std::ifstream ifs(configFilePath, std::ios::binary);
        if (!ifs.is_open()) {
            outError = "Failed reading config file.";
            return false;
        }
        try {
            ifs >> root;
        } catch (const std::exception& e) {
            outError = std::string("Invalid JSON: ") + e.what();
            return false;
        }
    }
    if (root.is_object() && root.contains("mcpServers") && root["mcpServers"].is_object()) {
        root["mcpServers"].erase("opennexus");
    }
    std::ofstream ofs(configFilePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing config file.";
        return false;
    }
    ofs << root.dump(2) << "\n";
    return true;
}

std::string AiClientConfigurator::BuildStarterPrompt(
    StarterPromptGoal goal,
    const std::filesystem::path& modkitDir,
    const std::string& customIdea) {
    std::string task;
    switch (goal) {
    case StarterPromptGoal::CustomMove:   task = "Create a custom move hitbox & Luau script mod"; break;
    case StarterPromptGoal::Difficulty:   task = "Create a custom difficulty mod with config_schema.json"; break;
    case StarterPromptGoal::TextureModel: task = "Create a texture/model override mod template"; break;
    case StarterPromptGoal::BossAi:       task = "Create a custom boss enemy and sandboxed Luau AI mod"; break;
    case StarterPromptGoal::CustomStage:  task = "Create a custom Creative Sandbox arena level mod"; break;
    case StarterPromptGoal::CustomIdea:   task = customIdea.empty() ? "Create a new OpenNexus mod" : customIdea; break;
    }
    return "Read " + (modkitDir / "AGENTS.md").string() + " and " + (modkitDir / "onx_api.d.luau").string() +
           ". " + task + ". Set \"ai_assisted\": true and \"ai_disclosure\" in mod.json, "
           "never copy retail files from base/, and validate with opennexus-check --json.";
}

} // namespace opennexus
