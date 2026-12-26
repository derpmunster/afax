// The chain: up to eight effects in one instance (src/Stack.h).
#include "PluginEditor.h"
#include "StackPresets.h"
#include "TestRig.h"
#include <catch2/catch_approx.hpp>
#include <cstdlib>
#include <map>
#include <new>
#include <random>

using namespace afax;
using namespace afax::test;

// Counts what the audio thread takes from the heap.
namespace
{
    thread_local bool watching = false;
    thread_local int taken = 0;
} // namespace

void* operator new (std::size_t n)
{
    if (watching)
        ++taken;
    if (auto* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept
{
    if (watching && p != nullptr)
        ++taken;
    std::free (p);
}
void operator delete (void* p, std::size_t) noexcept { operator delete (p); }

namespace
{
    using Buffer = juce::AudioBuffer<float>;

    Buffer music (int samples, unsigned seed = 1)
    {
        Buffer b (2, samples);
        std::mt19937 random (seed);
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        for (int i = 0; i < samples; ++i)
        {
            const double t = i / 48000.0, beat = std::fmod (t, 0.5);
            const float hit = (float) std::exp (-beat * 14.0);
            const float tone = (float) (0.2 * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t) + 0.1 * std::sin (juce::MathConstants<double>::twoPi * 663.0 * t));
            b.setSample (0, i, tone + 0.2f * hit * noise (random));
            b.setSample (1, i, 0.8f * tone + 0.2f * hit * noise (random));
        }
        return b;
    }

    float difference (const Buffer& a, const Buffer& b, int from = 0)
    {
        float most = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < a.getNumSamples(); ++i)
                most = std::max (most, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return most;
    }

    float rmsOf (const Buffer& b, int start) { return (float) std::pow (10.0, rmsDb (b, start) / 20.0); }

    /** The largest step from one sample to the next. */
    float roughest (const Buffer& b, int from = 1)
    {
        float most = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < b.getNumSamples(); ++i)
                most = std::max (most, std::abs (b.getSample (ch, i) - b.getSample (ch, i - 1)));
        return most;
    }

    bool isFinite (const Buffer& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    void setUnit (AfaxProcessor& p, const juce::String& id, float plain)
    {
        auto* prm = p.getState().getParameter (id);
        REQUIRE (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    }

    float getUnit (AfaxProcessor& p, const juce::String& id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }

    std::vector<EffectId> effectsOf (Stack& s)
    {
        std::vector<EffectId> all;
        for (const auto& u : s.getLayout())
            all.push_back (u->getSelectedEffect());
        return all;
    }

    using E = EffectId;
} // namespace

TEST_CASE ("A chain sounds like the same effects in separate instances", "[stack]")
{
    const std::vector<std::vector<E>> chains { { E::iikuu, E::presoori },
                                               { E::dissari, E::loyly, E::riiverbi },
                                               { E::peikko, E::limitteri, E::masteri },
                                               { E::iikuu, E::diiassari, E::presoori, E::presoori, E::nakkimuki, E::iikuu, E::diilei, E::riiverbi } };
    const auto in = music (48000);
    for (const auto& effects : chains)
    {
        Rig stacked (effects[0]);
        for (size_t k = 1; k < effects.size(); ++k)
            REQUIRE (stacked.p.getStack().add (effects[k]));
        std::vector<std::unique_ptr<Rig>> separate;
        for (const auto id : effects)
            separate.push_back (std::make_unique<Rig> (id));
        // Something else than Default, everywhere.
        for (size_t k = 0; k < effects.size(); ++k)
        {
            auto unit = stacked.p.getStack().getLayout()[k];
            for (auto* p : { unit.get(), &separate[k]->p })
            {
                setUnit (*p, "in_gain", 3.0f);
                setUnit (*p, "mix", 80.0f);
                setUnit (*p, "amount", 120.0f);
                if (effects[k] == E::loyly) // its noise is a different one every time
                    for (const char* random : { "loyly.grain", "loyly.crackle", "loyly.wobble", "loyly.flutter" })
                        setUnit (*p, random, 0.0f);
            }
        }
        int latency = 0;
        for (auto& r : separate)
        {
            r->p.prepareToPlay (48000.0, block);
            latency += r->p.getLatencySamples();
        }
        stacked.p.prepareToPlay (48000.0, block);
        CHECK (stacked.p.getLatencySamples() == latency);

        auto expected = in;
        for (auto& r : separate)
            expected = r->run (expected);
        const auto out = stacked.run (in);
        INFO (effects.size() << " effects");
        CHECK (difference (out, expected) < 1.0e-6f);
    }
}

TEST_CASE ("Editing the chain while it plays makes no click", "[stack]")
{
    // A steady tone through effects that leave it smooth: every step in the output stays as small as a fade makes it.
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    Buffer tone (2, 48000);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            tone.setSample (ch, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 200.0f * (float) i / 48000.0f));
    float worst = 0.0f;
    auto play = [&]
    {
        const auto out = r.run (tone);
        REQUIRE (isFinite (out));
        worst = std::max (worst, roughest (out));
        r.p.serviceEffects();
    };
    play();
    REQUIRE (stack.add (E::riiverbi));
    play();
    REQUIRE (stack.add (E::diilei, 0));
    play();
    REQUIRE (stack.move (0, 2));
    play();
    REQUIRE (stack.move (1, 0));
    play();
    REQUIRE (stack.replace (1, E::peikko) != stack.replace (1, E::peikko)); // the second time there is nothing to do
    play();
    REQUIRE (stack.remove (0));
    play();
    r.p.getUndo().undo();
    play();
    r.p.getUndo().undo();
    play();
    CHECK (worst < 0.09f); // the tone itself: 0.013; reverb and echoes on top of it make up to 0.05
}

TEST_CASE ("The audio thread takes nothing from the heap while the chain changes", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    const auto in = music (block);
    juce::AudioBuffer<float> buffer (2, block);
    std::mt19937 random (7);
    int total = 0;
    for (int round = 0; round < 1500; ++round)
    {
        const int n = stack.size(), a = (int) (random() % (unsigned) n), b = (int) (random() % (unsigned) n);
        if (round % 5 == 0)
            switch (random() % 7)
            {
                case 0: case 1: stack.add (static_cast<E> (random() % (unsigned) numEffects), a); break;
                case 2: stack.remove (a); break;
                case 3: stack.move (a, b); break;
                case 4: stack.setOn (a, ! stack.isOn (a)); break;
                case 5: r.p.getUndo().undo(); break;
                default: stack.duplicate (a); break;
            }
        if (round % 3 == 0)
            r.p.serviceEffects();
        for (int ch = 0; ch < 2; ++ch)
            buffer.copyFrom (ch, 0, in, ch, 0, block);
        taken = 0;
        watching = true;
        r.p.processBlock (buffer, r.midi);
        watching = false;
        total += taken;
        REQUIRE (isFinite (buffer));
        REQUIRE (stack.size() <= Stack::maxUnits);
    }
    CHECK (total == 0);
}

TEST_CASE ("A chain can be edited from the message thread while another one plays it", "[stack]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 128);
    p.prepareToPlay (48000.0, 128);
    std::atomic<bool> stop { false }, broken { false };
    std::thread audio ([&]
    {
        Buffer b (2, 128);
        juce::MidiBuffer midi;
        const auto in = music (128);
        while (! stop)
        {
            for (int ch = 0; ch < 2; ++ch)
                b.copyFrom (ch, 0, in, ch, 0, 128);
            p.processBlock (b, midi);
            if (! isFinite (b))
                broken = true;
        }
    });
    std::mt19937 random (3);
    auto& stack = p.getStack();
    juce::MemoryBlock saved;
    for (int k = 0; k < 400; ++k)
    {
        const int a = (int) (random() % (unsigned) stack.size()), b = (int) (random() % (unsigned) stack.size());
        switch (random() % 10)
        {
            case 0: case 1: case 2: stack.add (static_cast<E> (random() % (unsigned) numEffects), a); break;
            case 3: stack.remove (a); break;
            case 4: stack.move (a, b); break;
            case 5: p.getUndo().undo(); break;
            case 6: p.getUndo().redo(); break;
            case 7: p.getStateInformation (saved); break;
            case 8: if (saved.getSize() > 0) p.setStateInformation (saved.getData(), (int) saved.getSize()); break;
            default: stack.load (getStackPresets()[random() % getStackPresets().size()]); break;
        }
        p.serviceEffects();
        juce::Thread::sleep (1);
    }
    stop = true;
    audio.join();
    CHECK (! broken);
}

TEST_CASE ("Only effects in the chain hold audio memory", "[stack]")
{
    Rig r (E::riiverbi);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (E::diilei));
    const auto added = stack.getLayout()[1];
    CHECK (added->isUnitReady());
    CHECK (added->getEffectHost().getNumPrepared() == 1);
    REQUIRE (stack.remove (1));
    for (int i = 0; i < 4; ++i) // the audio thread lets go of it, then the message thread frees it
    {
        r.run (silence (4096));
        r.p.serviceEffects();
    }
    CHECK (! added->isUnitReady());
    CHECK (added->getEffectHost().getNumPrepared() == 0);

    REQUIRE (stack.add (E::iikuu));
    REQUIRE (stack.remove (0)); // the main effect can go as well
    for (int i = 0; i < 4; ++i)
    {
        r.run (silence (4096));
        r.p.serviceEffects();
    }
    CHECK (r.p.getEffectHost().getNumPrepared() == 0);
    CHECK (! stack.remove (0)); // but one always stays
    REQUIRE (stack.add (E::chorus)); // and it comes back first
    CHECK (stack.getLayout()[1].get() == &r.p);
    CHECK (r.p.getSelectedEffect() == E::chorus);
}

