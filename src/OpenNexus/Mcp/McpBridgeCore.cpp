#include "Mcp/McpBridgeCore.hpp"

#include "Core/SemVer.hpp"
#include "Modkit/AiContextPack.hpp"
#include "Modkit/ModValidator.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <fstream>
#include <sstream>

namespace opennexus {

namespace {

int64_t NowEpochMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

nlohmann::ordered_json MakeError(const nlohmann::json& id, int code, const std::string& msg) {
    return {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"error", {{"code", code}, {"message", msg}}}
    };
}

nlohmann::ordered_json MakeToolText(const nlohmann::json& id, const std::string& text, bool isError = false) {
    return {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"result", {
            {"content", nlohmann::ordered_json::array({{{"type", "text"}, {"text", text}}})},
            {"isError", isError}
        }}
    };
}

} // namespace

McpBridgeCore::McpBridgeCore(std::filesystem::path modsDir, std::filesystem::path modkitDir)
    : m_modsDir(std::move(modsDir)), m_modkitDir(std::move(modkitDir)) {}

void McpBridgeCore::SetCallbacks(McpBridgeCallbacks cb) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_cb = std::move(cb);
}

bool McpBridgeCore::IsPathInsideAllowed(const std::filesystem::path& candidate, const std::filesystem::path& root) const {
    std::error_code ec;
    auto cAbs = std::filesystem::weakly_canonical(candidate, ec);
    if (ec) return false;
    auto rAbs = std::filesystem::weakly_canonical(root, ec);
    if (ec) return false;
    auto cIt = cAbs.begin(), rIt = rAbs.begin();
    for (; rIt != rAbs.end(); ++rIt, ++cIt) {
        if (cIt == cAbs.end() || *cIt != *rIt) return false;
    }
    return true;
}

