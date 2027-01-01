#include "OnxMovie.hpp"
#include "Compat/RwCompat/rwcore.h"
#include "Render/RenderBackend.hpp"
#include "Video/OnxMoviePlayer.hpp"

COnxMovie::COnxMovie(int32 iWidth, int32 iHeight, int32 iMaxBps, bool bUsePalMode)
    : CMovie(iWidth, iHeight, iMaxBps, bUsePalMode)
    , m_player(new opennexus::OnxMoviePlayer()) {}

COnxMovie::~COnxMovie(void) {
    if (m_texHandle) {
        if (auto* b = OnxRwCompat_GetRenderBackend()) {
            b->DestroyTexture(m_texHandle);
        }
        m_texHandle = 0;
    }
    delete m_player;
    m_player = nullptr;
}

void COnxMovie::Update(void) {
    if (!m_player || !m_player->IsOpen()) return;
    opennexus::MovieFrame frame;
    if (!m_player->DecodeNextFrame(frame) || frame.rgbaPixels.empty()) return;
    if (auto* b = OnxRwCompat_GetRenderBackend()) {
        if (!m_texHandle) {
            opennexus::TextureDesc td;
            td.width = frame.width;
            td.height = frame.height;
            td.rgbaPixels = frame.rgbaPixels;
            td.clampToEdge = true;
            m_texHandle = b->CreateTexture(td);
        } else {
            b->UpdateTextureRGBA(m_texHandle, frame.width, frame.height, frame.rgbaPixels.data());
        }
    }
}

void COnxMovie::Draw(void) {
    if (!m_texHandle) return;
    if (auto* b = OnxRwCompat_GetRenderBackend()) {
        opennexus::DrawQuad2DCmd q{};
        q.x = 0.0f;
        q.y = 0.0f;
        q.w = static_cast<float>(b->Width());
        q.h = static_cast<float>(b->Height());
        q.texture = m_texHandle;
        b->DrawQuad2D(q);
    }
}

uint32 COnxMovie::GetRwRasterLockFlag(void) const {
    return rwRASTERLOCKWRITE;
}
