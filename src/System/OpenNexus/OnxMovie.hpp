#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/Movie.hpp"

#include <cstdint>

namespace opennexus { class OnxMoviePlayer; }

class COnxMovie : public CMovie {
public:
    COnxMovie(int32 iWidth, int32 iHeight, int32 iMaxBps, bool bUsePalMode);
    virtual ~COnxMovie(void) override;
    virtual void Update(void) override;
    virtual void Draw(void) override;
    virtual uint32 GetRwRasterLockFlag(void) const override;
    virtual bool IsEnded(void) override;
    virtual bool IsCreateSuccess(void) override;
    virtual void StartAfs(int32 partitionId, int32 fileId) override;
    virtual void StartFname(const char* pszFilename) override;

private:
    opennexus::OnxMoviePlayer* m_player = nullptr;
    uint32 m_texHandle = 0;
    int32 m_frameW = 0;
    int32 m_frameH = 0;
    uint64_t m_startTicksMs = 0;
    uint64_t m_decodedFrames = 0;
    bool m_startedAudio = false;
    bool m_ended = false;
};
