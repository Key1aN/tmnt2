#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct MovieFrame {
    int width = 0;
    int height = 0;
    double timeSec = 0.0;
    std::vector<uint8_t> rgbaPixels;
};

class OnxMoviePlayer {
public:
    OnxMoviePlayer();
    ~OnxMoviePlayer();

    OnxMoviePlayer(const OnxMoviePlayer&) = delete;
    OnxMoviePlayer& operator=(const OnxMoviePlayer&) = delete;

    // Opens a remuxed .m1v elementary video file (or a .sfd file, remuxing to cacheDir automatically).
    bool Open(
        const std::filesystem::path& path,
        const std::filesystem::path& cacheDir,
        std::string& outError);

    void Close();

    bool IsOpen() const { return m_open; }
    bool IsFinished() const { return m_finished; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }
    double FrameRate() const { return m_fps; }
    double DurationSec() const { return m_durationSec; }
    const std::filesystem::path& AudioOggPath() const { return m_audioOggPath; }

    // Decodes the next video frame into outFrame. Returns false at EOF or error.
    bool DecodeNextFrame(MovieFrame& outFrame);

    // Resets playback to frame 0.
    void Rewind();

    // Hook for future external .mp4/.webm mod video decoding.
    static bool IsExternalVideoFormat(const std::filesystem::path& path);

private:
    struct Impl;
    Impl* m_impl = nullptr;
    bool m_open = false;
    bool m_finished = false;
    int m_width = 0;
    int m_height = 0;
    double m_fps = 30.0;
    double m_durationSec = 0.0;
    std::filesystem::path m_audioOggPath;
};

} // namespace opennexus