TEST_CASE ("The chain takes eight effects and no more", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    for (int i = 1; i < Stack::maxUnits; ++i)
        REQUIRE (stack.add (E::iikuu));
    CHECK (! stack.add (E::iikuu));
    CHECK (! stack.duplicate (0));
    CHECK (stack.size() == 8);
}

TEST_CASE ("The chain can be set up before the host starts the audio", "[stack]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    auto& stack = p.getStack();
    REQUIRE (stack.load (getStackPresets()[0]));
    REQUIRE (stack.add (E::peikko));
    p.serviceEffects();
    CHECK (p.getTailLengthSeconds() >= 0.0);
    {
        AfaxEditor editor (p);
        editor.getView().pollNow();
    }
    p.setPlayConfigDetails (2, 2, 48000.0, block);
    p.prepareToPlay (48000.0, block);
    CHECK (p.getLatencySamples() >= 1920);
    Buffer b = music (block);
    juce::MidiBuffer midi;
    p.processBlock (b, midi);
    CHECK (isFinite (b));
    p.releaseResources();
    REQUIRE (stack.remove (0));
    REQUIRE (stack.add (E::masteri));
    p.serviceEffects();
}

TEST_CASE ("Every edit of the chain can be undone, settings included", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    auto& undo = r.p.getUndo();
    REQUIRE (stack.add (E::dissari));
    auto drive = [&] { return getUnit (*stack.getLayout()[1], "dissari.drive"); };
    auto* p = stack.getLayout()[1]->getState().getParameter ("dissari.drive");
    UndoHistory::setAsGesture (*p, p->convertTo0to1 (31.0f));
    REQUIRE (stack.remove (1));
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu });
    undo.undo();
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari });
    CHECK (drive() == Catch::Approx (31.0).margin (0.01));
    undo.undo();
    CHECK (drive() < 30.0f);
    undo.undo();
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu });
    undo.redo();
    undo.redo();
    CHECK (drive() == Catch::Approx (31.0).margin (0.01));

    REQUIRE (stack.move (0, 1));
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::iikuu });
    undo.undo();
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari });

    setUnit (r.p, "out_gain", -7.0f);
    REQUIRE (stack.load (getStackPresets()[1]));
    CHECK (stack.size() == (int) getStackPresets()[1].steps.size());
    undo.undo(); // all of it is one step
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari });
    CHECK (r.get ("out_gain") == Catch::Approx (-7.0).margin (0.01));
}

