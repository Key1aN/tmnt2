#include "LevelBuilder/LevelBuilderUi.hpp"

#include <imgui.h>

#include <cstring>

namespace opennexus {

void RenderLevelBuilderUi(LevelBuilderEngine& builder, const std::filesystem::path& modsDir, std::string& statusOut) {
    ImGui::Text("Level Builder / Creative Sandbox Mode");
    ImGui::TextDisabled("Exported levels save as shareable OpenNexus mods playable solo or in 1-4p co-op.");
    ImGui::Separator();

    static char modIdBuf[96] = "custom.sandbox_arena";
    ImGui::InputText("Export Mod ID", modIdBuf, sizeof(modIdBuf));

    if (ImGui::Button("Add Floor Piece")) {
        ModularPiece p;
        p.id = "floor_" + std::to_string(builder.doc.pieces.size() + 1);
        p.kind = ModularPieceKind::Floor;
        p.scale = {12.0f, 1.0f, 12.0f};
        p.surfaceTag = "grass";
        builder.AddPiece(p);
    }
    ImGui::SameLine();
    if (ImGui::Button("Add Wall-Jump Wall")) {
        ModularPiece p;
        p.id = "wall_" + std::to_string(builder.doc.pieces.size() + 1);
        p.kind = ModularPieceKind::Wall;
        p.pos = {6.0f, 4.0f, 0.0f};
        p.scale = {1.0f, 8.0f, 12.0f};
        p.surfaceTag = "jump";
        builder.AddPiece(p);
    }
    ImGui::SameLine();
    if (ImGui::Button("Undo")) builder.Undo();
    ImGui::SameLine();
    if (ImGui::Button("Redo")) builder.Redo();

    ImGui::Spacing();
    ImGui::Text("Pieces: %zu  |  Cutout Volumes: %zu  |  Gimmicks: %zu  |  Waves: %zu",
                builder.doc.pieces.size(), builder.doc.cutoutVolumes.size(),
                builder.doc.gimmicks.size(), builder.doc.waveTriggers.size());

    if (ImGui::Button("Export Level as OpenNexus Mod")) {
        std::filesystem::path outDir;
        std::string err;
        if (builder.ExportAsMod(modsDir, modIdBuf, false, "", outDir, err)) {
            statusOut = "Exported level mod to " + outDir.string();
        } else {
            statusOut = "Export failed: " + err;
        }
    }
}

} // namespace opennexus
