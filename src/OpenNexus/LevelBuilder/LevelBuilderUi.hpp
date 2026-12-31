#pragma once

#include "LevelBuilder/LevelBuilder.hpp"

#include <filesystem>

namespace opennexus {

void RenderLevelBuilderUi(LevelBuilderEngine& builder, const std::filesystem::path& modsDir, std::string& statusOut);

} // namespace opennexus