TEST_CASE ("A project remembers its chain", "[stack]")
{
    juce::MemoryBlock saved;
    Buffer expected;
    const auto in = music (24000);
    {
        Rig r (E::dissari);
        auto& stack = r.p.getStack();
        REQUIRE (stack.add (E::riiverbi));
        REQUIRE (stack.add (E::iikuu, 0));
        const auto eq = stack.getLayout()[0], verb = stack.getLayout()[2];
        setUnit (*eq, "iikuu.b3gain", -9.0f);
        setUnit (*eq, "mix", 60.0f);
        setUnit (*verb, "riiverbi.decay", 6.0f);
        eq->setUiAdvanced (true);
        REQUIRE (stack.automate (eq, "iikuu.b3gain") == 0);
        stack.setOn (1, false);
        stack.select (2);
        r.p.prepareToPlay (48000.0, block);
        expected = r.run (in);
        r.p.getStateInformation (saved);
    }
    Rig r (E::chorus);
    r.p.setStateInformation (saved.getData(), (int) saved.getSize());
    auto& stack = r.p.getStack();
    REQUIRE (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari, E::riiverbi });
    const auto eq = stack.getLayout()[0];
    CHECK (getUnit (*eq, "iikuu.b3gain") == Catch::Approx (-9.0).margin (0.01));
    CHECK (getUnit (*eq, "mix") == Catch::Approx (60.0).margin (0.1));
    CHECK (eq->getUiAdvanced());
    CHECK (! stack.isOn (1));
    CHECK (stack.getSelected() == 2);
    CHECK (stack.controlFor (*eq, "iikuu.b3gain") == 0);
    CHECK (stack.getControl (0).get() == Catch::Approx (eq->getState().getParameter ("iikuu.b3gain")->getValue()).margin (1.0e-4));
    r.p.prepareToPlay (48000.0, block);
    CHECK (difference (r.run (in), expected) < 1.0e-5f);

    // A project with one effect puts the chain away again.
    juce::MemoryBlock single;
    {
        Rig one (E::loyly);
        one.p.getStateInformation (single);
    }
    r.p.setStateInformation (single.getData(), (int) single.getSize());
    CHECK (effectsOf (stack) == std::vector<E> { E::loyly });
    CHECK (stack.isOnlyMain());
}

