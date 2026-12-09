// Magma Delay - modulation LFO (free running or locked to the host transport)
#pragma once

#include "DspUtils.h"

namespace magma
{
enum class LfoShape : int
{
    Sine = 0,
    Triangle,
    Ramp,
    Square,
    SampleHold,
    Drift,
    NumShapes
};

class Lfo
{
public:
    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase - std::floor (startPhase);
        held = rng.next();
        prevRand = rng.next();
        nextRand = rng.next();
    }

    void setShape (LfoShape s) noexcept { shape = s; }

    // Advance by a phase increment (cycles). Returns the new output in [-1, 1].
    float advanceBy (double increment) noexcept { return advanceTo (phase + increment); }

    // Jump to an absolute phase (used when locked to the host's ppq position).
    float advanceTo (double newPhase) noexcept
    {
        newPhase -= std::floor (newPhase);
        if (newPhase < phase) // wrapped (or host looped back)
        {
            held = rng.next();
            prevRand = nextRand;
            nextRand = rng.next();
        }
        phase = newPhase;
        return value();
    }

    float value() const noexcept
    {
        const float p = (float) phase;
        switch (shape)
        {
            case LfoShape::Sine:       return std::sin (kTwoPi * p);
            case LfoShape::Triangle:   return p < 0.25f ? 4.0f * p
                                            : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
            case LfoShape::Ramp:       return 2.0f * p - 1.0f;
            case LfoShape::Square:     return p < 0.5f ? 1.0f : -1.0f;
            case LfoShape::SampleHold: return held;
            case LfoShape::Drift:
            {
                const float t = 0.5f - 0.5f * std::cos (kPi * p);
                return prevRand + (nextRand - prevRand) * t;
            }
            case LfoShape::NumShapes:
            default: break;
        }
        return 0.0f;
    }

    double getPhase() const noexcept { return phase; }

private:
    LfoShape shape = LfoShape::Sine;
    double phase = 0.0;
    float held = 0.0f, prevRand = 0.0f, nextRand = 0.0f;
    Noise rng { 0x51A7E5u };
};

} // namespace magma
