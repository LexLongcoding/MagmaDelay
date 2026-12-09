// Magma Delay - variable-speed tape delay engine.
//
// The core follows the "analog" (orange) flavour of the Delay mode in the
// Warps Parasite firmware (Matthias Puech, built on Emilie Gillet's MIT-licensed
// Mutable Instruments Warps code):
//   * a tape loop with a write head and a read head; delay time comes from the
//     tape speed and the distance between the heads, so slow tape = long delay
//     with fewer "grains" per second (the signal degrades as it slows down),
//   * feedback path: hiss -> fixed high-pass -> low-pass whose cutoff tracks the
//     feedback amount -> gain fb*(2-fb)*1.1 -> biased soft saturation,
//   * one-pole glides on the head distance, so time changes warp pitch like tape.
// Added here: tempo sync, an assignable LFO, a tape-drive control, wow & flutter,
// and a lo-fi mode (lower tape rate, sample-and-hold heads, 9-bit tape, no
// anti-aliasing, narrower bandwidth, more hiss and wow).
//
// Header only; no JUCE dependency so it can be unit tested on its own.
#pragma once

#include "DspUtils.h"
#include "Lfo.h"

#include <array>
#include <vector>

namespace magma
{
struct EngineParams
{
    float timeSeconds = 0.4f;   // target delay time
    float feedback = 0.45f;     // 0..1
    float mix = 0.35f;          // 0..1 (equal-power dry/wet)
    float tape = 0.3f;          // 0..1 tape drive / saturation
    bool  lofi = false;
    float outputGain = 1.0f;    // linear

    // LFO amounts, -1..1 per target
    float modTime = 0.0f, modFeedback = 0.0f, modMix = 0.0f, modTape = 0.0f;

    int    lfoShape = 0;
    bool   lfoSync = false;
    float  lfoRateHz = 0.5f;
    double lfoBeatsPerCycle = 4.0;
};

struct HostTime
{
    bool   playing = false;   // transport running and ppq valid
    double bpm = 120.0;
    double ppq = 0.0;         // position at the first sample of the block
};

// Values the UI shows (modulated positions etc.)
struct ModSnapshot
{
    float lfo = 0.0f;         // -1..1
    float lfoPhase = 0.0f;    // 0..1
    float timeSeconds = 0.4f; // after LFO + wow
    float feedback = 0.0f, mix = 0.0f, tape = 0.0f;
};

class TapeDelayEngine
{
public:
    static constexpr int kControlInterval = 16;
    static constexpr int kTapeSize = 1 << 16;          // 65536 tape cells per channel
    static constexpr int kTapeMask = kTapeSize - 1;
    static constexpr float kMinTime = 0.005f;
    static constexpr float kMaxTime = 4.0f;

    void prepare (double newSampleRate)
    {
        fs = (float) newSampleRate;
        controlRate = fs / (float) kControlInterval;
        for (auto& t : tape) t.assign ((size_t) kTapeSize, 0.0f);

        timeSmooth.setTime (0.18f, controlRate);   // tape-style glide on time changes
        rateSmooth.setTime (0.35f, controlRate);   // lo-fi switch "slows the tape" over ~1/3 s
        trefSmooth.setTime (0.35f, controlRate);
        lofiSmooth.setTime (0.25f, controlRate);
        fbSmooth.setTime (0.02f, controlRate);
        mixSmooth.setTime (0.02f, controlRate);
        tapeSmooth.setTime (0.03f, controlRate);
        outSmooth.setTime (0.02f, controlRate);
        lfoSlew.setTime (0.003f, controlRate);

        reset();
    }

    void reset()
    {
        for (auto& t : tape) std::fill (t.begin(), t.end(), 0.0f);
        for (int c = 0; c < 2; ++c)
        {
            fbHp[c].reset(); fbLp[c].reset(); aa1[c].reset(); aa2[c].reset();
            headLp[c].reset(); headHp[c].reset();
            prevTapeIn[c] = 0.0f;
        }
        position = 0.0;
        nextWrite = 1;
        lfo.reset();
        flutter.reset();
        flutter.setShape (LfoShape::Drift);
        wowPhase = 0.0;
        needsInit = true;
    }