std::string McpBridgeCore::HandleJsonRpc(const std::string& requestJson) {
    nlohmann::json req;
    try {
        req = nlohmann::json::parse(requestJson);
    } catch (const std::exception& e) {
        return MakeError(nullptr, -32700, std::string("Parse error: ") + e.what()).dump();
    }

    const nlohmann::json id = req.contains("id") ? req["id"] : nlohmann::json(nullptr);
    const std::string method = req.value("method", "");

    if (method == "notifications/initialized") {
        return "";
    }
    if (method == "initialize") {
        m_lastPingMs = NowEpochMs();
        return nlohmann::ordered_json{
            {"jsonrpc", "2.0"},
            {"id", id},
            {"result", {
                {"protocolVersion", "2024-11-05"},
                {"serverInfo", {{"name", "opennexus-mcp"}, {"version", kEngineVersion}}},
                {"capabilities", {
                    {"tools", nlohmann::ordered_json::object()},
                    {"resources", nlohmann::ordered_json::object()}
                }}
            }}
        }.dump();
    }
    if (method == "ping") {
        m_lastPingMs = NowEpochMs();
        return nlohmann::ordered_json{{"jsonrpc", "2.0"}, {"id", id}, {"result", nlohmann::ordered_json::object()}}.dump();
    }
    if (method == "resources/list") {
        return nlohmann::ordered_json{
            {"jsonrpc", "2.0"},
            {"id", id},
            {"result", {
                {"resources", nlohmann::ordered_json::array({
                    {{"uri", "opennexus://modkit/AGENTS.md"}, {"name", "AGENTS.md"}, {"mimeType", "text/markdown"}},
                    {{"uri", "opennexus://modkit/onx_api.d.luau"}, {"name", "onx_api.d.luau"}, {"mimeType", "text/plain"}}
                })}
            }}
        }.dump();
    }
    if (method == "resources/read") {
        const std::string uri = req.value("params", nlohmann::json::object()).value("uri", "");
        std::filesystem::path target;
        if (uri == "opennexus://modkit/AGENTS.md") target = m_modkitDir / "AGENTS.md";
        else if (uri == "opennexus://modkit/onx_api.d.luau") target = m_modkitDir / "onx_api.d.luau";
        else return MakeError(id, -32602, "Unknown resource URI: " + uri).dump();
        std::ifstream ifs(target, std::ios::binary);
        std::ostringstream oss;
        if (ifs.is_open()) oss << ifs.rdbuf();
        return nlohmann::ordered_json{
            {"jsonrpc", "2.0"},
            {"id", id},
            {"result", {
                {"contents", nlohmann::ordered_json::array({{{"uri", uri}, {"mimeType", "text/plain"}, {"text", oss.str()}}})}
            }}
        }.dump();
    }
    if (method == "tools/list") {
        nlohmann::ordered_json tools = nlohmann::ordered_json::array({
            {{"name", "opennexus_ping"}, {"description", "Verify localhost MCP connection to OpenNexus."},
             {"inputSchema", {{"type", "object"}, {"properties", nlohmann::ordered_json::object()}}}},
            {{"name", "opennexus_list_catalog"}, {"description", "Read a local modkit catalog (stages, characters, enemies, surface_tags, gimmicks)."},
             {"inputSchema", {{"type", "object"}, {"properties", {{"name", {{"type", "string"}}}}}, {"required", {"name"}}}}},
            {{"name", "opennexus_validate_mod"}, {"description", "Validate a mod folder or .onx bundle inside mods/ or modkit/templates/."},
             {"inputSchema", {{"type", "object"}, {"properties", {{"path", {{"type", "string"}}}}}, {"required", {"path"}}}}},
            {{"name", "opennexus_scaffold_mod"}, {"description", "Create a new minimal AI-assisted mod scaffold inside mods/."},
             {"inputSchema", {{"type", "object"}, {"properties", {{"mod_id", {{"type", "string"}}}, {"name", {{"type", "string"}}}, {"ai_disclosure", {{"type", "string"}}}}}, {"required", {"mod_id", "name"}}}}},
            {{"name", "opennexus_hot_reload"}, {"description", "Trigger live mod hot-reload in the running OpenNexus studio."},
             {"inputSchema", {{"type", "object"}, {"properties", nlohmann::ordered_json::object()}}}},
            {{"name", "opennexus_read_console"}, {"description", "Read recent developer console lines."},
             {"inputSchema", {{"type", "object"}, {"properties", nlohmann::ordered_json::object()}}}},
            {{"name", "opennexus_exec_console"}, {"description", "Execute a developer console command or Luau REPL snippet."},
             {"inputSchema", {{"type", "object"}, {"properties", {{"command", {{"type", "string"}}}}}, {"required", {"command"}}}}},
            {{"name", "opennexus_export_context_pack"}, {"description", "Export a task-focused AI Context Pack Markdown file."},
             {"inputSchema", {{"type", "object"}, {"properties", {{"topic", {{"type", "string"}}}}}}}}
        });
        return nlohmann::ordered_json{{"jsonrpc", "2.0"}, {"id", id}, {"result", {{"tools", tools}}}}.dump();
    }
    if (method == "tools/call") {
        const auto params = req.value("params", nlohmann::json::object());
        const std::string toolName = params.value("name", "");
        const auto args = params.value("arguments", nlohmann::json::object());

        if (toolName == "opennexus_ping") {
            m_lastPingMs = NowEpochMs();
            nlohmann::ordered_json info = {
                {"ok", true},
                {"engine_version", kEngineVersion},
                {"engine_api", kEngineApiVersion},
                {"ping_ms", m_lastPingMs.load()}
            };
            return MakeToolText(id, info.dump()).dump();
        }
        if (toolName == "opennexus_list_catalog") {
            const std::string name = args.value("name", "stages");
            const auto catPath = m_modkitDir / "catalogs" / (name + ".json");
            if (!IsPathInsideAllowed(catPath, m_modkitDir)) {
                return MakeToolText(id, "Access denied: path escapes modkit/.", true).dump();
            }
            std::ifstream ifs(catPath, std::ios::binary);
            if (!ifs.is_open()) {
                return MakeToolText(id, "Catalog not found: " + name, true).dump();
            }
            std::ostringstream oss;
            oss << ifs.rdbuf();
            return MakeToolText(id, oss.str()).dump();
        }
        if (toolName == "opennexus_validate_mod") {
            const std::filesystem::path relOrAbs = args.value("path", "");
            std::filesystem::path target = relOrAbs.is_absolute() ? relOrAbs : (m_modsDir / relOrAbs);
            if (!IsPathInsideAllowed(target, m_modsDir) && !IsPathInsideAllowed(target, m_modkitDir)) {
                return MakeToolText(id, "Access denied: mod path must be inside mods/ or modkit/.", true).dump();
            }
            auto rep = ModValidator::Validate(target, m_modkitDir, true);
            return MakeToolText(id, rep.ToJsonString(), !rep.ok).dump();
        }
        if (toolName == "opennexus_scaffold_mod") {
            const std::string modId = args.value("mod_id", "");
            const std::string name = args.value("name", modId);
            const std::string disclosure = args.value("ai_disclosure", "Created with AI coding assistant");
            const auto modDir = m_modsDir / modId;
            if (modId.empty() || !IsPathInsideAllowed(modDir, m_modsDir)) {
                return MakeToolText(id, "Access denied or invalid mod_id.", true).dump();
            }
            std::error_code ec;
            std::filesystem::create_directories(modDir / "scripts", ec);
            nlohmann::ordered_json mj = {
                {"id", modId},
                {"name", name},
                {"version", "0.1.0"},
                {"engine_api", "1.x"},
                {"author", "Modder"},
                {"category", "gameplay"},
                {"ai_assisted", true},
                {"ai_disclosure", disclosure}
            };
            std::ofstream ofs(modDir / "mod.json", std::ios::binary | std::ios::trunc);
            ofs << mj.dump(2) << "\n";
            std::ofstream lfs(modDir / "scripts" / "main.luau", std::ios::binary | std::ios::trunc);
            lfs << "--!strict\nonx.log(\"Loaded \" .. onx.mod.id())\n";
            return MakeToolText(id, "Scaffolded mod at " + modDir.string()).dump();
        }
        if (toolName == "opennexus_hot_reload") {
            std::lock_guard<std::mutex> lock(m_mutex);
            bool ok = m_cb.onHotReload ? m_cb.onHotReload() : false;
            return MakeToolText(id, ok ? "Hot-reload succeeded." : "Hot-reload unavailable or failed.", !ok).dump();
        }
        if (toolName == "opennexus_read_console") {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto lines = m_cb.onReadConsole ? m_cb.onReadConsole() : std::vector<std::string>{};
            std::ostringstream oss;
            for (const auto& l : lines) oss << l << "\n";
            return MakeToolText(id, oss.str()).dump();
        }
        if (toolName == "opennexus_exec_console") {
            std::lock_guard<std::mutex> lock(m_mutex);
            const std::string cmd = args.value("command", "");
            std::string out = m_cb.onExecConsole ? m_cb.onExecConsole(cmd) : "Console unavailable.";
            return MakeToolText(id, out).dump();
        }
        if (toolName == "opennexus_export_context_pack") {
            const std::string t = args.value("topic", "custom");
            ContextPackTopic topic = ContextPackTopic::Custom;
            if (t == "character") topic = ContextPackTopic::Character;
            else if (t == "enemy_ai") topic = ContextPackTopic::EnemyAi;
            else if (t == "level") topic = ContextPackTopic::Level;
            else if (t == "shader") topic = ContextPackTopic::Shader;
            else if (t == "texture_model") topic = ContextPackTopic::TextureModel;
            std::filesystem::path outP;
            std::string err;
            if (!AiContextPack::Export(topic, m_modkitDir, outP, err)) {
                return MakeToolText(id, err, true).dump();
            }
            return MakeToolText(id, outP.string()).dump();
        }

        return MakeError(id, -32601, "Unknown tool: " + toolName).dump();
    }

    return MakeError(id, -32601, "Unknown method: " + method).dump();
}

} // namespace opennexus
