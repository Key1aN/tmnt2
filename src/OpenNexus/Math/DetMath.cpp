#if defined(_MSC_VER)
#pragma float_control(precise, on)
#pragma fp_contract(off)
#endif

#include "Math/DetMath.hpp"

#include <cmath>
#include <cstdint>

namespace opennexus::DetMath {

namespace {

// Split Cody-Waite constants for pi/2 to preserve precision during range reduction.
constexpr float kPiOver2Hi = 1.5707962512969970703125f;      // 0x3fc90fda
constexpr float kPiOver2Lo = 7.54978941586159635335e-08f;    // remainder
constexpr float kInvPiOver2 = 0.63661977236758134308f;

// Minimax polynomial for sin(r) on [-pi/4, pi/4]: r + c3*r^3 + c5*r^5 + c7*r^7
float PolySin(float r) {
    const float r2 = r * r;
    const float p = ((-0.00019840874f * r2 + 0.0083333310f) * r2 - 0.16666667f) * r2;
    return r + r * p;
}

// Minimax polynomial for cos(r) on [-pi/4, pi/4]: 1 + c2*r^2 + c4*r^4 + c6*r^6 + c8*r^8
float PolyCos(float r) {
    const float r2 = r * r;
    const float p = (((0.000024801587f * r2 - 0.0013888889f) * r2 + 0.041666668f) * r2 - 0.5f) * r2;
    return 1.0f + p;
}

// Reduce x into [-pi/4, pi/4] and return quadrant (mod 4).
int ReduceQuadrant(float x, float& outR) {
    const float qf = x * kInvPiOver2;
    const int64_t q = static_cast<int64_t>(qf >= 0.0f ? (qf + 0.5f) : (qf - 0.5f));
    const float qFloat = static_cast<float>(q);
    float r = x - qFloat * kPiOver2Hi;
    r = r - qFloat * kPiOver2Lo;
    outR = r;
    return static_cast<int>(q & 3);
}

// Polynomial approximation for atan(z) on [0, 1].
float PolyAtanUnit(float z) {
    const float z2 = z * z;
    // Degree-9 minimax-style approximation accurate to < 2e-6 on [0, 1]
    float t = -0.01172120f;
    t = t * z2 + 0.05265332f;
    t = t * z2 - 0.11643287f;
    t = t * z2 + 0.19354346f;
    t = t * z2 - 0.33262347f;
    t = t * z2 + 0.99997726f;
    return z * t;
}

} // namespace

float Sqrt(float x) {
    if (x <= 0.0f) return 0.0f;
    return std::sqrt(x);
}

float Fabs(float x) {
    return (x < 0.0f) ? -x : x;
}

float Fmod(float x, float y) {
    if (y == 0.0f) return 0.0f;
    const float q = x / y;
    const float t = (q >= 0.0f) ? std::floor(q) : std::ceil(q);
    return x - t * y;
}

float Sin(float x) {
    float r = 0.0f;
    const int quad = ReduceQuadrant(x, r);
    switch (quad) {
    case 0:  return  PolySin(r);
    case 1:  return  PolyCos(r);
    case 2:  return -PolySin(r);
    default: return -PolyCos(r);
    }
}

float Cos(float x) {
    float r = 0.0f;
    const int quad = ReduceQuadrant(x, r);
    switch (quad) {
    case 0:  return  PolyCos(r);
    case 1:  return -PolySin(r);
    case 2:  return -PolyCos(r);
    default: return  PolySin(r);
    }
}

float Tan(float x) {
    const float c = Cos(x);
    if (Fabs(c) < 1e-7f) {
        return (Sin(x) >= 0.0f) ? 1e7f : -1e7f;
    }
    return Sin(x) / c;
}

float ATan(float x) {
    const bool neg = (x < 0.0f);
    float a = neg ? -x : x;
    float res = 0.0f;
    if (a > 1.0f) {
        res = kPiOver2 - PolyAtanUnit(1.0f / a);
    } else {
        res = PolyAtanUnit(a);
    }
    return neg ? -res : res;
}

float ATan2(float y, float x) {
    if (x == 0.0f) {
        if (y > 0.0f) return kPiOver2;
        if (y < 0.0f) return -kPiOver2;
        return 0.0f;
    }
    const float atan = ATan(y / x);
    if (x > 0.0f) return atan;
    return (y >= 0.0f) ? (atan + kPi) : (atan - kPi);
}

float ASin(float x) {
    if (x >= 1.0f) return kPiOver2;
    if (x <= -1.0f) return -kPiOver2;
    return ATan2(x, Sqrt(1.0f - x * x));
}

float ACos(float x) {
    if (x >= 1.0f) return 0.0f;
    if (x <= -1.0f) return kPi;
    return ATan2(Sqrt(1.0f - x * x), x);
}

void Prng::Seed(uint32_t seed) {
    m_state = seed;
    m_callCount = 0u;
    ++m_epoch;
}

uint32_t Prng::Next() {
    // Classic deterministic 32-bit LCG (identical on x86_64 and ARM64).
    m_state = m_state * 1664525u + 1013904223u;
    ++m_callCount;
    return m_state;
}

uint64_t Prng::ComputeStateHash() const {
    uint64_t h = 14695981039346656037ull;
    auto mix = [&](uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            h ^= (v >> (i * 8)) & 0xFFu;
            h *= 1099511628211ull;
        }
    };
    mix(m_state);
    mix(m_callCount);
    mix(m_epoch);
    return h;
}

Prng& Prng::Global() {
    static Prng s_global;
    return s_global;
}

} // namespace opennexus::DetMath
