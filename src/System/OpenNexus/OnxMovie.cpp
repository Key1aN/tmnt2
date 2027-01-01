#include "OnxMovie.hpp"
#include "OnxFileManager.hpp"
#include "OnxSoundDevice.hpp"
#include "Audio/AudioEngine.hpp"
#include "Compat/RwCompat/rwcore.h"
#include "Game/System/Movie/MoviePreprocess.hpp"
#include "Game/System/Movie/MovieDataManager.hpp"
#include "Render/RenderBackend.hpp"
#include "Vfs/VirtualFileSystem.hpp"
#include "Video/OnxMoviePlayer.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <iostream>

COnxMovie::COnxMovie(int32 iWidth, int32 iHeight, int32 iMaxBps, bool bUsePalMode)
    : CMovie(iWidth, iHeight, iMaxBps, bUsePalMode)
    , m_player(new opennexus::OnxMoviePlayer()) {
    m_bIsCprmHandleOK = true;
}

COnxMovie::~COnxMovie(void) {
    if (m_startedAudio) {
        COnxSoundDevice::StopBgm();
        m_startedAudio = false;
    }
    if (m_texHandle) {
        if (auto* b = OnxRwCompat_GetRenderBackend()) {
            b->DestroyTexture(m_texHandle);
        }
        m_texHandle = 0;
    }
    delete m_player;
    m_player = nullptr;
}

bool COnxMovie::IsCreateSuccess(void) {
    return m_player != nullptr;
}

bool COnxMovie::IsEnded(void) {
    if (!m_player) return true;
    return m_ended || m_player->IsFinished();
}

void COnxMovie::StartAfs(int32 /*partitionId*/, int32 fileId) {
    const int32 count = CMovieDataManager::GetMovieDataNum();
    for (int32 i = 0; i < count; ++i) {
        const auto* md = CMovieDataManager::GetMovieData(i);
        if (md && md->fid == fileId && md->pszFilename) {
            StartFname(md->pszFilename);
            return;
        }
    }
    if (const auto* md = CMovieDataManager::GetMovieData(fileId); md && md->pszFilename) {
        StartFname(md->pszFilename);
        return;
    }
    m_ended = true;
}

void COnxMovie::StartFname(const char* pszFilename) {
    if (!m_player || !pszFilename || !pszFilename[0]) {
        m_ended = true;
        return;
    }
    std::filesystem::path resolved = COnxFileManager::ResolvePath(pszFilename);
    if (!std::filesystem::exists(resolved)) {
        const std::string baseName = std::filesystem::path(pszFilename).filename().string();
        resolved = COnxFileManager::ResolvePath(("movies/" + baseName).c_str());
    }
    if (!std::filesystem::exists(resolved)) {
        std::cerr << "[OpenNexus Movie] Missing movie file: " << pszFilename << "\n";
        m_ended = true;
        return;
    }
    const auto cacheRoot = COnxSoundDevice::RootDir().empty()
        ? (COnxFileManager::BaseDir().parent_path() / "cache" / "movie_cache")
        : (COnxSoundDevice::RootDir() / "cache" / "movie_cache");
    std::string err;
    if (!m_player->Open(resolved, cacheRoot, err)) {
        std::cerr << "[OpenNexus Movie] Failed to open " << resolved.string() << ": " << err << "\n";
        m_ended = true;
        return;
    }
    m_frameW = m_player->Width();
    m_frameH = m_player->Height();
    m_startTicksMs = SDL_GetTicks();
    m_decodedFrames = 0;
    m_ended = false;
    m_bIsCprmHandleOK = true;

    const auto& oggPath = m_player->AudioOggPath();
    if (!oggPath.empty() && std::filesystem::exists(oggPath) && COnxSoundDevice::Engine()) {
        opennexus::VirtualFileSystem tmpVfs;
        std::string vfsErr;
        if (tmpVfs.MountLooseFolder("movie_audio", oggPath.parent_path(), vfsErr)) {
            std::string playErr;
            if (COnxSoundDevice::Engine()->PlayBgmFromVfs(tmpVfs, oggPath.filename().string(), playErr)) {
                m_startedAudio = true;
            }
        }
    }
}

void COnxMovie::Update(void) {
    if (!m_player || !m_player->IsOpen() || m_ended) return;

    const double fps = m_player->FrameRate() > 1.0 ? m_player->FrameRate() : 30.0;
    const double elapsedSec = static_cast<double>(SDL_GetTicks() - m_startTicksMs) / 1000.0;
    const uint64_t targetFrame = static_cast<uint64_t>(elapsedSec * fps) + 1u;

    opennexus::MovieFrame frame;
    bool gotFrame = false;
    while (m_decodedFrames < targetFrame) {
        if (!m_player->DecodeNextFrame(frame)) {
            m_ended = true;
            break;
        }
        ++m_decodedFrames;
        gotFrame = true;
    }
    if (!gotFrame || frame.rgbaPixels.empty()) return;

    m_frameW = frame.width;
    m_frameH = frame.height;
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
        const float screenW = static_cast<float>(b->Width());
        const float screenH = static_cast<float>(b->Height());
        float drawX = 0.0f, drawY = 0.0f, drawW = screenW, drawH = screenH;
        if (m_frameW > 0 && m_frameH > 0) {
            const float movieAspect = static_cast<float>(m_frameW) / static_cast<float>(m_frameH);
            const float screenAspect = screenW / screenH;
            if (screenAspect > movieAspect) {
                drawW = screenH * movieAspect;
                drawX = (screenW - drawW) * 0.5f;
            } else {
                drawH = screenW / movieAspect;
                drawY = (screenH - drawH) * 0.5f;
            }
        }
        opennexus::DrawQuad2DCmd q{};
        q.x = drawX;
        q.y = drawY;
        q.w = drawW;
        q.h = drawH;
        q.texture = m_texHandle;
        b->DrawQuad2D(q);
    }
}

uint32 COnxMovie::GetRwRasterLockFlag(void) const {
    return rwRASTERLOCKWRITE;
}