    // In-place stereo processing. left/right may point to the same buffer only if
    // you don't need independent channels (use a scratch buffer for mono).
    void process (float* left, float* right, int numSamples, const EngineParams& p, const HostTime& host) noexcept
    {
        if (needsInit)
            initialiseSmoothers (p);

        float* io[2] = { left, right };
        double sumIn = 0.0, sumWet = 0.0;
        float peakIn = 0.0f;

        lfo.setShape ((LfoShape) std::clamp (p.lfoShape, 0, (int) LfoShape::NumShapes - 1));
        const bool lofi = p.lofi;

        int done = 0;
        while (done < numSamples)
        {
            const int n = std::min (kControlInterval, numSamples - done);
            const ControlFrame target = computeControl (p, host, done, lofi);
            const float inv = 1.0f / (float) n;

            const double dS   = (target.speed - cur.speed) / n;
            const double dD   = (target.distance - cur.distance) / n;
            const float dFb   = (target.fbGain - cur.fbGain) * inv;
            const float dDry  = (target.dryGain - cur.dryGain) * inv;
            const float dWet  = (target.wetGain - cur.wetGain) * inv;
            const float dDrv  = (target.drive - cur.drive) * inv;
            const float dMk   = (target.makeup - cur.makeup) * inv;
            const float dOut  = (target.out - cur.out) * inv;
            const float hiss  = target.hiss;
            const float satBias = 0.1f;
            const float satOffset = softLimit (satBias);

            for (int i = 0; i < n; ++i)
            {
                cur.speed += dS; cur.distance += dD; cur.fbGain += dFb;
                cur.dryGain += dDry; cur.wetGain += dWet; cur.drive += dDrv;
                cur.makeup += dMk; cur.out += dOut;

                const int idx = done + i;
                const double readPos = position - cur.distance;
                const double readFloor = std::floor (readPos);
                const int64_t ri = (int64_t) readFloor;
                const float frac = (float) (readPos - readFloor);
                const float invDrive = 1.0f / cur.drive;

                float tapeIn[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float* buf = tape[(size_t) c].data();
                    const float x = io[c][idx];

                    // ---- read head
                    float wet;
                    if (lofi)
                        wet = buf[ri & kTapeMask]; // sample & hold head
                    else
                        wet = hermite4 (buf[(ri - 1) & kTapeMask], buf[ri & kTapeMask],
                                        buf[(ri + 1) & kTapeMask], buf[(ri + 2) & kTapeMask], frac);

                    // ---- feedback path (Warps "analog" flavour)
                    float f = wet + hiss * noise.next();
                    f = fbHp[c].highpass (f);
                    f = fbLp[c].lowpass (f);
                    f *= cur.fbGain;

                    float t = x + f;
                    if (! lofi)
                        t = aa2[c].lowpass (aa1[c].lowpass (t)); // band-limit before the slower tape

                    // biased soft saturation, unity small-signal gain inside the loop
                    t = (softClip (t * cur.drive + satBias) - satOffset) * invDrive;
                    tapeIn[c] = t;

                    // ---- playback (wet) path
                    // tape output stage: makeup gain then soft clip (keeps the wet bounded
                    // even when the LFO swings drive between record and playback)
                    float w = headLp[c].lowpass (headHp[c].highpass (wet)) * cur.makeup;
                    w = softClip (w * 0.8f) * 1.25f;
                    sumIn += (double) x * x;
                    sumWet += (double) w * w;
                    peakIn = std::max (peakIn, std::abs (x));

                    io[c][idx] = (x * cur.dryGain + w * cur.wetGain) * cur.out;
                }

                // ---- write head: lay down every tape cell the head passes this sample
                const double newPos = position + cur.speed;
                while ((double) nextWrite <= newPos)
                {
                    const float wf = (float) (((double) nextWrite - position) / cur.speed);
                    for (int c = 0; c < 2; ++c)
                    {
                        float v = lofi ? tapeIn[c] : prevTapeIn[c] + (tapeIn[c] - prevTapeIn[c]) * wf;
                        if (lofi)
                            v = std::round (v * 256.0f) * (1.0f / 256.0f); // 9-bit tape
                        tape[(size_t) c][(size_t) (nextWrite & kTapeMask)] = v;
                    }
                    ++nextWrite;
                }
                prevTapeIn[0] = tapeIn[0];
                prevTapeIn[1] = tapeIn[1];
                position = newPos;
            }

            cur = target; // remove any rounding drift
            done += n;
        }

        const double norm = 1.0 / std::max (1, 2 * numSamples);
        inputRms = (float) std::sqrt (sumIn * norm);
        wetRms = (float) std::sqrt (sumWet * norm);
        inputPeak = peakIn;
    }

