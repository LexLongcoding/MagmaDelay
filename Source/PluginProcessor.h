#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/TapeDelayEngine.h"
#include "Parameters.h"

// Lock-free values the audio thread publishes for the UI (lava lamp, mod rings).
struct MagmaMeters
{
    std::atomic<float> inputRms { 0.0f }, wetRms { 0.0f };
    std::atomic<float> inputPeak { 0.0f };      // max since the UI last read it
    std::atomic<float> lfo { 0.0f }, lfoPhase { 0.0f };
    std::atomic<float> modTimeMs { 400.0f }, modFeedback { 0.0f }, modMix { 0.0f }, modTape { 0.0f };

    void pushPeak (float p) noexcept
    {
        float cur = inputPeak.load (std::memory_order_relaxed);
        while (p > cur && ! inputPeak.compare_exchange_weak (cur, p, std::memory_order_relaxed)) {}
    }
};

class MagmaDelayAudioProcessor : public juce::AudioProcessor
{
public:
    MagmaDelayAudioProcessor();
    ~MagmaDelayAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    MagmaMeters meters;

private:
    magma::TapeDelayEngine engine;
    juce::AudioBuffer<float> scratch;

    std::atomic<float>* pTime = nullptr;     std::atomic<float>* pTimeSync = nullptr;
    std::atomic<float>* pTimeDiv = nullptr;  std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pMix = nullptr;      std::atomic<float>* pTape = nullptr;
    std::atomic<float>* pLofi = nullptr;     std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pLfoRate = nullptr;  std::atomic<float>* pLfoSync = nullptr;
    std::atomic<float>* pLfoDiv = nullptr;   std::atomic<float>* pLfoShape = nullptr;
    std::atomic<float>* pModTime = nullptr;  std::atomic<float>* pModFeedback = nullptr;
    std::atomic<float>* pModMix = nullptr;   std::atomic<float>* pModTape = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MagmaDelayAudioProcessor)
};
