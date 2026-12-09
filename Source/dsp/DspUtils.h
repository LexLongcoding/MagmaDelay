// Magma Delay - small DSP building blocks (header only, no JUCE dependency)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace magma
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

// Rational soft limiter from Mutable Instruments stmlib (valid for |x| <= 3).
inline float softLimit (float x) noexcept
{
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

inline float softClip (float x) noexcept
{
    if (x <= -3.0f) return -1.0f;
    if (x >= 3.0f)  return 1.0f;
    return softLimit (x);
}

// 4-point, 3rd-order Hermite interpolation (same form as stmlib's InterpolateHermite).
inline float hermite4 (float xm1, float x0, float x1, float x2, float t) noexcept
{
    const float c = (x1 - xm1) * 0.5f;
    const float v = x0 - x1;
    const float w = c + v;
    const float a = w + v + (x2 - x0) * 0.5f;
    const float bNeg = w + a;
    return (((a * t) - bNeg) * t + c) * t + x0;
}

inline float smoothstep (float e0, float e1, float x) noexcept
{
    const float t = std::clamp ((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// xorshift32 white noise in [-1, 1)
struct Noise
{
    uint32_t state = 0x9E3779B9u;
    explicit Noise (uint32_t seed = 0x9E3779B9u) : state (seed ? seed : 1u) {}

    inline float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (int32_t) state * (1.0f / 2147483648.0f);
    }

    inline float next01() noexcept { return 0.5f * (next() + 1.0f); }
};

// One-pole smoother, coefficient set from a time constant.
struct OnePole
{
    float a = 1.0f, z = 0.0f;

    void setTime (float tauSeconds, float updateRate) noexcept
    {
        a = (tauSeconds <= 0.0f) ? 1.0f : 1.0f - std::exp (-1.0f / (tauSeconds * updateRate));
    }

    void reset (float v) noexcept { z = v; }
    inline float process (float x) noexcept { z += a * (x - z); return z; }
};

// Topology-preserving state variable filter (Zavalishin / Cytomic form).
struct Svf
{
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.41421356f;
    float ic1 = 0.0f, ic2 = 0.0f;

    void set (float cutoffHz, float sampleRate, float q = 0.70710678f) noexcept
    {
        cutoffHz = std::clamp (cutoffHz, 5.0f, 0.49f * sampleRate);
        const float g = std::tan (kPi * cutoffHz / sampleRate);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline void tick (float v0, float& lp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        hp = v0 - k * v1 - v2;
    }

    inline float lowpass (float x) noexcept  { float lp, hp; tick (x, lp, hp); return lp; }
    inline float highpass (float x) noexcept { float lp, hp; tick (x, lp, hp); return hp; }
};

} // namespace magma