    float getInputRms() const noexcept   { return inputRms; }
    float getWetRms() const noexcept     { return wetRms; }
    float getInputPeak() const noexcept  { return inputPeak; }
    const ModSnapshot& getModSnapshot() const noexcept { return snapshot; }

private:
    struct ControlFrame
    {
        double speed = 1.0, distance = 1000.0;
        float fbGain = 0.0f, dryGain = 1.0f, wetGain = 0.0f;
        float drive = 1.4f, makeup = 1.0f, out = 1.0f, hiss = 0.0f;
    };

    void initialiseSmoothers (const EngineParams& p)
    {
        const float lofiTarget = p.lofi ? 1.0f : 0.0f;
        timeSmooth.reset (std::log (std::clamp (p.timeSeconds, kMinTime, kMaxTime)));
        rateSmooth.reset (tapeRateFor (lofiTarget));
        trefSmooth.reset (tapeRefFor (lofiTarget));
        lofiSmooth.reset (lofiTarget);
        fbSmooth.reset (p.feedback);
        mixSmooth.reset (p.mix);
        tapeSmooth.reset (p.tape);
        outSmooth.reset (p.outputGain);
        lfoSlew.reset (0.0f);
        needsInit = false;
        cur = computeControl (p, HostTime{}, 0, p.lofi, true);
    }

    // Native tape sample rate: 48 kHz (or the host rate if lower) when clean,
    // 14 kHz in lo-fi. Delays longer than tRef slow the tape further.
    float tapeRateFor (float lofiAmt) const noexcept
    {
        const float hifi = std::min (fs, 48000.0f);
        return hifi + (14000.0f - hifi) * lofiAmt;
    }

    static float tapeRefFor (float lofiAmt) noexcept { return 1.2f + (0.45f - 1.2f) * lofiAmt; }