TEST_CASE ("A damaged chain in a project does no harm", "[stack]")
{
    Rig r (E::iikuu);
    auto unit = [] (const char* effect)
    {
        juce::ValueTree u ("UNIT"), s ("SOUND");
        s.setProperty ("effect", effect, nullptr);
        juce::ValueTree v ("P");
        v.setProperty ("id", "mix", nullptr);
        v.setProperty ("v", std::numeric_limits<double>::quiet_NaN(), nullptr);
        s.appendChild (v, nullptr);
        u.appendChild (s, nullptr);
        return u;
    };
    juce::ValueTree main ("UNIT");
    main.setProperty ("main", true, nullptr);
    juce::ValueTree tree ("STACK");
    tree.setProperty ("selected", 99, nullptr);
    tree.appendChild (unit ("from_the_future"), nullptr);
    tree.appendChild (main, nullptr);
    tree.appendChild (main.createCopy(), nullptr);
    tree.appendChild (juce::ValueTree ("UNIT"), nullptr);
    for (int i = 0; i < 12; ++i)
        tree.appendChild (unit ("chorus"), nullptr);
    juce::ValueTree control ("CONTROL");
    control.setProperty ("n", 400, nullptr);
    control.setProperty ("unit", -5, nullptr);
    tree.appendChild (control, nullptr);
    juce::ValueTree lost ("CONTROL");
    lost.setProperty ("n", 2, nullptr);
    lost.setProperty ("unit", 5, nullptr);
    lost.setProperty ("id", "no.such.control", nullptr);
    tree.appendChild (lost, nullptr);

    auto& stack = r.p.getStack();
    stack.fromValueTree (tree);
    CHECK (stack.size() == Stack::maxUnits);
    CHECK (stack.getLayout()[0].get() == &r.p);
    CHECK (stack.getSelected() == Stack::maxUnits - 1);
    CHECK (getUnit (*stack.getLayout()[1], "mix") == Catch::Approx (100.0));
    CHECK (isFinite (r.run (music (9600))));
    stack.fromValueTree ({});
    CHECK (stack.isOnlyMain());
}

