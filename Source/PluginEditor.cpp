#include "PluginEditor.h"
#include "ui/UVPoster.h"

using namespace juce;

MagmaDelayAudioProcessorEditor::MagmaDelayAudioProcessorEditor (MagmaDelayAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), lamp (p.meters), lfoScope (p.meters, p.apvts)
{
    setLookAndFeel (&lnf);

    setupKnob (timeKnob,        ParamIDs::time,        MagmaColours::cyan);
    setupKnob (feedbackKnob,    ParamIDs::feedback,    MagmaColours::hotPink);
    setupKnob (mixKnob,         ParamIDs::mix,         MagmaColours::uvViolet);
    setupKnob (tapeKnob,        ParamIDs::tape,        MagmaColours::magma);
    setupKnob (outputKnob,      ParamIDs::output,      MagmaColours::amber);
    setupKnob (rateKnob,        ParamIDs::lfoRate,     MagmaColours::acid);
    setupKnob (modTimeKnob,     ParamIDs::modTime,     MagmaColours::cyan, true);
    setupKnob (modFeedbackKnob, ParamIDs::modFeedback, MagmaColours::hotPink, true);
    setupKnob (modMixKnob,      ParamIDs::modMix,      MagmaColours::uvViolet, true);
    setupKnob (modTapeKnob,     ParamIDs::modTape,     MagmaColours::magma, true);

    setupToggle (timeSyncButton, "SYNC", MagmaColours::cyan);
    setupToggle (lfoSyncButton, "SYNC", MagmaColours::acid);
    setupToggle (lofiButton, "LO-FI", MagmaColours::amber);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::timeSync, timeSyncButton));
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::lfoSync, lfoSyncButton));
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::lofi, lofiButton));

    auto setupCombo = [this, &p] (ComboBox& box, const StringArray& items, const char* id, Colour accent)
    {
        box.addItemList (items, 1);
        MagmaLookAndFeel::setAccent (box, accent);
        addAndMakeVisible (box);
        comboAttachments.push_back (std::make_unique<ComboAttachment> (p.apvts, id, box));
    };
    setupCombo (timeDivBox, Divisions::names (Divisions::delay), ParamIDs::timeDiv, MagmaColours::cyan);
    setupCombo (lfoDivBox, Divisions::names (Divisions::lfo), ParamIDs::lfoDiv, MagmaColours::acid);
    setupCombo (shapeBox, Divisions::lfoShapeNames(), ParamIDs::lfoShape, MagmaColours::acid);

    addAndMakeVisible (lfoScope);
    addAndMakeVisible (lamp);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);

    timerCallback();
    startTimerHz (30);
}

MagmaDelayAudioProcessorEditor::~MagmaDelayAudioProcessorEditor()
{
    stopTimer();
    sliderAttachments.clear();
    buttonAttachments.clear();
    comboAttachments.clear();
    setLookAndFeel (nullptr);
}

void MagmaDelayAudioProcessorEditor::setupKnob (Slider& s, const char* paramId, Colour accent, bool bipolar)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    MagmaLookAndFeel::setAccent (s, accent);
    s.getProperties().set ("bipolar", bipolar);
    addAndMakeVisible (s);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (processor.apvts, paramId, s));
    if (auto* param = processor.apvts.getParameter (paramId))
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void MagmaDelayAudioProcessorEditor::setupToggle (TextButton& b, const String& text, Colour accent)
{
    b.setButtonText (text);
    b.setClickingTogglesState (true);
    MagmaLookAndFeel::setAccent (b, accent);
    addAndMakeVisible (b);
}

void MagmaDelayAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    auto R = [s] (float x, float y, float w, float h)
    {
        return Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt();
    };
    const int textH = roundToInt (18.0f * s);
    for (auto* k : { &timeKnob, &feedbackKnob, &mixKnob, &tapeKnob, &outputKnob, &rateKnob,
                     &modTimeKnob, &modFeedbackKnob, &modMixKnob, &modTapeKnob })
        k->setTextBoxStyle (Slider::TextBoxBelow, false, roundToInt (84.0f * s), textH);

    captions.clear();
    auto caption = [&] (const String& t, float x, float y, float w) { captions.push_back ({ t, R (x, y, w, 16) }); };

    titleArea = R (300, 10, 360, 46);
    leftPanel = R (22, 70, 320, 510);
    rightPanel = R (618, 70, 320, 510);

    // ---- tape panel
    caption ("TIME", 42, 108, 130);         timeKnob.setBounds (R (42, 124, 130, 140));
    caption ("FEEDBACK", 192, 108, 130);    feedbackKnob.setBounds (R (192, 124, 130, 140));
    timeSyncButton.setBounds (R (40, 270, 58, 26));
    timeDivBox.setBounds (R (102, 270, 76, 26));
    caption ("MIX", 42, 306, 130);          mixKnob.setBounds (R (42, 322, 130, 140));
    caption ("TAPE", 192, 306, 130);        tapeKnob.setBounds (R (192, 322, 130, 140));
    lofiButton.setBounds (R (46, 498, 136, 44));
    caption ("OUTPUT", 212, 476, 100);      outputKnob.setBounds (R (217, 490, 90, 86));

    // ---- LFO panel
    caption ("RATE", 638, 108, 130);        rateKnob.setBounds (R (638, 124, 130, 140));
    caption ("SHAPE", 788, 108, 130);       shapeBox.setBounds (R (790, 128, 128, 28));
    lfoScope.setBounds (R (788, 166, 132, 84));
    lfoSyncButton.setBounds (R (636, 270, 58, 26));
    lfoDivBox.setBounds (R (698, 270, 76, 26));
    caption ("> TIME", 648, 312, 110);      modTimeKnob.setBounds (R (648, 328, 110, 116));
    caption ("> FEEDBACK", 798, 312, 110);  modFeedbackKnob.setBounds (R (798, 328, 110, 116));
    caption ("> MIX", 648, 446, 110);       modMixKnob.setBounds (R (648, 462, 110, 116));
    caption ("> TAPE", 798, 446, 110);      modTapeKnob.setBounds (R (798, 462, 110, 116));

    lamp.setBounds (R (342, 52, 276, 546));
    renderBackground();
}

void MagmaDelayAudioProcessorEditor::renderBackground()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0)
        return;
    const float s = (float) w / (float) baseWidth;

    background = UVPoster::render (w, h);
    Graphics g (background);

    auto drawPanel = [&] (Rectangle<int> area, const String& title, Colour a, Colour b)
    {
        const auto r = area.toFloat();
        const float corner = 18.0f * s;
        g.setColour (MagmaColours::panel);
        g.fillRoundedRectangle (r, corner);
        for (int i = 3; i >= 1; --i)
        {
            g.setGradientFill (ColourGradient (a.withAlpha (0.10f), r.getX(), r.getY(), b.withAlpha (0.10f), r.getRight(), r.getBottom(), false));
            g.drawRoundedRectangle (r.expanded ((float) i * 1.5f * s), corner + (float) i * s, 2.0f * s);
        }
        g.setGradientFill (ColourGradient (a, r.getX(), r.getY(), b, r.getRight(), r.getBottom(), false));
        g.drawRoundedRectangle (r, corner, 1.6f * s);

        const auto header = Rectangle<float> (r.getX(), r.getY() + 8.0f * s, r.getWidth(), 22.0f * s);
        g.setFont (MagmaLookAndFeel::font (15.0f * s).withExtraKerningFactor (0.35f));
        g.setColour (a.withAlpha (0.35f));
        g.drawText (title, header.translated (0.0f, 1.0f * s), Justification::centred);
        g.setColour (MagmaColours::text);
        g.drawText (title, header, Justification::centred);
    };
    drawPanel (leftPanel, "TAPE ECHO", MagmaColours::magma, MagmaColours::hotPink);
    drawPanel (rightPanel, "MODULATION", MagmaColours::acid, MagmaColours::cyan);

    g.setFont (MagmaLookAndFeel::font (12.0f * s).withExtraKerningFactor (0.18f));
    for (auto& c : captions)
    {
        g.setColour (MagmaColours::text.withAlpha (0.82f));
        g.drawText (c.text, c.area, Justification::centred);
    }

    // title with a molten glow
    {
        const auto t = titleArea.toFloat();
        ColourGradient shade (Colours::black.withAlpha (0.7f), t.getCentreX(), t.getCentreY(),
                              Colours::black.withAlpha (0.0f), t.getCentreX() + t.getWidth() * 0.62f, t.getCentreY(), true);
        g.setGradientFill (shade);
        g.fillEllipse (t.expanded (t.getWidth() * 0.12f, t.getHeight() * 0.35f));
        g.setFont (MagmaLookAndFeel::font (38.0f * s).withExtraKerningFactor (0.22f));
        for (int i = 6; i >= 1; --i)
        {
            g.setColour (MagmaColours::magma.withAlpha (0.06f));
            const float o = (float) i * 1.6f * s;
            for (auto d : { Point<float> (o, 0), Point<float> (-o, 0), Point<float> (0, o), Point<float> (0, -o) })
                g.drawText ("MAGMA DELAY", t.translated (d.x, d.y), Justification::centred);
        }
        g.setGradientFill (ColourGradient (Colour (0xffffe14d), t.getX(), t.getY(), MagmaColours::hotPink, t.getX(), t.getBottom(), false));
        g.drawText ("MAGMA DELAY", t, Justification::centred);
    }
}

