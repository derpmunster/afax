// What the eye would catch, checked for every effect: contrast, text that is cut off, controls that overlap.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "ui/Instrument.h"
#include "ui/Look.h"
#include "ui/ParamPanel.h"
#include "ui/Theme.h"
#include "ui/Type.h"
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <memory>

using namespace afax;

namespace
{
    std::string nameOf (EffectId id) { return std::string (getEffectInfo (id).key); }

    void visit (juce::Component& c, const std::function<void (juce::Component&)>& f)
    {
        for (auto* child : c.getChildren())
            if (child->isVisible())
            {
                f (*child);
                visit (*child, f);
            }
    }

    /** Every effect in Simple and Advanced, with the Focus and Motion rows closed and open. */
    void forEveryScreen (const std::function<void (EditorView&, const std::string&)>& check)
    {
        juce::ScopedJuceInitialiser_GUI init;
        AfaxProcessor processor;
        processor.setNonRealtime (true);
        processor.setPlayConfigDetails (2, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);
        auto& state = processor.getState();
        for (int rows : { 0, 1, 2, 3 })
            for (bool advanced : { false, true })
                for (const auto& info : getAllEffects())
                {
                    const bool focus = (rows & 1) != 0, motion = (rows & 2) != 0;
                    if (focus && ! AfaxProcessor::canFocus (info.id))
                        continue;
                    auto* effect = state.getParameter (ParamIDs::effect);
                    effect->setValueNotifyingHost (effect->convertTo0to1 ((float) info.id));
                    state.getParameter (ParamIDs::focus)->setValueNotifyingHost (focus ? 1.0f : 0.0f);
                    state.getParameter (ParamIDs::motion)->setValueNotifyingHost (motion ? 1.0f : 0.0f);
                    processor.setUiAdvanced (advanced);
                    processor.serviceEffects();
                    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
                    auto* view = dynamic_cast<EditorView*> (editor->getChildComponent (0));
                    REQUIRE (view != nullptr);
                    check (*view, nameOf (info.id) + (advanced ? ", Advanced" : ", Simple") + (focus ? ", Focus open" : "") + (motion ? ", Motion open" : ""));
                }
    }
} // namespace

TEST_CASE ("Text and controls stand out from every faceplate", "[look]")
{
    for (const auto& info : getAllEffects())
        for (bool bypassed : { false, true })
        {
            INFO (nameOf (info.id) << (bypassed ? ", bypassed" : ""));
            const Inks k (info.palette, bypassed);
            CHECK (contrastRatio (k.ink, k.plate) >= 7.0f);
            CHECK (contrastRatio (k.ink, k.field) >= 7.0f);
            CHECK (contrastRatio (k.quiet, k.plate) >= 4.5f);
            CHECK (contrastRatio (k.quiet, k.field) >= 4.5f);
            CHECK (contrastRatio (k.headerInk, k.header) >= 4.5f);
            CHECK (contrastRatio (k.headerInk, k.headerField) >= 4.5f);
            CHECK (contrastRatio (k.onSignal, k.signal) >= 4.5f);
            CHECK (contrastRatio (k.signal, k.plate) >= 3.0f);
            CHECK (contrastRatio (k.signal, k.field) >= 3.0f);
            CHECK (contrastRatio (k.pointer, k.knob) >= 4.5f);
        }
}

TEST_CASE ("No label or menu entry is cut off", "[look]")
{
    forEveryScreen ([] (EditorView& view, const std::string& screen)
    {
        INFO (screen);
        visit (view, [] (juce::Component& c)
        {
            if (auto* label = dynamic_cast<ControlLabel*> (&c))
            {
                INFO ("label " << label->getText());
                CHECK (type::width (type::medium (type::label), label->getText()) * 0.9f <= (float) label->getWidth());
            }
            else if (auto* box = dynamic_cast<juce::ComboBox*> (&c))
            {
                if (box->getProperties()[Theme::kind] == "title")
                    return;
                for (int i = 0; i < box->getNumItems(); ++i)
                {
                    INFO ("menu " << box->getTitle() << ", entry " << box->getItemText (i));
                    CHECK (type::width (type::medium (type::value), box->getItemText (i)) * 0.85f <= (float) (box->getWidth() - Theme::menuPadding));
                }
            }
            else if (auto* button = dynamic_cast<juce::TextButton*> (&c))
            {
                if (button->getProperties()[Theme::kind] == "rocker")
                    return;
                INFO ("button " << button->getButtonText());
                CHECK (type::width (type::medium (type::value), button->getButtonText()) <= (float) button->getWidth());
            }
        });
    });
}

TEST_CASE ("The effect's name and type fit beside the preset menu", "[look]")
{
    forEveryScreen ([] (EditorView& view, const std::string& screen)
    {
        INFO (screen);
        visit (view, [] (juce::Component& c)
        {
            auto* box = dynamic_cast<juce::ComboBox*> (&c);
            if (box == nullptr || box->getProperties()[Theme::kind] != "title")
                return;
            const auto text = box->getText();
            const float width = 8.0f + type::width (type::semibold (type::name), text.upToFirstOccurrenceOf (" (", false, false)) + 9.0f
                              + type::width (type::regular (type::value), text.fromFirstOccurrenceOf (" (", true, false).trimStart()) + 16.0f + 5.0f;
            CHECK (width <= (float) box->getWidth());
        });
    });
}

