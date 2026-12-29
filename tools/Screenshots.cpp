// Renders the editor for every effect to PNG files (docs gallery, visual review).
// Plays a short test signal first so meters, instruments and the EQ analyser show live values.
// Usage: afax_screenshots <output-dir> [scale] [focus|motion|browser|windows|stack]   (Focus on, Motion and Amount on, the preset list, the menus and the save window, or chains of effects)
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "StackPresets.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <set>

namespace
{
    /** Somebody singing a slow tune on "aah", for the effect that listens to notes. */
    struct Singer
    {
        double phase = 0.0, note = 0.0;

        float next (double t, double sr)
        {
            static constexpr double tune[] { 0.0, 3.0, 7.0, 5.0, 3.0, 7.0, 10.0, 7.0 };
            const double at = t / 0.75, into = at - std::floor (at);
            note += (tune[(size_t) at % std::size (tune)] - note) * (1.0 - std::exp (-1.0 / (0.025 * sr)));
            const double hz = 220.0 * std::exp2 (note / 12.0) * (1.0 + 0.007 * into * std::sin (juce::MathConstants<double>::twoPi * 5.5 * t));
            phase += hz / sr;
            double sum = 0.0;
            for (int h = 1; h * hz < 5000.0; ++h)
            {
                double strength = 0.03;
                for (auto [centre, width, height] : { std::array { 700.0, 130.0, 1.0 }, { 1150.0, 150.0, 0.7 }, { 2700.0, 250.0, 0.25 } })
                    strength += height / (1.0 + std::pow ((h * hz - centre) / width, 2.0));
                sum += strength * std::sin (juce::MathConstants<double>::twoPi * h * phase);
            }
            return (float) (0.22 * sum * std::min (1.0, 20.0 * std::min (into, 0.93 - into)) * (into < 0.93 ? 1.0 : 0.0)); // a breath between the notes
        }
    };

    // A rough "mix": pink-ish noise, a pulsing bass note and a mid tone. Or a singer.
    enum class Signal { music, voice, snare };

    void renderTestSignal (afax::AfaxProcessor& processor, afax::EditorView* view, double seconds, Signal signal)
    {
        Singer singer;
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
                if (signal == Signal::voice)
                {
                    const float v = singer.next (t, sr);
                    buf.setSample (0, i, v);
                    buf.setSample (1, i, v);
                    continue;
                }
                const float white = rng.nextFloat() * 2.0f - 1.0f;
                if (signal == Signal::snare) // a hit every half second, and the hi-hat that its microphone hears too
                {
                    const double since = std::fmod (t, 0.5), hat = std::fmod (t, 0.125);
                    const float hit = 0.45f * (float) std::exp (-16.0 * since) * ((float) std::sin (2.0 * juce::MathConstants<double>::pi * 190.0 * since) + 0.6f * white);
                    const float v = hit + 0.012f * (float) std::exp (-30.0 * hat) * white;
                    buf.setSample (0, i, v);
                    buf.setSample (1, i, v);
                    continue;
                }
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
            if (view != nullptr && k % 20 == 0) // an open window is painted all the time, and some meters run only then
                view->createComponentSnapshot (view->getLocalBounds(), true, 0.1f);
        }
    }
} // namespace

namespace
{
    void save (const juce::Image& image, const juce::File& file)
    {
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (image, os);
        std::printf ("%s\n", file.getFullPathName().toRawUTF8());
    }

    template <typename Type>
    void visit (juce::Component& c, const std::function<void (Type&)>& f)
    {
        for (auto* child : c.getChildren())
        {
            if (auto* t = dynamic_cast<Type*> (child))
                f (*t);
            visit<Type> (*child, f);
        }
    }

    /** Runs `open` and saves the window it opens: a menu or a dialog. */
    void saveWindow (const juce::File& file, const std::function<void()>& open)
    {
        auto& desktop = juce::Desktop::getInstance();
        std::set<juce::Component*> before;
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            before.insert (desktop.getComponent (i));
        open();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* c = desktop.getComponent (i); before.count (c) == 0)
                save (c->createComponentSnapshot (c->getLocalBounds()), file);
    }
} // namespace

namespace
{
    /** Chains of two, five and eight effects, and the menus of the strip along the top. */
    void drawStacks (afax::AfaxProcessor& processor, const juce::File& outDir, float scale)
    {
        auto& stack = processor.getStack();
        auto shoot = [&] (const juce::String& name, int shown)
        {
            stack.select (shown);
            processor.serviceEffects();
            afax::AfaxEditor editor (processor);
            editor.setSize (juce::roundToInt (afax::AfaxEditor::baseWidth * scale), juce::roundToInt (afax::AfaxEditor::baseHeight * scale));
            renderTestSignal (processor, &editor.getView(), 4.0, Signal::music);
            editor.getChainBar().refresh();
            save (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f), outDir.getChildFile (name + ".png"));
            return 0;
        };
        const auto& all = afax::getStackPresets();
        for (size_t wanted : { (size_t) 2, (size_t) 5, (size_t) 8 })
            for (const auto& preset : all)
                if (preset.steps.size() == wanted)
                {
                    stack.load (preset);
                    shoot ("stack_" + juce::String (wanted), (int) wanted / 2);
                    break;
                }
        while (stack.size() < afax::Stack::maxUnits)
            stack.add (static_cast<afax::EffectId> (stack.size() * 2 + 1));
        stack.setOn (2, false);
        shoot ("stack_full", 3);

