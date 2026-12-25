#include "Game/Component/CombatOverhaul/ImpactTiming.hpp"

#include <cassert>
#include <cmath>


using namespace CombatOverhaulDetail;


static bool Near(float a, float b, float tolerance = 0.0001f)
{
    return std::fabs(a - b) <= tolerance;
}


static void CheckFrameRate(float frameTime)
{
    const float hitTime = 0.40f;
    const float lead = 0.25f;
    const float release = 0.05f;
    float motionTime = 0.0f;
    bool sawSlowdown = false;
    bool sawRelease = false;

    for (int i = 0; (i < 1000) && (motionTime < hitTime); ++i)
    {
        const float remaining = hitTime - motionTime;
        const float speed = ImpactPlaybackMultiplier(remaining, lead, release, 0.50f);
        sawSlowdown = sawSlowdown || (speed < 0.999f);
        sawRelease = sawRelease || ((remaining <= release) && Near(speed, 1.0f));
        motionTime += frameTime * speed;
    };

    assert(sawSlowdown);
    assert(sawRelease);
    assert(motionTime >= hitTime);
};


int main(void)
{
    // Retail speed outside the envelope and through final strike/active frames.
    assert(Near(ImpactPlaybackMultiplier(0.30f, 0.25f, 0.05f, 0.50f), 1.0f));
    assert(Near(ImpactPlaybackMultiplier(0.25f, 0.25f, 0.05f, 0.50f), 1.0f));
    assert(Near(ImpactPlaybackMultiplier(0.05f, 0.25f, 0.05f, 0.50f), 1.0f));
    assert(Near(ImpactPlaybackMultiplier(0.00f, 0.25f, 0.05f, 0.50f), 1.0f));

    // The middle anticipation section reaches and holds the configured minimum.
    assert(Near(ImpactPlaybackMultiplier(0.15f, 0.25f, 0.05f, 0.50f), 0.50f));
    assert(Near(ImpactPlaybackMultiplier(0.10f, 0.25f, 0.05f, 0.50f), 0.50f));

    // Short startups use their available native time without removing release.
    assert(Near(ImpactPlaybackMultiplier(0.08f, 0.10f, 0.05f, 0.50f), 0.50f));
    assert(Near(ImpactPlaybackMultiplier(0.05f, 0.10f, 0.05f, 0.50f), 1.0f));

    // Ordinary/elite enemies that already own animation-speed control still
    // receive the same relative envelope, then return to their authored rate.
    assert(Near(ImpactPlaybackSpeed(1.00f, 0.50f), 0.50f));
    assert(Near(ImpactPlaybackSpeed(1.50f, 0.50f), 0.75f));
    assert(Near(ImpactPlaybackSpeed(0.80f, 0.50f), 0.40f));
    assert(Near(ImpactPlaybackSpeed(1.50f, 1.00f), 1.50f));
    assert(Near(ImpactPlaybackSpeed(0.00f, 0.50f), 0.50f));
    assert(Near(ImpactPlaybackSpeed(-1.00f, 0.50f), 0.50f));

    // The envelope is a native-motion-time function at all render rates.
    CheckFrameRate(1.0f / 30.0f);
    CheckFrameRate(1.0f / 60.0f);
    CheckFrameRate(1.0f / 144.0f);
    CheckFrameRate(1.0f / 240.0f);

    return 0;
}
