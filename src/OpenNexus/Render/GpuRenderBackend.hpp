#pragma once

#include "Render/RenderBackend.hpp"

namespace opennexus {

std::unique_ptr<IRenderBackend> CreateGpuRenderBackend();

} // namespace opennexus
