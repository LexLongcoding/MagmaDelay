// Dev tool: renders the Magma Delay editor to PNGs (idle and "hot" states)
// without a host or a window. Build with -DMAGMA_BUILD_PREVIEW=ON.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void save (juce::Component& c, const juce::File& file, float scale = 1.0f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (img, out);
    std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory();

    auto proc = std::make_unique<MagmaDelayAudioProcessor>();
    auto set = [&] (const char* id, float plain)
    {
        if (auto* p = proc->apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
    };
    set (ParamIDs::modFeedback, 0.35f);
    set (ParamIDs::modTime, 0.15f);
    set (ParamIDs::lfoSync, 1.0f);
    proc->meters.modFeedback = 0.72f;
    proc->meters.modTimeMs = 520.0f;
    proc->meters.lfo = 0.6f;
    proc->meters.lfoPhase = 0.3f;

    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        auto* editor = dynamic_cast<MagmaDelayAudioProcessorEditor*> (ed.get());

        editor->getLamp().simulate (25.0f, 0.0f, 0.0f, false);
        save (*editor, dir.getChildFile ("preview_idle.png"));

        editor->getLamp().simulate (5.0f, 0.25f, 0.22f, true);
        save (*editor, dir.getChildFile ("preview_hot.png"));

        editor->setSize (MagmaDelayAudioProcessorEditor::baseWidth * 3 / 2, MagmaDelayAudioProcessorEditor::baseHeight * 3 / 2);
        editor->getLamp().simulate (1.0f, 0.05f, 0.08f, true);
        save (*editor, dir.getChildFile ("preview_large.png"));
        // rough UI cost: lamp physics + field + full repaint of the lamp area, 300 frames
        editor->setSize (MagmaDelayAudioProcessorEditor::baseWidth, MagmaDelayAudioProcessorEditor::baseHeight);
        auto& lamp = editor->getLamp();
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 300; ++i)
        {
            lamp.simulate (1.0f / 30.0f, 0.2f, 0.15f, true);
            auto img = editor->createComponentSnapshot (lamp.getBounds(), true, 1.0f);
        }
        const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 300.0;
        std::printf ("lamp frame: %.2f ms -> %.1f%% of one core at 30 fps\n", ms, ms * 30.0 / 10.0);
        ed.reset();
    }
    proc.reset();
    return 0;
}