TEST_CASE ("Stack Controls and the controls they automate follow each other", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (E::suodatin));
    REQUIRE (stack.add (E::chorus));
    const auto filter = stack.getLayout()[1];
    auto* cutoff = filter->getState().getParameter ("suodatin.cutoff");
    const float before = cutoff->getValue();
    const int n = stack.automate (filter, "suodatin.cutoff");
    REQUIRE (n == 0);
    CHECK (stack.automate (filter, "suodatin.cutoff") == 0);
    auto& control = stack.getControl (0);
    CHECK (control.get() == Catch::Approx (before).margin (1.0e-6));
    CHECK (control.getName (100).contains ("Suodatin Cutoff"));
    CHECK (control.getText (0.5f, 100) == cutoff->getText (0.5f, 100));
    r.run (silence (block));
    CHECK (cutoff->getValue() == Catch::Approx (before).margin (1.0e-6)); // being assigned changes nothing

    control.setValueNotifyingHost (0.25f); // the host
    r.run (silence (block));
    CHECK (cutoff->getValue() == Catch::Approx (0.25).margin (1.0e-6));
    UndoHistory::setAsGesture (*cutoff, 0.7f); // the knob
    CHECK (control.get() == Catch::Approx (0.7).margin (1.0e-6));

    REQUIRE (stack.move (1, 2)); // automation belongs to the effect, not to its place
    control.setValueNotifyingHost (0.4f);
    r.run (silence (8192));
    CHECK (cutoff->getValue() == Catch::Approx (0.4).margin (1.0e-6));

    // Menus have few positions: the control keeps the host's value.
    auto* type = filter->getState().getParameter ("suodatin.type");
    const int m = stack.automate (filter, "suodatin.type");
    REQUIRE (m == 1);
    stack.getControl (m).setValueNotifyingHost (0.512f);
    r.run (silence (block));
    CHECK (stack.getControl (m).get() == Catch::Approx (0.512).margin (1.0e-6));
    CHECK (std::abs (type->getValue() - 0.512f) < 0.05f);

    stack.stopAutomating (0);
    control.setValueNotifyingHost (0.9f);
    r.run (silence (block));
    CHECK (cutoff->getValue() == Catch::Approx (0.4).margin (1.0e-6));

    int given = 1;
    for (const auto& spec : filter->getEffectHost().get ((int) E::suodatin).getUiParams())
        if (stack.controlFor (*filter, spec.id) < 0)
            given += stack.automate (filter, spec.id) >= 0 ? 1 : 0;
    CHECK (given == Stack::numControls);
    const auto chorus = stack.getLayout()[1];
    CHECK (stack.automate (chorus, "chorus.depth") == -1); // all in use
    REQUIRE (stack.remove (2));
    CHECK (stack.automate (chorus, "chorus.depth") >= 0); // an effect that left gives its place
}

TEST_CASE ("An effect in the chain switches on and off without moving the sound in time", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (E::peikko));
    setUnit (*stack.getLayout()[1], "peikko.pitch", 7.0f);
    r.p.prepareToPlay (48000.0, block);
    const int latency = r.p.getLatencySamples();
    REQUIRE (latency == 1920);
    stack.setOn (1, false);
    r.run (silence (9600));
    r.p.serviceEffects();
    CHECK (r.p.getLatencySamples() == latency);
    const auto in = music (24000);
    const auto out = r.run (in);
    float most = 0.0f;
    for (int i = latency; i < in.getNumSamples(); ++i)
        most = std::max (most, std::abs (out.getSample (0, i) - in.getSample (0, i - latency)));
    CHECK (most < 1.0e-6f);
    stack.setOn (1, true);
    CHECK (rmsOf (r.run (in), 12000) > 0.03f);

    // Bypass takes the whole chain out.
    setUnit (r.p, "bypass", 1.0f);
    r.run (silence (9600));
    const auto through = r.run (in);
    most = 0.0f;
    for (int i = latency; i < in.getNumSamples(); ++i)
        most = std::max (most, std::abs (through.getSample (0, i) - in.getSample (0, i - latency)));
    CHECK (most < 1.0e-6f);
    // Delta with nothing changed is silence.
    setUnit (r.p, "bypass", 0.0f);
    setUnit (r.p, "delta", 1.0f);
    stack.setOn (1, false);
    r.run (silence (9600));
    CHECK (rmsOf (r.run (in), 4800) < 1.0e-5f);
}

TEST_CASE ("The sidechain and the song reach later effects as late as the sound does", "[stack]")
{
    // The same ducking behind an effect with latency as without it.
    const auto in = music (96000);
    Buffer key (2, in.getNumSamples());
    key.clear();
    for (int i = 0; i < key.getNumSamples(); ++i)
        if (i % 12000 < 1500)
            for (int ch = 0; ch < 2; ++ch)
                key.setSample (ch, i, 0.8f * std::sin (0.05f * (float) i));
    auto duck = [&] (bool behind)
    {
        Rig r (behind ? E::peikko : E::iikuu, 48000.0, true);
        if (behind)
            r.set ("mix", 0.0f); // only its latency
        REQUIRE (r.p.getStack().add (E::presoori));
        const auto comp = r.p.getStack().getLayout()[1];
        setUnit (*comp, "presoori.scsource", 1.0f);
        setUnit (*comp, "presoori.threshold", -40.0f);
        setUnit (*comp, "presoori.ratio", 10.0f);
        setUnit (*comp, "motion", 1.0f); // and something that follows the song
        r.p.prepareToPlay (48000.0, block);
        return r.run (in, &key);
    };
    const auto plain = duck (false), late = duck (true);
    float most = 0.0f;
    for (int i = 60000; i < in.getNumSamples(); ++i) // the two start in another part of the bar, and that has died away by now
        most = std::max (most, std::abs (late.getSample (0, i) - plain.getSample (0, i - 1920)));
    CHECK (most < 1.0e-3f);
    CHECK (std::abs (rmsOf (plain, 9600) - rmsOf (in, 9600)) > 0.005f); // it does duck
}

