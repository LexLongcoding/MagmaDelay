// Magma Delay - audio-reactive lava lamp
//
// Wax blobs are metaballs heated at the bottom of the lamp: input level adds heat
// (faster, more agitated wax, red/orange colours), the delay's wet output swells the
// blobs and pushes them toward hot yellow, and input transients release bubbles.
//
// Cost: the metaball field is evaluated on a small grid (96 x 160 cells) and drawn
// upscaled with bilinear filtering, at 30 fps. That is a few hundred thousand
// multiply-adds per frame on the message thread, nothing on the audio thread.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"

class LavaLamp : public juce::Component, private juce::Timer
{
public:
    explicit LavaLamp (MagmaMeters& meters);
    ~LavaLamp() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For previews/tests: drive the lamp without audio.
    void simulate (float seconds, float inputLevel, float wetLevel, bool transients);

private:
    struct Blob
    {
        float x, y;     // x: 0..1 across the glass width, y: 0..1 top to bottom
        float vx, vy;
        float r;        // radius in glass-width units
        float temp;     // 0 cold .. 1 hot
        float phase;
    };

    struct Bubble
    {
        float x, y, vy, r, wobble, life;
    };

    void timerCallback() override;
    void step (float dt, float inRms, float wetRms, float peak);
    void spawnBubbles (int count);
    void renderField();
    void buildGeometry();
    float halfWidthAt (float y) const noexcept; // inner half-width of glass, glass-width units

    juce::Colour waxColour (float temp) const;

    MagmaMeters& meters;
    std::vector<Blob> blobs;
    std::vector<Bubble> bubbles;
    juce::Random rng { 0x1A7A };

    juce::Image field;
    int gridW = 96, gridH = 160;

    juce::Path glass, cap, baseUpper, baseLower;
    juce::Rectangle<float> glassBox;
    float unit = 1.0f;

    float heat = 0.0f, wet = 0.0f, slowPeak = 0.0f, cooldown = 0.0f, clock = 0.0f;
    double lastTick = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LavaLamp)
};
