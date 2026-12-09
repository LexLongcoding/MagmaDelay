#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/MagmaLookAndFeel.h"
#include "ui/LavaLamp.h"
#include "ui/LfoDisplay.h"

class MagmaDelayAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MagmaDelayAudioProcessorEditor (MagmaDelayAudioProcessor&);
    ~MagmaDelayAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    LavaLamp& getLamp() noexcept { return lamp; } // used by the preview renderer

    static constexpr int baseWidth = 960, baseHeight = 600;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider&, const char* paramId, juce::Colour accent, bool bipolar = false);
    void setupToggle (juce::TextButton&, const juce::String& text, juce::Colour accent);
    void renderBackground();
    void updateModRing (juce::Slider&, float modPos);

    MagmaDelayAudioProcessor& processor;
    MagmaLookAndFeel lnf;

    juce::Slider timeKnob, feedbackKnob, mixKnob, tapeKnob, outputKnob;
    juce::Slider rateKnob, modTimeKnob, modFeedbackKnob, modMixKnob, modTapeKnob;
    juce::TextButton timeSyncButton, lfoSyncButton, lofiButton;
    juce::ComboBox timeDivBox, lfoDivBox, shapeBox;
    LavaLamp lamp;
    LfoDisplay lfoScope;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<ComboAttachment>> comboAttachments;

    struct Caption { juce::String text; juce::Rectangle<int> area; };
    std::vector<Caption> captions;
    juce::Rectangle<int> leftPanel, rightPanel, titleArea;
    juce::Image background;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MagmaDelayAudioProcessorEditor)
};