TEST_CASE ("Controls stay inside the window and never overlap", "[look]")
{
    forEveryScreen ([] (EditorView& view, const std::string& screen)
    {
        INFO (screen);
        std::function<void (juce::Component&)> check = [&] (juce::Component& parent)
        {
            const bool scrolls = dynamic_cast<juce::Viewport*> (&parent) != nullptr || dynamic_cast<juce::Viewport*> (parent.getParentComponent()) != nullptr;
            const bool ours = &parent == &view || dynamic_cast<ParamPanel*> (&parent) != nullptr;
            std::vector<juce::Component*> shown;
            for (auto* c : parent.getChildren())
                if (c->isVisible() && ! c->getBounds().isEmpty())
                    shown.push_back (c);
            for (size_t i = 0; i < shown.size(); ++i)
            {
                INFO (shown[i]->getTitle() << " " << shown[i]->getName() << " at " << shown[i]->getBounds().toString());
                if (! scrolls)
                    CHECK (parent.getLocalBounds().contains (shown[i]->getBounds()));
                if (ours)
                    for (size_t k = i + 1; k < shown.size(); ++k)
                    {
                        INFO ("and " << shown[k]->getTitle() << " " << shown[k]->getName() << " at " << shown[k]->getBounds().toString());
                        CHECK_FALSE (shown[i]->getBounds().intersects (shown[k]->getBounds()));
                    }
                check (*shown[i]);
            }
        };
        check (view);
    });
}

TEST_CASE ("Every effect has words for idle and bypassed", "[look]")
{
    std::vector<juce::String> seen;
    for (const auto& info : getAllEffects())
    {
        INFO (nameOf (info.id));
        const auto& look = getLook (info.id);
        for (const auto& text : { juce::String (look.idleStatus), juce::String (look.bypassStatus) })
        {
            CHECK (text.isNotEmpty());
            CHECK (std::find (seen.begin(), seen.end(), text) == seen.end());
            seen.push_back (text);
        }
        CHECK (juce::String (look.bypassStatus).endsWith ("(bypassed)"));
    }
}

TEST_CASE ("Instruments show what Amount makes of a knob, not where the knob stands", "[look][movement]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);
    auto set = [&] (const juce::String& id, float plain)
    {
        auto* p = processor.getState().getParameter (id);
        REQUIRE (p != nullptr);
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        processor.serviceEffects();
    };
    set (ParamIDs::effect, (float) EffectId::loyly);
    set ("loyly.warmth", 40.0f);
    const auto& effect = processor.getEffectHost().get ((int) EffectId::loyly);
    const std::vector<float> bands, scope;
    const LevelHistory history;
    const Reading reading { effect, processor.getState(), {}, -1.0f, 0.0f, bands, history, scope };
    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    auto play = [&]
    {
        for (int k = 0; k < 40; ++k)
        {
            audio.clear();
            processor.processBlock (audio, midi);
        }
    };
    play();
    CHECK (reading.text ("warmth") == "40 %");
    set (ParamIDs::amount, 50.0f);
    play();
    CHECK (std::abs (reading.value ("warmth") - 24.0f) < 0.1f); // half of Amount takes a good third of the warmth
    CHECK (reading.text ("warmth") == "24 %");
    CHECK (processor.getState().getRawParameterValue ("loyly.warmth")->load() == 40.0f); // the knob itself stays
}

TEST_CASE ("An open window draws nothing while nothing plays", "[look]")
{
    // Sits where a picture of the window would be kept, and so hears of everything that has to be drawn again.
    struct Watch final : public juce::CachedComponentImage
    {
        void paint (juce::Graphics&) override {}
        bool invalidateAll() override { return invalidate ({}); }
        bool invalidate (const juce::Rectangle<int>&) override { ++count; return true; }
        void releaseResources() override {}
        int count = 0;
    };
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor processor;
    processor.setNonRealtime (true);
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);
    auto& state = processor.getState();
    juce::Random random (1);
    juce::MidiBuffer midi;
    for (bool advanced : { false, true })
        for (const auto& info : getAllEffects())
        {
            CAPTURE (nameOf (info.id), advanced);
            auto* effect = state.getParameter (ParamIDs::effect);
            effect->setValueNotifyingHost (effect->convertTo0to1 ((float) info.id));
            processor.setUiAdvanced (advanced);
            processor.serviceEffects();
            AfaxEditor editor (processor);
            auto* watch = new Watch;
            editor.setCachedComponentImage (watch);
            editor.setVisible (true);

            // A thirtieth of a second each. Returns how many of them had something to draw.
            auto run = [&] (int ticks, float level)
            {
                int drawn = 0;
                for (int t = 0; t < ticks; ++t)
                {
                    for (int block = 0; block < 3 && level >= 0.0f; ++block)
                    {
                        juce::AudioBuffer<float> sound (2, 512);
                        for (int i = 0; i < 512; ++i)
                            for (int ch = 0; ch < 2; ++ch)
                                sound.setSample (ch, i, level * (random.nextFloat() - 0.5f));
                        processor.processBlock (sound, midi);
                    }
                    const int before = watch->count;
                    editor.getView().pollNow();
                    drawn += watch->count != before ? 1 : 0;
                }
                return drawn;
            };
            constexpr float hostStopped = -1.0f;
            CHECK (run (10, 0.2f) == 10);
            run (330, 0.0f); // tails, and then the six seconds that an instrument shows
            CHECK (run (30, 0.0f) == 0);
            CHECK (run (30, hostStopped) == 0);
            CHECK (run (1, 0.2f) == 1);
        }
}
