#include "Studio/StudioDashboardUi.hpp"

#include "Studio/AssetStudioTools.hpp"

#include <imgui.h>

#include <cstring>

namespace opennexus {

void RenderStudioDashboardUi(StudioSession& session, const std::filesystem::path& modsDir) {
    ImGui::Text("Zero-Relaunch Live Modder Studio & Debug Dashboard");
    ImGui::TextDisabled("Neutral styling (zero AI-generated artwork). Toggle with ~ or Settings.");
    ImGui::Separator();

    if (ImGui::CollapsingHeader("Konami Debug Controls", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("God Mode", &session.debug.godMode);
        ImGui::SameLine();
        ImGui::Checkbox("Frame Step", &session.debug.frameStep);
        ImGui::SameLine();
        ImGui::Checkbox("Show Hitboxes", &session.debug.showHitboxes);
        ImGui::SameLine();
        ImGui::Checkbox("Free Cam", &session.debug.freeCam);
        ImGui::SliderFloat("Timescale", &session.debug.timescale, 0.1f, 2.0f, "%.2fx");
    }

    if (ImGui::CollapsingHeader("Developer Console & Live Luau REPL (~)", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::BeginChild("ConsoleScroll", ImVec2(0, 120), true);
        for (const auto& line : session.ConsoleLines()) {
            ImGui::TextUnformatted(line.c_str());
        }
        ImGui::EndChild();
        static char cmdBuf[256]{};
        if (ImGui::InputText("Command / lua ...", cmdBuf, sizeof(cmdBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
            session.ExecuteCommandOrRepl(cmdBuf);
            cmdBuf[0] = '\0';
        }
        ImGui::SameLine();
        if (ImGui::Button("Run")) {
            session.ExecuteCommandOrRepl(cmdBuf);
            cmdBuf[0] = '\0';
        }
    }

    if (ImGui::CollapsingHeader("Live Entity & Hitbox Frame-Data Editor")) {
        for (std::size_t i = 0; i < session.entities.size(); ++i) {
            auto& e = session.entities[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::Text("%s [%s]  HP: %.0f/%.0f", e.id.c_str(), e.kind.c_str(), e.hp, e.maxHp);
            ImGui::PopID();
        }
        ImGui::Separator();
        for (std::size_t i = 0; i < session.hitboxes.size(); ++i) {
            auto& hb = session.hitboxes[i];
            ImGui::PushID(1000 + static_cast<int>(i));
            ImGui::Text("%s (f%d-%d)", hb.moveId.c_str(), hb.startFrame, hb.endFrame);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(90.0f);
            ImGui::DragFloat("Dmg", &hb.damage, 0.5f, 0.0f, 200.0f);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(90.0f);
            ImGui::DragFloat("Radius", &hb.radius, 0.05f, 0.1f, 5.0f);
            ImGui::PopID();
        }
        if (ImGui::Button("Scaffold New Mod Folder")) {
            std::filesystem::path outDir;
            std::string err;
            if (AssetStudioTools::ScaffoldNewMod(modsDir, "studio.new_mod", "Studio Mod", false, "", outDir, err)) {
                session.Log("Scaffolded " + outDir.string());
            } else {
                session.Log("Scaffold failed: " + err);
            }
        }
    }
}

} // namespace opennexus
