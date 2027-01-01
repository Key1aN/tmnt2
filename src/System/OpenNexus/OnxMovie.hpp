#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/Movie.hpp"

namespace opennexus { class OnxMoviePlayer; }

class COnxMovie : public CMovie {
public:
    COnxMovie(int32 iWidth, int32 iHeight, int32 iMaxBps, bool bUsePalMode);
    virtual ~COnxMovie(void) override;
    virtual void Update(void) override;
    virtual void Draw(void) override;
    virtual uint32 GetRwRasterLockFlag(void) const override;

private:
    opennexus::OnxMoviePlayer* m_player = nullptr;
    uint32 m_texHandle = 0;
};