void MagmaDelayAudioProcessorEditor::paint (Graphics& g)
{
    if (background.isValid())
        g.drawImageAt (background, 0, 0);
    else
        g.fillAll (MagmaColours::ink);
}

void MagmaDelayAudioProcessorEditor::updateModRing (Slider& s, float modPos)
{
    const float old = (float) s.getProperties().getWithDefault ("modPos", -1.0f);
    if (std::abs (old - modPos) > 0.002f)
    {
        s.getProperties().set ("modPos", modPos);
        s.repaint();
    }
}

void MagmaDelayAudioProcessorEditor::timerCallback()
{
    auto& apvts = processor.apvts;
    auto& m = processor.meters;
    const bool timeSync = apvts.getRawParameterValue (ParamIDs::timeSync)->load() > 0.5f;
    const bool lfoSync = apvts.getRawParameterValue (ParamIDs::lfoSync)->load() > 0.5f;

    timeKnob.setEnabled (! timeSync);
    timeKnob.setAlpha (timeSync ? 0.35f : 1.0f);
    timeDivBox.setEnabled (timeSync);
    timeDivBox.setAlpha (timeSync ? 1.0f : 0.4f);
    rateKnob.setEnabled (! lfoSync);
    rateKnob.setAlpha (lfoSync ? 0.35f : 1.0f);
    lfoDivBox.setEnabled (lfoSync);
    lfoDivBox.setAlpha (lfoSync ? 1.0f : 0.4f);

    auto depth = [&] (const char* id) { return std::abs (apvts.getRawParameterValue (id)->load()) > 0.001f; };

    float timePos = -1.0f;
    if (! timeSync && depth (ParamIDs::modTime))
        if (auto* param = apvts.getParameter (ParamIDs::time))
            timePos = param->convertTo0to1 (jlimit (5.0f, 4000.0f, m.modTimeMs.load()));
    updateModRing (timeKnob, timePos);
    updateModRing (feedbackKnob, depth (ParamIDs::modFeedback) ? m.modFeedback.load() : -1.0f);
    updateModRing (mixKnob, depth (ParamIDs::modMix) ? m.modMix.load() : -1.0f);
    updateModRing (tapeKnob, depth (ParamIDs::modTape) ? m.modTape.load() : -1.0f);

    lfoScope.repaint();
}