TEST_CASE ("Effects with nothing to do rest, and nobody hears it", "[stack]")
{
    auto play = [] (bool mayRest, int& resting)
    {
        Rig r (E::iikuu);
        auto& stack = r.p.getStack();
        stack.setRestingAllowed (mayRest);
        for (auto id : { E::presoori, E::moltibandi, E::diiassari, E::dissari, E::nakkimuki, E::flainsari })
            REQUIRE (stack.add (id));
        setUnit (*stack.getLayout()[6], "mix", 0.0f);
        r.p.prepareToPlay (48000.0, block);
        r.run (music (48000));
        r.run (silence (48000 * 12));
        resting = stack.getNumResting();
        return r.run (music (48000, 5));
    };
    int resting = 0, awake = 0;
    const auto rested = play (true, resting), never = play (false, awake);
    CHECK (awake == 0);
    CHECK (resting == 7); // the flanger too: its sweep goes on meanwhile (see RestTests.cpp)
    CHECK (difference (rested, never) < 1.0e-5f);
}

TEST_CASE ("A long reverb rings out before it rests", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (E::riiverbi));
    setUnit (*stack.getLayout()[1], "riiverbi.decay", 20.0f);
    r.p.prepareToPlay (48000.0, block);
    r.run (music (24000));
    r.run (silence (48000 * 10));
    CHECK (rmsOf (r.run (silence (4800)), 0) > 1.0e-5f);
}

TEST_CASE ("Every ready-made stack loads, plays and is saved", "[stack]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("afax_stacks", "");
    stack.setUserFolder (folder);
    juce::StringArray names;
    const auto in = music (9600);
    for (const auto& preset : getStackPresets())
    {
        const auto name = juce::String::fromUTF8 (preset.name);
        INFO (name);
        CHECK (presetCategories().contains (name.upToFirstOccurrenceOf (": ", false, false)));
        CHECK (names.addIfNotAlreadyThere (name));
        CHECK (preset.steps.size() >= 2);
        CHECK (preset.steps.size() <= (size_t) Stack::maxUnits);
        for (const auto& step : preset.steps)
            CHECK (std::any_of (getFactoryPresets().begin(), getFactoryPresets().end(), [&] (const FactoryPreset& f)
                                { return f.effect == step.effect && juce::String::fromUTF8 (f.name) == juce::String::fromUTF8 (step.preset); }));
        REQUIRE (stack.load (preset));
        REQUIRE (stack.size() == (int) preset.steps.size());
        const auto out = r.run (in);
        CHECK (isFinite (out));
    }
    CHECK (names.size() >= 389);
    for (auto* drum : { "Kick", "Snare", "Hats", "Cymbals", "Percussion" })
        for (auto* genre : { "Pop", "Hip-Hop", "Trap", "Rock", "Metal", "Funk", "Jazz", "Reggae", "House", "Techno", "Drum and Bass", "Lo-Fi" })
            CHECK (std::count_if (names.begin(), names.end(), [&] (const juce::String& n) { return n.startsWith (juce::String (drum) + ": " + genre + ", "); }) == 1);

    // NiilBongo's multitrack kits: one for each of the eight tracks, and none for a track that is empty in the kit
    for (auto* kit : { "House", "Techno", "Trance", "DnB", "Tech DnB", "Jungle", "Hip-Hop", "Trap", "Synthwave", "Electro", "Breakbeat", "Lo-fi Chill", "Pop Rock", "GM Acoustic", "Metal", "Jazz",
                       "Latin", "Afro", "Middle Eastern", "Indian", "Orchestral", "Foley", "Metal and Bells", "Synthetic", "Cinematic Acoustic" })
        for (int track = 1; track <= 8; ++track)
        {
            INFO (kit << " " << track);
            const bool empty = track == 8 && juce::StringArray ({ "Breakbeat", "Pop Rock", "GM Acoustic", "Metal" }).contains (kit);
            CHECK (std::count_if (names.begin(), names.end(), [&] (const juce::String& n) { return n.startsWith ("Drums: NiilBongo " + juce::String (kit) + " " + juce::String (track) + ", "); }) == (empty ? 0 : 1));
        }

    const auto effects = effectsOf (stack);
    const auto unit = stack.getLayout().back();
    setUnit (*unit, "mix", 42.0f);
    stack.setOn (1, false);
    REQUIRE (stack.saveFile ("My own"));
    REQUIRE (stack.load (getStackPresets()[0]));
    REQUIRE (stack.getUserFiles().size() == 1);
    REQUIRE (stack.loadFile (stack.getUserFiles()[0]));
    CHECK (effectsOf (stack) == effects);
    CHECK (getUnit (*stack.getLayout().back(), "mix") == Catch::Approx (42.0).margin (0.1));
    CHECK (! stack.isOn (1));
    folder.deleteRecursively();
}

