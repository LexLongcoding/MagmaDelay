// Magma Delay - small LFO scope: draws the selected shape and a dot riding it
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"

class LfoDisplay : public juce::Component
{
public:
    LfoDisplay (MagmaMeters& m, juce::AudioProcessorValueTreeState& state) : meters (m), apvts (state) {}

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (Colour (0xcc07030f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Colour (0xffa14bff).withAlpha (0.5f));
        g.drawRoundedRectangle (r, 8.0f, 1.0f);

        const auto inner = r.reduced (8.0f, 7.0f);
        const int shape = (int) apvts.getRawParameterValue ("lfoShape")->load();
        auto yFor = [&] (float phase)
        {
            float v = 0.0f;
            switch (shape)
            {
                case 0: v = std::sin (MathConstants<float>::twoPi * phase); break;
                case 1: v = phase < 0.25f ? 4.0f * phase : (phase < 0.75f ? 2.0f - 4.0f * phase : 4.0f * phase - 4.0f); break;
                case 2: v = 2.0f * phase - 1.0f; break;
                case 3: v = phase < 0.5f ? 1.0f : -1.0f; break;
                case 4: { const float steps[] = { 0.6f, -0.3f, 0.9f, -0.8f, 0.1f, -0.5f }; v = steps[jlimit (0, 5, (int) (phase * 6.0f))]; break; }
                default: v = 0.6f * std::sin (MathConstants<float>::twoPi * phase * 1.3f) * std::cos (phase * 4.1f); break;
            }
            return inner.getCentreY() - v * inner.getHeight() * 0.45f;
        };

        Path wave;
        for (int i = 0; i <= 96; ++i)
        {
            const float ph = (float) i / 96.0f;
            const float x = inner.getX() + ph * inner.getWidth();
            if (i == 0) wave.startNewSubPath (x, yFor (ph)); else wave.lineTo (x, yFor (ph));
        }
        g.setColour (Colour (0xff19f0ff).withAlpha (0.18f));
        g.strokePath (wave, PathStrokeType (5.0f));
        g.setColour (Colour (0xff19f0ff).withAlpha (0.85f));
        g.strokePath (wave, PathStrokeType (1.6f));

        const float phase = meters.lfoPhase.load();
        const float x = inner.getX() + phase * inner.getWidth();
        const float y = inner.getCentreY() - meters.lfo.load() * inner.getHeight() * 0.45f;
        g.setColour (Colour (0xffff2bd6).withAlpha (0.3f));
        g.fillEllipse (Rectangle<float> (14.0f, 14.0f).withCentre ({ x, y }));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ x, y }));
    }

private:
    MagmaMeters& meters;
    juce::AudioProcessorValueTreeState& apvts;
};
