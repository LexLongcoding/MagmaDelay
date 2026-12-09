// Magma Delay - neon / black-light look and feel
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace MagmaColours
{
inline const juce::Colour ink        { 0xff0a0414 };
inline const juce::Colour panel      { 0xc80c0618 };
inline const juce::Colour magma      { 0xffff5a1f };
inline const juce::Colour hotPink    { 0xffff2bd6 };
inline const juce::Colour uvViolet   { 0xffa14bff };
inline const juce::Colour cyan       { 0xff19f0ff };
inline const juce::Colour acid       { 0xffc6ff1a };
inline const juce::Colour amber      { 0xffffc21a };
inline const juce::Colour text       { 0xffefe6ff };
} // namespace MagmaColours

// Slider/button properties understood by the look and feel:
//   "accent"   : int ARGB colour
//   "bipolar"  : bool, value arc grows from 12 o'clock
//   "modPos"   : float 0..1 modulated position (ring + dot), < 0 hides it
class MagmaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MagmaLookAndFeel();

    static void setAccent (juce::Component& c, juce::Colour colour);
    static juce::Colour getAccent (const juce::Component& c, juce::Colour fallback = MagmaColours::hotPink);
    static juce::Font font (float height, bool bold = true);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isHighlighted, bool isDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    juce::Label* createSliderTextBox (juce::Slider&) override;
};