//==============================================================================
namespace
{
    /** A window that nobody sees, and what the mouse does in its strip. */
    struct Window
    {
        explicit Window (AfaxProcessor& p) : editor (p), bar (editor.getChainBar()) {}

        juce::Component& tile (int i)
        {
            const auto at = juce::Point<int> (21 + i * ChainBar::tileWidth + ChainBar::tileWidth / 2, ChainBar::height / 2);
            auto* c = bar.getComponentAt (at);
            REQUIRE (c != nullptr);
            REQUIRE (c != &bar);
            return *c;
        }

        juce::MouseEvent event (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool dragged)
        {
            const auto now = juce::Time::getCurrentTime();
            return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                     &c, &c, now, from, now, 1, dragged };
        }

        void click (int i, juce::Point<float> at = { 30.0f, 32.0f })
        {
            auto& t = tile (i);
            t.mouseDown (event (t, at, at, false));
            t.mouseUp (event (t, at, at, false));
        }

        void drag (int i, float by)
        {
            auto& t = tile (i);
            const juce::Point<float> from { 30.0f, 32.0f }, to { 30.0f + by, 32.0f };
            t.mouseDown (event (t, from, from, false));
            t.mouseDrag (event (t, to, from, true));
            t.mouseUp (event (t, to, from, true));
        }

        AfaxEditor editor;
        ChainBar& bar;
    };
} // namespace

TEST_CASE ("The chain's strip selects, moves and switches effects", "[stack][look]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    Window w (r.p);
    CHECK (w.editor.getChildComponent (0) == &w.editor.getView()); // tools and tests look for it there
    w.bar.choose (100 + (int) E::dissari, 1); // "+ Add effect"
    w.bar.choose (100 + (int) E::riiverbi, 2);
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari, E::riiverbi });
    CHECK (stack.getSelected() == 2);

    auto shownEffect = [&]
    {
        for (auto* c : w.editor.getView().getChildren())
            if (auto* box = dynamic_cast<juce::ComboBox*> (c); box != nullptr && box->getTitle() == "Effect")
                return static_cast<E> (box->getSelectedItemIndex());
        return E::count;
    };
    CHECK (shownEffect() == E::riiverbi);
    w.click (0);
    CHECK (stack.getSelected() == 0);
    CHECK (shownEffect() == E::iikuu);

    w.drag (0, 2.4f * ChainBar::tileWidth); // to the far edge of the last one
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::riiverbi, E::iikuu });
    CHECK (stack.getSelected() == 2); // the one that was moved stays chosen
    w.drag (2, -1.0f * ChainBar::tileWidth);
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::iikuu, E::riiverbi });
    w.drag (1, 0.8f * ChainBar::tileWidth); // onto its neighbour is enough
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::riiverbi, E::iikuu });
    w.drag (2, -0.8f * ChainBar::tileWidth);
    w.drag (1, 8.0f); // hardly moved: it stays
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::iikuu, E::riiverbi });

    w.click (0, { (float) ChainBar::tileWidth - 12.0f, 12.0f }); // its square
    CHECK (! stack.isOn (0));
    CHECK (stack.getSelected() == 1);
    w.click (0, { (float) ChainBar::tileWidth - 12.0f, 12.0f });
    CHECK (stack.isOn (0));

    // The arrows at the bottom of every tile.
    auto arrow = [&] (int i, int which) -> juce::Button&
    {
        auto* b = dynamic_cast<juce::Button*> (w.tile (i).getChildComponent (which));
        REQUIRE (b != nullptr);
        CHECK (b->isVisible());
        CHECK (w.tile (i).getLocalBounds().contains (b->getBounds()));
        CHECK (juce::jmin (b->getWidth(), b->getHeight()) >= 23); // big enough to hit
        return *b;
    };
    CHECK (! arrow (0, 0).isEnabled());
    CHECK (arrow (0, 1).isEnabled());
    CHECK (arrow (2, 0).isEnabled());
    CHECK (! arrow (2, 1).isEnabled());
    arrow (0, 1).onClick();
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::dissari, E::riiverbi });
    CHECK (stack.getSelected() == 1);
    arrow (0, 1).onClick(); // still on the same arrow: the same effect goes on
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::riiverbi, E::dissari });
    CHECK (stack.getSelected() == 2);
    arrow (0, 1).onClick(); // it is at the end
    CHECK (effectsOf (stack) == std::vector<E> { E::iikuu, E::riiverbi, E::dissari });
    w.bar.arrowLeft(); // the mouse was elsewhere: now it is the one under the arrow
    arrow (0, 1).onClick();
    CHECK (effectsOf (stack) == std::vector<E> { E::riiverbi, E::iikuu, E::dissari });
    arrow (2, 0).onClick();
    arrow (2, 0).onClick();
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::riiverbi, E::iikuu });
    w.bar.arrowLeft();
    arrow (2, 0).onClick();
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::iikuu, E::riiverbi });

    auto& tile = w.tile (1);
    const juce::ModifierKeys command (juce::ModifierKeys::commandModifier);
    CHECK (tile.keyPressed ({ juce::KeyPress::rightKey, command, 0 }));
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::riiverbi, E::iikuu });
    CHECK (w.bar.keyPressed ({ 'Z', command, 0 }));
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::iikuu, E::riiverbi });
    CHECK (w.tile (1).keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::riiverbi });
    w.bar.choose (200 + (int) E::chorus, 1); // "Replace with"
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::chorus });
    CHECK (shownEffect() == E::chorus);
    w.bar.choose (300 + (int) E::loyly, 1); // "Add in front of it"
    CHECK (effectsOf (stack) == std::vector<E> { E::dissari, E::loyly, E::chorus });
}

