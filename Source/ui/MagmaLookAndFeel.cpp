#include "MagmaLookAndFeel.h"

using namespace juce;

MagmaLookAndFeel::MagmaLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, MagmaColours::text.withAlpha (0.85f));
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, MagmaColours::hotPink.withAlpha (0.4f));
    setColour (Label::textColourId, MagmaColours::text);
    setColour (TextEditor::textColourId, MagmaColours::text);
    setColour (TextEditor::backgroundColourId, MagmaColours::ink);
    setColour (TextEditor::highlightColourId, MagmaColours::hotPink.withAlpha (0.4f));
    setColour (CaretComponent::caretColourId, MagmaColours::cyan);
    setColour (ComboBox::textColourId, MagmaColours::text);
    setColour (ComboBox::backgroundColourId, MagmaColours::ink);
    setColour (ComboBox::outlineColourId, MagmaColours::uvViolet);
    setColour (ComboBox::arrowColourId, MagmaColours::cyan);
    setColour (PopupMenu::backgroundColourId, Colour (0xf00d0620));
    setColour (PopupMenu::textColourId, MagmaColours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, MagmaColours::hotPink.withAlpha (0.55f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::textColourOffId, MagmaColours::text);
    setColour (TextButton::textColourOnId, MagmaColours::ink);
}

void MagmaLookAndFeel::setAccent (Component& c, Colour colour)
{
    c.getProperties().set ("accent", (int) colour.getARGB());
}

Colour MagmaLookAndFeel::getAccent (const Component& c, Colour fallback)
{
    const auto& props = c.getProperties();
    return props.contains ("accent") ? Colour ((uint32) (int) props["accent"]) : fallback;
}

Font MagmaLookAndFeel::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

static void strokeGlow (Graphics& g, const Path& p, Colour c, float width)
{
    g.setColour (c.withAlpha (0.10f));
    g.strokePath (p, PathStrokeType (width * 3.2f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (c.withAlpha (0.22f));
    g.strokePath (p, PathStrokeType (width * 1.9f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (c);
    g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
}

void MagmaLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float startAngle, float endAngle, Slider& slider)
{
    const auto accent = getAccent (slider);
    const auto bounds = Rectangle<int> (x, y, width, height).toFloat();
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 2.0f;
    const auto centre = bounds.getCentre();
    const float lineW = jmax (2.0f, radius * 0.09f);
    const float arcR = radius - lineW * 1.6f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = slider.isEnabled();

    // track
    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::white.withAlpha (0.09f));
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        strokeGlow (g, value, enabled ? accent : accent.withSaturation (0.2f), lineW);
    }

    // knob body
    const float bodyR = arcR - lineW * 1.8f;
    ColourGradient body (Colour (0xff2a1d40), centre.x - bodyR * 0.4f, centre.y - bodyR * 0.6f,
                         Colour (0xff07040d), centre.x + bodyR * 0.5f, centre.y + bodyR * 0.8f, true);
    g.setGradientFill (body);
    g.fillEllipse (Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
    g.setColour (accent.withAlpha (0.35f));
    g.drawEllipse (Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre), 1.0f);

    // pointer
    Path pointer;
    const auto pIn = centre.getPointOnCircumference (bodyR * 0.30f, angle);
    const auto pOut = centre.getPointOnCircumference (bodyR * 0.86f, angle);
    pointer.startNewSubPath (pIn);
    pointer.lineTo (pOut);
    strokeGlow (g, pointer, accent.brighter (0.3f), jmax (1.5f, lineW * 0.75f));

    // modulation ring: thin arc from the set value to the live modulated value
    const float modPos = (float) slider.getProperties().getWithDefault ("modPos", -1.0f);
    if (modPos >= 0.0f)
    {
        const float modAngle = startAngle + jlimit (0.0f, 1.0f, modPos) * (endAngle - startAngle);
        const float ringR = radius - lineW * 0.2f;
        if (std::abs (modAngle - angle) > 0.005f)
        {
            Path ring;
            ring.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, jmin (angle, modAngle), jmax (angle, modAngle), true);
            g.setColour (Colours::white.withAlpha (0.55f));
            g.strokePath (ring, PathStrokeType (jmax (1.2f, lineW * 0.45f), PathStrokeType::curved, PathStrokeType::rounded));
        }
        const auto dot = centre.getPointOnCircumference (ringR, modAngle);
        g.setColour (Colours::white.withAlpha (0.25f));
        g.fillEllipse (Rectangle<float> (lineW * 2.6f, lineW * 2.6f).withCentre (dot));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (lineW * 1.2f, lineW * 1.2f).withCentre (dot));
    }
}

void MagmaLookAndFeel::drawButtonBackground (Graphics& g, Button& button, const Colour&, bool isHighlighted, bool isDown)
{
    const auto accent = getAccent (button, MagmaColours::cyan);
    auto r = button.getLocalBounds().toFloat().reduced (2.0f);
    const float corner = r.getHeight() * 0.5f;
    const bool on = button.getToggleState();

    if (on)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.08f * (float) (4 - i)));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.5f), corner + (float) i * 1.5f);
        }
        ColourGradient grad (accent.brighter (0.35f), r.getX(), r.getY(), accent.darker (0.25f), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, corner);
    }
    else
    {
        g.setColour (MagmaColours::ink.withAlpha (0.85f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (accent.withAlpha (isHighlighted ? 0.9f : 0.55f));
        g.drawRoundedRectangle (r, corner, 1.3f);
    }
    if (isDown)
    {
        g.setColour (Colours::white.withAlpha (0.15f));
        g.fillRoundedRectangle (r, corner);
    }
}

void MagmaLookAndFeel::drawButtonText (Graphics& g, TextButton& button, bool, bool)
{
    const auto accent = getAccent (button, MagmaColours::cyan);
    const bool on = button.getToggleState();
    g.setFont (font ((float) button.getHeight() * 0.44f));
    g.setColour (on ? MagmaColours::ink : accent.brighter (0.2f));
    g.drawText (button.getButtonText(), button.getLocalBounds(), Justification::centred, false);
}

void MagmaLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    const auto accent = getAccent (box, MagmaColours::uvViolet);
    auto r = Rectangle<int> (0, 0, width, height).toFloat().reduced (1.5f);
    const float corner = r.getHeight() * 0.5f;
    g.setColour (MagmaColours::ink.withAlpha (0.88f));
    g.fillRoundedRectangle (r, corner);
    g.setColour (accent.withAlpha (box.isMouseOver (true) ? 1.0f : 0.7f));
    g.drawRoundedRectangle (r, corner, 1.3f);

    const float s = r.getHeight() * 0.18f;
    const float ax = r.getRight() - corner - s * 0.5f;
    const float ay = r.getCentreY();
    Path arrow;
    arrow.addTriangle (ax - s, ay - s * 0.5f, ax + s, ay - s * 0.5f, ax, ay + s * 0.7f);
    g.setColour (accent.brighter (0.4f));
    g.fillPath (arrow);
}

Font MagmaLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return font ((float) box.getHeight() * 0.5f);
}

void MagmaLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    const int h = box.getHeight();
    label.setBounds (h / 2, 1, box.getWidth() - h - h / 2, h - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centred);
}

Font MagmaLookAndFeel::getPopupMenuFont()
{
    return font (15.0f, false);
}

Label* MagmaLookAndFeel::createSliderTextBox (Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (font (jmax (11.0f, (float) slider.getTextBoxHeight() * 0.7f), false));
    l->setJustificationType (Justification::centred);
    return l;
}
