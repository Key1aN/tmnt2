#include "Video/OnxMoviePlayer.hpp"
#include "Assets/SfdRemuxer.hpp"

#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace opennexus {

struct OnxMoviePlayer::Impl {
    plm_t* plm = nullptr;
    plm_video_t* video = nullptr;
    plm_buffer_t* buffer = nullptr;
    std::vector<uint8_t> rawBytes;
};

OnxMoviePlayer::OnxMoviePlayer() : m_impl(new Impl{}) {}
OnxMoviePlayer::~OnxMoviePlayer() {
    Close();
    delete m_impl;
    m_impl = nullptr;
}

bool OnxMoviePlayer::IsExternalVideoFormat(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".mp4" || ext == ".webm";
}

bool OnxMoviePlayer::Open(
    const std::filesystem::path& path,
    const std::filesystem::path& cacheDir,
    std::string& outError) {
    Close();

    if (!std::filesystem::exists(path)) {
        outError = "Movie file not found: " + path.string();
        return false;
    }

    if (IsExternalVideoFormat(path)) {
        outError = "External .mp4/.webm mod video hook registered, but no external codec backend is active yet: " + path.string();
        return false;
    }

    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    std::filesystem::path m1vPath = path;
    if (ext == ".sfd") {
        std::filesystem::path outDir = cacheDir / "movie_cache" / path.stem();
        std::filesystem::path cachedM1v = outDir / (path.stem().string() + ".m1v");
        std::filesystem::path cachedOgg = outDir / (path.stem().string() + ".ogg");
        if (std::filesystem::exists(cachedM1v) && std::filesystem::file_size(cachedM1v) > 0) {
            m1vPath = cachedM1v;
            if (std::filesystem::exists(cachedOgg)) m_audioOggPath = cachedOgg;
        } else {
            auto res = SfdRemuxer::Remux(path, outDir, 0.6f);
            if (!res.ok) {
                outError = "SFD remux failed: " + res.error;
                return false;
            }
            m1vPath = res.videoPath;
            m_audioOggPath = res.audioPath;
        }
    }

    // Elementary MPEG-1 video (.m1v): decode directly with plm_video_create_with_buffer.
    std::ifstream ifs(m1vPath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        outError = "Failed opening MPEG-1 file: " + m1vPath.string();
        return false;
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        outError = "MPEG-1 file is empty: " + m1vPath.string();
        return false;
    }
    ifs.seekg(0, std::ios::beg);
    m_impl->rawBytes.resize(static_cast<std::size_t>(sz));
    ifs.read(reinterpret_cast<char*>(m_impl->rawBytes.data()), sz);

    m_impl->buffer = plm_buffer_create_with_memory(m_impl->rawBytes.data(), m_impl->rawBytes.size(), FALSE);
    if (!m_impl->buffer) {
        Close();
        outError = "pl_mpeg failed to create memory buffer for: " + m1vPath.string();
        return false;
    }
    m_impl->video = plm_video_create_with_buffer(m_impl->buffer, FALSE);
    if (!m_impl->video || !plm_video_has_header(m_impl->video)) {
        Close();
        outError = "pl_mpeg failed to parse MPEG-1 sequence header: " + m1vPath.string();
        return false;
    }

    m_width = plm_video_get_width(m_impl->video);
    m_height = plm_video_get_height(m_impl->video);
    m_fps = plm_video_get_framerate(m_impl->video);
    m_durationSec = 0.0;
    if (m_width <= 0 || m_height <= 0) {
        Close();
        outError = "pl_mpeg reported invalid dimensions for: " + m1vPath.string();
        return false;
    }

    m_open = true;
    m_finished = false;
    return true;
}

void OnxMoviePlayer::Close() {
    if (m_impl) {
        if (m_impl->video) {
            plm_video_destroy(m_impl->video);
            m_impl->video = nullptr;
        }
        if (m_impl->buffer) {
            plm_buffer_destroy(m_impl->buffer);
            m_impl->buffer = nullptr;
        }
        if (m_impl->plm) {
            plm_destroy(m_impl->plm);
            m_impl->plm = nullptr;
        }
        m_impl->rawBytes.clear();
    }
    m_open = false;
    m_finished = false;
    m_width = 0;
    m_height = 0;
    m_durationSec = 0.0;
    m_audioOggPath.clear();
}

bool OnxMoviePlayer::DecodeNextFrame(MovieFrame& outFrame) {
    if (!m_open || !m_impl || !m_impl->video) return false;
    plm_frame_t* frame = plm_video_decode(m_impl->video);
    if (!frame) {
        m_finished = true;
        return false;
    }
    outFrame.width = static_cast<int>(frame->width);
    outFrame.height = static_cast<int>(frame->height);
    outFrame.timeSec = frame->time;
    outFrame.rgbaPixels.resize(static_cast<std::size_t>(outFrame.width * outFrame.height * 4));
    plm_frame_to_rgba(frame, outFrame.rgbaPixels.data(), outFrame.width * 4);
    for (std::size_t i = 3; i < outFrame.rgbaPixels.size(); i += 4) {
        outFrame.rgbaPixels[i] = 255;
    }
    return true;
}

void OnxMoviePlayer::Rewind() {
    if (m_open && m_impl && m_impl->video) {
        plm_video_rewind(m_impl->video);
        m_finished = false;
    }
}

} // namespace opennexus
