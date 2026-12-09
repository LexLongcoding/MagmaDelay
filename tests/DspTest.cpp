// Offline checks for the Magma Delay engine (no JUCE needed).
// Build: g++ -std=c++17 -O2 -I../Source DspTest.cpp -o dsptest
#include "dsp/TapeDelayEngine.h"

#include <chrono>
#include <cstdio>
#include <vector>

using namespace magma;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

// Feed an impulse and return the time (s) of the strongest wet peak.
static double measureEcho (double fs, float timeSec, bool lofi)
{
    TapeDelayEngine e;
    e.prepare (fs);
    EngineParams p;
    p.timeSeconds = timeSec; p.feedback = 0.0f; p.mix = 1.0f; p.tape = 0.0f; p.lofi = lofi;
    const int len = (int) (fs * (timeSec * 1.5 + 0.6));
    std::vector<float> l ((size_t) len, 0.0f), r ((size_t) len, 0.0f);
    // 10 ms burst: long enough for the slow sample & hold heads in lo-fi to catch it
    for (int i = 0; i < (int) (fs * 0.01); ++i) l[(size_t) i] = r[(size_t) i] = 0.25f;
    HostTime h;
    for (int pos = 0; pos < len; pos += 256)
        e.process (l.data() + pos, r.data() + pos, std::min (256, len - pos), p, h);
    // echo onset: first sample (after the dry burst) above half the wet peak
    const int start = (int) (fs * 0.012);
    float bestV = 0.0f;
    for (int i = start; i < len; ++i) bestV = std::max (bestV, std::abs (l[(size_t) i]));
    for (int i = start; i < len; ++i)
        if (std::abs (l[(size_t) i]) > 0.5f * bestV) return i / fs;
    return 0.0;
}

int main()
{
    // 1. echo lands where the time control says, at several rates and lengths
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (float t : { 0.05f, 0.35f, 1.0f, 2.5f })
            for (bool lofi : { false, true })
            {
                const double got = measureEcho (fs, t, lofi);
                const double err = std::abs (got - t);
                std::printf ("fs %6.0f  t %.3f  lofi %d  -> echo at %.4f s\n", fs, t, (int) lofi, got);
                CHECK (err < 0.006 + 0.01 * t, "echo time off (fs %.0f t %.3f lofi %d got %.4f)", fs, t, (int) lofi, got);
            }

    // 2. stability: max feedback, max drive, full LFO on everything, noise in, 30 s
    {
        const double fs = 48000.0;
        TapeDelayEngine e;
        e.prepare (fs);
        EngineParams p;
        p.timeSeconds = 0.08f; p.feedback = 1.0f; p.mix = 0.8f; p.tape = 1.0f;
        p.modTime = 1.0f; p.modFeedback = 1.0f; p.modMix = 1.0f; p.modTape = 1.0f;
        p.lfoRateHz = 7.0f; p.lfoShape = (int) LfoShape::Square;
        Noise n (42);
        std::vector<float> l (512), r (512);
        float peak = 0.0f; bool finite = true;
        HostTime h;
        const auto t0 = std::chrono::steady_clock::now();
        const int blocks = (int) (fs * 30 / 512);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = 0.5f * n.next(); r[(size_t) i] = 0.5f * n.next(); }
            if (b == blocks / 2) p.lofi = true;  // switch modes mid-way
            p.lfoShape = (b / 400) % 6;
            e.process (l.data(), r.data(), 512, p, h);
            for (float v : l) { finite &= std::isfinite (v); peak = std::max (peak, std::abs (v)); }
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("stress: peak %.3f, finite %d, 30 s of stereo audio in %.3f s CPU (%.2f%% of one core)\n",
                     peak, (int) finite, secs, 100.0 * secs / 30.0);
        CHECK (finite, "non-finite output");
        CHECK (peak < 2.0f, "output ran away (peak %.3f)", peak);
    }

    // 3. silence in -> (almost) silence out after the tail, hiss stays quiet
    {
        TapeDelayEngine e;
        e.prepare (48000.0);
        EngineParams p; p.feedback = 0.9f; p.mix = 1.0f;
        std::vector<float> l (480000, 0.0f), r (480000, 0.0f);
        e.process (l.data(), r.data(), (int) l.size(), p, HostTime{});
        float tailPeak = 0.0f;
        for (size_t i = l.size() - 48000; i < l.size(); ++i) tailPeak = std::max (tailPeak, std::abs (l[i]));
        std::printf ("hiss floor at fb 0.9: %.5f (%.1f dBFS)\n", tailPeak, 20.0 * std::log10 (tailPeak + 1e-9));
        CHECK (tailPeak < 0.03f, "hiss too loud");
    }

    // 4. host-synced LFO follows ppq
    {
        Lfo lfo; lfo.setShape (LfoShape::Ramp); lfo.reset();
        const float v = lfo.advanceTo (2.25 / 1.0); // quarter of the way through a cycle
        CHECK (std::abs (v - (-0.5f)) < 1e-4f, "ramp LFO phase lock (%f)", v);
    }

    std::printf (failures ? "\n%d FAILURE(S)\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
