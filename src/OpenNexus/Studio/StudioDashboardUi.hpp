#pragma once

#include "Studio/StudioSession.hpp"

#include <filesystem>

namespace opennexus {

void RenderStudioDashboardUi(StudioSession& session, const std::filesystem::path& modsDir);

} // namespace opennexus