TEST_CASE ("The effect on screen can leave the chain", "[stack][look]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (E::masteri));
    Window w (r.p);
    for (int i = 0; i < 3; ++i)
    {
        w.editor.getView().pollNow();
        REQUIRE (stack.remove (1)); // by undo in the host, or by loading a project
        r.run (silence (4096));
        r.p.serviceEffects();
        w.editor.getView().pollNow(); // the old window is still there for a moment
        w.bar.refresh();
        w.editor.getView().pollNow();
        r.p.getUndo().undo();
        w.bar.refresh();
    }
    CHECK (stack.size() == 2);
}

TEST_CASE ("Every effect can be added, and its window fits", "[stack][look]")
{
    Rig r (E::iikuu);
    auto& stack = r.p.getStack();
    for (const auto& info : getAllEffects())
    {
        const auto name = juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size());
        INFO (name);
        CHECK (type::width (type::medium (type::label), name) <= (float) (ChainBar::tileWidth - 10));
        const Inks inks (info.palette);
        CHECK (contrastRatio (inks.headerInk, inks.header) >= 4.5f);
        REQUIRE (stack.add (info.id));
        for (bool advanced : { false, true })
        {
            stack.getLayout()[1]->setUiAdvanced (advanced);
            AfaxEditor editor (r.p);
            editor.getView().pollNow();
            CHECK (editor.createComponentSnapshot (editor.getLocalBounds(), true, 0.5f).isValid());
        }
        REQUIRE (stack.remove (1));
    }
    CHECK (contrastRatio (ChainBar::Colours::ink, ChainBar::Colours::back) >= 7.0f);
    CHECK (contrastRatio (ChainBar::Colours::ink, ChainBar::Colours::key) >= 7.0f);
    CHECK (contrastRatio (ChainBar::Colours::quiet, ChainBar::Colours::off) >= 4.5f);

    // Every ready-made stack is in the menu once.
    Window w (r.p);
    std::map<int, int> seen;
    const auto menu = w.bar.makeStacksMenu();
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
        if (const int id = it.getItem().itemID; id >= 1000 && id < 5000)
            ++seen[id];
    CHECK (seen.size() == getStackPresets().size());
    for (const auto& [id, times] : seen)
        CHECK (times == 1);

    // Eight tiles and both keys fit next to each other.
    while (stack.add (E::iikuu)) {}
    w.bar.refresh();
    for (auto* a : w.bar.getChildren())
    {
        CHECK (w.bar.getLocalBounds().contains (a->getBounds()));
        for (auto* b : w.bar.getChildren())
            CHECK ((a == b || ! a->getBounds().intersects (b->getBounds())));
    }
}
