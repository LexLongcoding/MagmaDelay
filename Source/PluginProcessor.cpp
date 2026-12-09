#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String percent (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
juce::String bipolarPercent (float v, int)
{
    const int p = juce::roundToInt (v * 100.0f);
    return (p > 0 ? "+" : "") + juce::String (p) + " %";
}
} // namespace

MagmaDelayAudioProcessor::MagmaDelayAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MagmaDelay", createParameterLayout())
{
    pTime        = apvts.getRawParameterValue (ParamIDs::time);
    pTimeSync    = apvts.getRawParameterValue (ParamIDs::timeSync);
    pTimeDiv     = apvts.getRawParameterValue (ParamIDs::timeDiv);
    pFeedback    = apvts.getRawParameterValue (ParamIDs::feedback);
    pMix         = apvts.getRawParameterValue (ParamIDs::mix);
    pTape        = apvts.getRawParameterValue (ParamIDs::tape);
    pLofi        = apvts.getRawParameterValue (ParamIDs::lofi);
    pOutput      = apvts.getRawParameterValue (ParamIDs::output);
    pLfoRate     = apvts.getRawParameterValue (ParamIDs::lfoRate);
    pLfoSync     = apvts.getRawParameterValue (ParamIDs::lfoSync);
    pLfoDiv      = apvts.getRawParameterValue (ParamIDs::lfoDiv);
    pLfoShape    = apvts.getRawParameterValue (ParamIDs::lfoShape);
    pModTime     = apvts.getRawParameterValue (ParamIDs::modTime);
    pModFeedback = apvts.getRawParameterValue (ParamIDs::modFeedback);
    pModMix      = apvts.getRawParameterValue (ParamIDs::modMix);
    pModTape     = apvts.getRawParameterValue (ParamIDs::modTape);
}

juce::AudioProcessorValueTreeState::ParameterLayout MagmaDelayAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    NormalisableRange<float> timeRange (5.0f, 4000.0f);
    timeRange.setSkewForCentre (400.0f);
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::time, 1 }, "Time", timeRange, 380.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) {
            return v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s";
        })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::timeSync, 1 }, "Time Sync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::timeDiv, 1 }, "Time Division",
                                                        Divisions::names (Divisions::delay), 7 /* 1/8 D */));

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction (percent);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::feedback, 1 }, "Feedback",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.45f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tape, 1 }, "Tape Saturation",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.25f, pct));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::lofi, 1 }, "Lo-Fi", false));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::output, 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) {
            return (v > 0.05f ? "+" : "") + String (v, 1) + " dB";
        })));

    NormalisableRange<float> rateRange (0.02f, 20.0f);
    rateRange.setSkewForCentre (1.0f);
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::lfoRate, 1 }, "LFO Rate", rateRange, 0.5f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) {
            return String (v, v < 1.0f ? 2 : 1) + " Hz";
        })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::lfoSync, 1 }, "LFO Sync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lfoDiv, 1 }, "LFO Division",
                                                        Divisions::names (Divisions::lfo), 3 /* 1 bar */));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lfoShape, 1 }, "LFO Shape",
                                                        Divisions::lfoShapeNames(), 0));

    auto bip = AudioParameterFloatAttributes().withStringFromValueFunction (bipolarPercent);
    const NormalisableRange<float> depthRange (-1.0f, 1.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modTime, 1 }, "LFO > Time", depthRange, 0.0f, bip));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modFeedback, 1 }, "LFO > Feedback", depthRange, 0.0f, bip));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modMix, 1 }, "LFO > Mix", depthRange, 0.0f, bip));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::modTape, 1 }, "LFO > Tape", depthRange, 0.0f, bip));

    return layout;
}

bool MagmaDelayAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return in.size() <= out.size();
}

void MagmaDelayAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    scratch.setSize (1, juce::jmax (1, samplesPerBlock), false, true, false);
}

void MagmaDelayAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (n == 0 || numOut == 0)
        return;

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);
    if (numIn == 1 && numOut == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // ---- host transport
    magma::HostTime host;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                host.bpm = juce::jlimit (20.0, 999.0, *bpm);
            if (auto ppq = pos->getPpqPosition())
            {
                host.ppq = *ppq;
                host.playing = pos->getIsPlaying();
            }
        }
    }

    // ---- parameters
    magma::EngineParams p;
    if (pTimeSync->load() > 0.5f)
        p.timeSeconds = (float) (Divisions::beatsAt (Divisions::delay, (int) pTimeDiv->load()) * 60.0 / host.bpm);
    else
        p.timeSeconds = pTime->load() * 0.001f;
    p.timeSeconds = juce::jlimit (magma::TapeDelayEngine::kMinTime, magma::TapeDelayEngine::kMaxTime, p.timeSeconds);
    p.feedback = pFeedback->load();
    p.mix = pMix->load();
    p.tape = pTape->load();
    p.lofi = pLofi->load() > 0.5f;
    p.outputGain = juce::Decibels::decibelsToGain (pOutput->load());
    p.modTime = pModTime->load();
    p.modFeedback = pModFeedback->load();
    p.modMix = pModMix->load();
    p.modTape = pModTape->load();
    p.lfoShape = (int) pLfoShape->load();
    p.lfoSync = pLfoSync->load() > 0.5f;
    p.lfoRateHz = pLfoRate->load();
    p.lfoBeatsPerCycle = Divisions::beatsAt (Divisions::lfo, (int) pLfoDiv->load());

    // ---- process (engine is always stereo; mono output uses a scratch right channel)
    float* left = buffer.getWritePointer (0);
    float* right = nullptr;
    if (numOut > 1)
    {
        right = buffer.getWritePointer (1);
    }
    else
    {
        if (scratch.getNumSamples() < n)
            scratch.setSize (1, n, false, false, true);
        scratch.copyFrom (0, 0, buffer, 0, 0, n);
        right = scratch.getWritePointer (0);
    }
    engine.process (left, right, n, p, host);

    // ---- publish meters for the UI
    meters.inputRms.store (engine.getInputRms(), std::memory_order_relaxed);
    meters.wetRms.store (engine.getWetRms(), std::memory_order_relaxed);
    meters.pushPeak (engine.getInputPeak());
    const auto& snap = engine.getModSnapshot();
    meters.lfo.store (snap.lfo, std::memory_order_relaxed);
    meters.lfoPhase.store (snap.lfoPhase, std::memory_order_relaxed);
    meters.modTimeMs.store (snap.timeSeconds * 1000.0f, std::memory_order_relaxed);
    meters.modFeedback.store (snap.feedback, std::memory_order_relaxed);
    meters.modMix.store (snap.mix, std::memory_order_relaxed);
    meters.modTape.store (snap.tape, std::memory_order_relaxed);
}

void MagmaDelayAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MagmaDelayAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MagmaDelayAudioProcessor::createEditor()
{
    return new MagmaDelayAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MagmaDelayAudioProcessor();
}
