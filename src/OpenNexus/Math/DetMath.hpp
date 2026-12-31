#pragma once

#include <cstdint>

namespace opennexus::DetMath {

inline constexpr float kPi      = 3.14159265358979323846f;
inline constexpr float kPiOver2 = 1.57079632679489661923f;
inline constexpr float kPiOver4 = 0.78539816339744830962f;
inline constexpr float kTwoPi   = 6.28318530717958647692f;

// Strict IEEE-754 portable math (zero FMA contraction, no platform-divergent libm trig).
float Sqrt(float x);
float Fabs(float x);
float Fmod(float x, float y);
float Sin(float x);
float Cos(float x);
float Tan(float x);
float ATan(float x);
float ATan2(float y, float x);
float ASin(float x);
float ACos(float x);

// Deterministic lockstep-ready PRNG (tracks epoch/call count for Phase 5 desync hashes).
class Prng {
public:
    Prng() = default;

    void Seed(uint32_t seed);
    uint32_t Next();

    uint32_t State() const { return m_state; }
    uint64_t CallCount() const { return m_callCount; }
    uint32_t Epoch() const { return m_epoch; }
    uint64_t ComputeStateHash() const;

    static Prng& Global();

private:
    uint32_t m_state = 1u;
    uint64_t m_callCount = 0u;
    uint32_t m_epoch = 0u;
};

} // namespace opennexus::DetMath