        afax::AfaxEditor editor (processor);
        editor.addToDesktop (0);
        editor.setVisible (true);
        auto& bar = editor.getChainBar();
        for (auto& [name, menu] : { std::pair { "stack_menu_tile", bar.makeTileMenu (4) }, std::pair { "stack_menu_stacks", bar.makeStacksMenu() } })
        {
            auto m = menu;
            m.setLookAndFeel (&editor.getLookAndFeel());
            saveWindow (outDir.getChildFile (juce::String (name) + ".png"), [&] { m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bar)); });
            juce::PopupMenu::dismissAllActiveMenus();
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

    if (extra == "stack")
    {
        drawStacks (processor, outDir, scale);
        return 0;
    }

    // Any further arguments are settings, e.g. "riiverbi.tail=1": only those effects are drawn, with them.
    juce::StringArray wanted;
    for (int i = 4; i < argc; ++i)
    {
        const juce::String setting (argv[i]), id = setting.upToFirstOccurrenceOf ("=", false, false);
        if (auto* p = processor.getState().getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (setting.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
        else
            std::cerr << "No such setting: " << id << "\n";
        wanted.addIfNotAlreadyThere (id.upToFirstOccurrenceOf (".", false, false));
    }

    if (extra == "motion")
    {
        processor.getState().getParameter (afax::ParamIDs::motion)->setValueNotifyingHost (1.0f);
        processor.getState().getParameter (afax::ParamIDs::amount)->setValueNotifyingHost (0.87f); // 130 %
    }
    if (extra == "focus")
        processor.getState().getParameter (afax::ParamIDs::focus)->setValueNotifyingHost (1.0f);

    for (bool advanced : { false, true })
    {
        processor.setUiAdvanced (advanced);
        for (const auto& info : afax::getAllEffects())
        {
            if (! wanted.isEmpty() && ! wanted.contains (juce::String (info.key.data(), info.key.size())))
                continue;
            auto* p = processor.getState().getParameter (afax::ParamIDs::effect);
            p->setValueNotifyingHost (p->convertTo0to1 ((float) info.id));
            processor.serviceEffects();

            // A fresh editor themes itself from the selected effect.
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            editor->setSize (juce::roundToInt (afax::AfaxEditor::baseWidth * scale), juce::roundToInt (afax::AfaxEditor::baseHeight * scale));
            auto* view = dynamic_cast<afax::EditorView*> (editor->getChildComponent (0));
            if (extra == "browser")
                view->showPresetBrowser (true);
            const bool sung = info.id == afax::EffectId::viritys || (info.id == afax::EffectId::peikko && processor.getState().getRawParameterValue ("peikko.mode")->load() < 0.5f);
            const bool gate = info.id == afax::EffectId::portsari; // open in the first picture and shut in the second
            renderTestSignal (processor, view, gate ? (advanced ? 5.95 : 6.05) : 6.0, gate ? Signal::snare : sung ? Signal::voice : Signal::music); // long enough to fill the level history

            if (extra == "windows")
            {
                if (advanced)
                    continue;
                const juce::String key (info.key.data(), info.key.size());
                editor->addToDesktop (0);
                editor->setVisible (true);
                visit<juce::ComboBox> (*view, [&] (juce::ComboBox& box)
                {
                    if (box.getProperties()["kind"] == "title")
                    {
                        saveWindow (outDir.getChildFile (key + "_menu.png"), [&] { box.showPopup(); });
                        juce::PopupMenu::dismissAllActiveMenus();
                    }
                });
                visit<juce::TextButton> (*view, [&] (juce::TextButton& button)
                {
                    if (button.getButtonText() == "Save" && button.onClick)
                        saveWindow (outDir.getChildFile (key + "_save.png"), [&] { button.onClick(); });
                });
                auto& theme = view->getLookAndFeel();
                const juce::String tip ("The last five seconds. From the bottom: the level the compressor hears. From the top: how far it turns the sound down.");
                const auto size = theme.getTooltipBounds (tip, { 0, 0 }, { 0, 0, 2000, 2000 });
                juce::Image image (juce::Image::ARGB, size.getWidth(), size.getHeight(), true);
                juce::Graphics g (image);
                theme.drawTooltip (g, tip, size.getWidth(), size.getHeight());
                save (image, outDir.getChildFile (key + "_tip.png"));
                juce::ModalComponentManager::getInstance()->cancelAllModalComponents();
                continue;
            }

            auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            auto file = outDir.getChildFile (juce::String ((int) info.id + 1).paddedLeft ('0', 2) + "_"
                                             + juce::String (info.key.data(), info.key.size())
                                             + (advanced ? "_advanced" : "") + (extra.isEmpty() ? juce::String() : "_" + extra) + ".png");
            save (image, file);
        }
    }
    return 0;
}