    ControlFrame computeControl (const EngineParams& p, const HostTime& host, int sampleOffset,
                                 bool lofi, bool noAdvance = false) noexcept
    {
        const float interval = noAdvance ? 0.0f : (float) kControlInterval;

        // ---- LFO
        float lfoValue;
        if (p.lfoSync)
        {
            const double beats = std::max (1.0e-3, p.lfoBeatsPerCycle);
            if (host.playing)
            {
                const double ppqNow = host.ppq + (double) sampleOffset / fs * host.bpm / 60.0;
                lfoValue = lfo.advanceTo (ppqNow / beats);
            }
            else
            {
                lfoValue = lfo.advanceBy (interval / fs * (host.bpm / 60.0) / beats);
            }
        }
        else
        {
            lfoValue = lfo.advanceBy (interval * p.lfoRateHz / fs);
        }
        lfoValue = lfoSlew.process (lfoValue);

        // ---- wow & flutter (subtle when clean, seasick in lo-fi)
        const float lofiAmt = lofiSmooth.process (lofi ? 1.0f : 0.0f);
        wowPhase += interval * 0.53 / fs;
        wowPhase -= std::floor (wowPhase);
        const float flut = flutter.advanceBy (interval * 6.1 / fs);
        const float wowDepth = 0.0007f + 0.0060f * lofiAmt;
        const float flutDepth = 0.0002f + 0.0018f * lofiAmt;
        const float wowFactor = 1.0f + wowDepth * std::sin (kTwoPi * (float) wowPhase) + flutDepth * flut;

        // ---- delay time -> tape speed + head distance
        const float tSm = std::exp (timeSmooth.process (std::log (std::clamp (p.timeSeconds, kMinTime, kMaxTime))));
        const float tMod = tSm * std::exp2 (lfoValue * p.modTime) * wowFactor;
        const float rate = rateSmooth.process (tapeRateFor (lofi ? 1.0f : 0.0f));
        const float tRef = trefSmooth.process (tapeRefFor (lofi ? 1.0f : 0.0f));

        const double baseSpeed = (double) rate / fs;  // tape cells per output sample (<= 1)
        ControlFrame f;
        if (tMod <= tRef)
        {
            f.speed = baseSpeed;
            f.distance = (double) tMod * rate;
        }
        else
        {
            f.speed = baseSpeed * (double) tRef / (double) tMod;
            f.distance = (double) tRef * rate;
        }
        f.speed = std::max (f.speed, 0.004);
        f.distance = std::clamp (f.distance, 4.0, (double) kTapeSize - 8.0);

        // ---- feedback / mix / tape drive
        const float fb   = std::clamp (fbSmooth.process (p.feedback) + lfoValue * p.modFeedback, 0.0f, 1.0f);
        const float mix  = std::clamp (mixSmooth.process (p.mix) + lfoValue * p.modMix, 0.0f, 1.0f);
        const float drv  = std::clamp (tapeSmooth.process (p.tape) + lfoValue * p.modTape, 0.0f, 1.0f);

        // Warps curve fb*(2-fb)*1.1 crosses unity loop gain at ~70% of the knob.
        // Rescale so the loop only starts to run away (into the saturator) above ~92%.
        const float u = fb * 0.7587f;
        f.fbGain = u * (2.0f - u) * 1.1f;
        f.dryGain = std::cos (mix * 0.5f * kPi);
        f.wetGain = std::sin (mix * 0.5f * kPi);
        f.drive = 1.4f * std::pow (10.0f, drv * 24.0f / 20.0f); // 0..+24 dB into the tape
        f.makeup = std::sqrt (f.drive / 1.4f);
        f.out = outSmooth.process (p.outputGain);
        f.hiss = 0.0006f + 0.0030f * lofiAmt;

        // ---- filters (updated at control rate)
        const float writeRate = (float) f.speed * fs;
        const float fbCut = std::max (600.0f, fb * 8000.0f) * (1.0f - 0.45f * lofiAmt);
        const float aaCut = std::min (0.45f * writeRate, 0.45f * fs);
        const float headCut = 15000.0f + (4200.0f - 15000.0f) * lofiAmt;
        const float headHpCut = 30.0f + 190.0f * lofiAmt;
        for (int c = 0; c < 2; ++c)
        {
            fbHp[c].set (77.0f, fs);
            fbLp[c].set (fbCut, fs);
            aa1[c].set (aaCut, fs, 0.54f);
            aa2[c].set (aaCut, fs, 1.31f);
            headLp[c].set (headCut, fs);
            headHp[c].set (headHpCut, fs);
        }

        snapshot.lfo = lfoValue;
        snapshot.lfoPhase = (float) lfo.getPhase();
        snapshot.timeSeconds = tMod;
        snapshot.feedback = fb;
        snapshot.mix = mix;
        snapshot.tape = drv;
        return f;
    }

    float fs = 48000.0f, controlRate = 3000.0f;
    std::array<std::vector<float>, 2> tape;
    double position = 0.0;
    int64_t nextWrite = 1;
    float prevTapeIn[2] {};

    Svf fbHp[2], fbLp[2], aa1[2], aa2[2], headLp[2], headHp[2];
    OnePole timeSmooth, rateSmooth, trefSmooth, lofiSmooth, fbSmooth, mixSmooth, tapeSmooth, outSmooth, lfoSlew;
    Lfo lfo, flutter;
    double wowPhase = 0.0;
    Noise noise { 0xC0FFEEu };

    ControlFrame cur;
    bool needsInit = true;
    ModSnapshot snapshot;
    float inputRms = 0.0f, wetRms = 0.0f, inputPeak = 0.0f;
};

} // namespace magma
