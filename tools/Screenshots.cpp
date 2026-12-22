// Renders the editor for every effect to PNG files (docs gallery, visual review).
// Plays a short test signal first so meters, scoreboard readouts and the EQ analyser show live values.
// Usage: afax_screenshots <output-dir> [scale] [focus|browser]   (the last one shows Focus on, or the preset list)
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
    // A rough "mix": pink-ish noise, a pulsing bass note and a mid tone.
    void renderTestSignal (afax::AfaxProcessor& processor, afax::EditorView* view, double seconds)
    {
        constexpr double sr = 48000.0;
        constexpr int block = 512;
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        juce::Random rng (99);
        float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
        const int blocks = (int) (seconds * sr / block);
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < block; ++i)
            {
                const double t = (double) (k * block + i) / sr;
                const float white = rng.nextFloat() * 2.0f - 1.0f;
                b0 = 0.99765f * b0 + white * 0.0990460f;
                b1 = 0.96300f * b1 + white * 0.2965164f;
                b2 = 0.57000f * b2 + white * 1.0526913f;
                const float pink = (b0 + b1 + b2 + white * 0.1848f) * 0.05f;
                const float env = (float) std::exp (-6.0 * std::fmod (t, 0.5));
                const float bass = 0.35f * env * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * t);
                const float mid = 0.08f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 660.0 * t);
                buf.setSample (0, i, pink + bass + mid);
                buf.setSample (1, i, pink * 0.9f + bass + mid);
            }
            processor.processBlock (buf, midi);
            if (view != nullptr && k % 4 == 0)
                view->pollNow();
        }
    }
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                      : juce::File::getCurrentWorkingDirectory().getChildFile ("screenshots"));
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 1.0f;
    const juce::String extra (argc > 3 ? argv[3] : "");
    outDir.createDirectory();

    afax::AfaxProcessor processor;
    processor.setNonRealtime (true); // effect switches apply at once
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    if (extra == "focus")
        processor.getState().getParameter (afax::ParamIDs::focus)->setValueNotifyingHost (1.0f);

    for (bool advanced : { false, true })
    {
        processor.setUiAdvanced (advanced);
        for (const auto& info : afax::getAllEffects())
        {
            auto* p = processor.getState().getParameter (afax::ParamIDs::effect);
            p->setValueNotifyingHost (p->convertTo0to1 ((float) info.id));
            processor.serviceEffects();

            // A fresh editor themes itself from the selected effect.
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            editor->setSize (juce::roundToInt (900 * scale), juce::roundToInt (600 * scale));
            auto* view = dynamic_cast<afax::EditorView*> (editor->getChildComponent (0));
            if (extra == "browser")
                view->showPresetBrowser (true);
            renderTestSignal (processor, view, 1.5);

            auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            auto file = outDir.getChildFile (juce::String ((int) info.id + 1).paddedLeft ('0', 2) + "_"
                                             + juce::String (info.key.data(), info.key.size())
                                             + (advanced ? "_advanced" : "") + (extra.isEmpty() ? juce::String() : "_" + extra) + ".png");
            file.deleteFile();
            juce::FileOutputStream os (file);
            juce::PNGImageFormat().writeImageToStream (image, os);
            std::printf ("%s\n", file.getFullPathName().toRawUTF8());
        }
    }
    return 0;
}
