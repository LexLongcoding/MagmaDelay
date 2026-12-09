// Magma Delay - parameter IDs and tempo-division tables
#pragma once

#include <juce_core/juce_core.h>

namespace ParamIDs
{
inline constexpr const char* time        = "time";
inline constexpr const char* timeSync    = "timeSync";
inline constexpr const char* timeDiv     = "timeDiv";
inline constexpr const char* feedback    = "feedback";
inline constexpr const char* mix         = "mix";
inline constexpr const char* tape        = "tape";
inline constexpr const char* lofi        = "lofi";
inline constexpr const char* output      = "output";
inline constexpr const char* lfoRate     = "lfoRate";
inline constexpr const char* lfoSync     = "lfoSync";
inline constexpr const char* lfoDiv      = "lfoDiv";
inline constexpr const char* lfoShape    = "lfoShape";
inline constexpr const char* modTime     = "modTime";
inline constexpr const char* modFeedback = "modFeedback";
inline constexpr const char* modMix      = "modMix";
inline constexpr const char* modTape     = "modTape";
} // namespace ParamIDs

namespace Divisions
{
struct Division { const char* name; double beats; };

// Delay-time divisions (in quarter-note beats)
inline const Division delay[] = {
    { "1 bar", 4.0 },   { "1/2 D", 3.0 },     { "1/2", 2.0 },       { "1/2 T", 4.0 / 3.0 },
    { "1/4 D", 1.5 },   { "1/4", 1.0 },       { "1/4 T", 2.0 / 3.0 }, { "1/8 D", 0.75 },
    { "1/8", 0.5 },     { "1/8 T", 1.0 / 3.0 }, { "1/16 D", 0.375 }, { "1/16", 0.25 },
    { "1/16 T", 1.0 / 6.0 }, { "1/32", 0.125 }
};

// LFO cycle lengths
inline const Division lfo[] = {
    { "8 bars", 32.0 }, { "4 bars", 16.0 }, { "2 bars", 8.0 }, { "1 bar", 4.0 },
    { "1/2 D", 3.0 },   { "1/2", 2.0 },     { "1/2 T", 4.0 / 3.0 }, { "1/4 D", 1.5 },
    { "1/4", 1.0 },     { "1/4 T", 2.0 / 3.0 }, { "1/8 D", 0.75 }, { "1/8", 0.5 },
    { "1/8 T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16 T", 1.0 / 6.0 }, { "1/32", 0.125 }
};

template <size_t N>
inline juce::StringArray names (const Division (&table)[N])
{
    juce::StringArray s;
    for (auto& d : table) s.add (d.name);
    return s;
}

template <size_t N>
inline double beatsAt (const Division (&table)[N], int index)
{
    return table[(size_t) juce::jlimit (0, (int) N - 1, index)].beats;
}

inline juce::StringArray lfoShapeNames() { return { "Sine", "Triangle", "Ramp", "Square", "S & H", "Drift" }; }
} // namespace Divisions
