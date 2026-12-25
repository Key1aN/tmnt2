#pragma once


namespace CombatOverhaulDetail
{
    inline float Clamp01(float value)
    {
        if (value < 0.0f)
            return 0.0f;
        if (value > 1.0f)
            return 1.0f;
        return value;
    };


    inline float SmoothStep(float value)
    {
        value = Clamp01(value);
        return value * value * (3.0f - (2.0f * value));
    };


    // remainingNative is authored motion time until the first hit sphere becomes
    // active.  The final releaseNative seconds always run at retail speed.
    inline float ImpactPlaybackMultiplier(
        float remainingNative,
        float leadNative,
        float releaseNative,
        float minimumMultiplier
    )
    {
        if ((leadNative <= releaseNative) ||
            (remainingNative >= leadNative) ||
            (remainingNative <= releaseNative))
        {
            return 1.0f;
        };

        minimumMultiplier = Clamp01(minimumMultiplier);

        const float progress = Clamp01((leadNative - remainingNative) /
                                       (leadNative - releaseNative));
        const float easePart = 0.25f;
        float envelope = 1.0f;

        if (progress < easePart)
            envelope = SmoothStep(progress / easePart);
        else if (progress > (1.0f - easePart))
            envelope = SmoothStep((1.0f - progress) / easePart);

        return 1.0f - ((1.0f - minimumMultiplier) * envelope);
    };


    // Enemy observers may already own a non-retail playback rate.  The warning
    // envelope scales that authored rate instead of replacing it, so enemies
    // with FLAG_MOTION_SPEED_CTRL remain eligible without losing their rhythm.
    inline float ImpactPlaybackSpeed(float nativeSpeed, float multiplier)
    {
        const float effectiveNative = (nativeSpeed > 0.0f ? nativeSpeed : 1.0f);
        return effectiveNative * multiplier;
    };
};
