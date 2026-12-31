#pragma once

#include "Render/RenderBackend.hpp"

namespace opennexus {

std::unique_ptr<IRenderBackend> CreateGlRenderBackend();

} // namespace opennexus
