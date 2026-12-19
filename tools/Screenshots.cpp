// Renders the editor for every effect to PNG files (docs gallery, visual review).
// Usage: afax_screenshots <output-dir> [scale]
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                      : juce::File::getCurrentWorkingDirectory().getChildFile ("screenshots"));
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 1.0f;
    outDir.createDirectory();

    afax::AfaxProcessor processor;
    for (const auto& info : afax::getAllEffects())
    {
        auto* p = processor.getState().getParameter (afax::ParamIDs::effect);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) info.id));
        // A fresh editor themes itself from the selected effect.
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        editor->setSize (juce::roundToInt (900 * scale), juce::roundToInt (600 * scale));

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        auto file = outDir.getChildFile (juce::String ((int) info.id + 1).paddedLeft ('0', 2) + "_"
                                         + juce::String (info.key.data(), info.key.size()) + ".png");
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (image, os);
        std::printf ("%s\n", file.getFullPathName().toRawUTF8());
    }
    return 0;
}
