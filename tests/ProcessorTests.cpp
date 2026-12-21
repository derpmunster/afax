#include "PluginProcessor.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace afax;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    void fillSine (juce::AudioBuffer<float>& b, int offset)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (float) (offset + i) / (float) sr));
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    void setParam (AfaxProcessor& p, const char* id, float plainValue)
    {
        auto* param = p.getState().getParameter (id);
        REQUIRE (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        p.serviceEffects(); // what the message-thread timer does in a host
    }

    void configure (AfaxProcessor& p, int blockSize)
    {
        // Main stereo in/out, sidechain disabled (the default in most hosts).
        p.setPlayConfigDetails (2, 2, sr, blockSize);
        p.prepareToPlay (sr, blockSize);
    }

    struct JuceInit
    {
        juce::ScopedJuceInitialiser_GUI init;
    };
} // namespace

TEST_CASE ("Processor exposes the global parameters", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    for (auto* id : { ParamIDs::effect, ParamIDs::inGain, ParamIDs::outGain, ParamIDs::mix, ParamIDs::bypass, ParamIDs::delta, ParamIDs::gainMatch })
        CHECK (p.getState().getParameter (id) != nullptr);
    CHECK (p.getBypassParameter() != nullptr);
}

TEST_CASE ("Default effect (Iikuu, flat) passes audio through unchanged", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, block);

    juce::AudioBuffer<float> buf (2, block), ref (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    ref.makeCopyOf (buf);
    p.processBlock (buf, midi);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < block; ++i)
            REQUIRE (buf.getSample (ch, i) == Catch::Approx (ref.getSample (ch, i)).margin (1e-6));
}

TEST_CASE ("Output gain of -6 dB halves the level", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    setParam (p, ParamIDs::outGain, -6.0206f);
    configure (p, block);

    juce::AudioBuffer<float> buf (2, block), ref (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    ref.makeCopyOf (buf);
    p.processBlock (buf, midi);

    for (int i = 0; i < block; ++i)
        CHECK (buf.getSample (0, i) == Catch::Approx (ref.getSample (0, i) * 0.5f).margin (1e-4));
}

TEST_CASE ("Switching effects mid-stream stays finite and click-free", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, block);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    float prev = 0.0f;
    for (int k = 0; k < 200; ++k)
    {
        // Effects that leave a quiet sine mostly intact, so any jump would be the switch itself.
        static constexpr EffectId gentle[] = { EffectId::iikuu, EffectId::limitteri, EffectId::diilei,
                                               EffectId::riiverbi, EffectId::diiassari, EffectId::presoori };
        if (k % 7 == 0)
            setParam (p, ParamIDs::effect, (float) gentle[(size_t) (k / 7) % std::size (gentle)]);
        fillSine (buf, k * block);
        p.processBlock (buf, midi);
        REQUIRE (allFinite (buf));
        // Max step of a 0.5-amplitude 440 Hz sine at 48 kHz is ~0.029; echoes and reverb add a little.
        for (int i = 0; i < block; ++i)
        {
            const float s = buf.getSample (0, i);
            REQUIRE (std::abs (s - prev) < 0.1f);
            prev = s;
        }
    }
}

TEST_CASE ("Blocks larger than announced are handled without reallocation", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, 64);

    juce::AudioBuffer<float> buf (2, 1000), ref (2, 1000);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    ref.makeCopyOf (buf);
    p.processBlock (buf, midi);
    for (int i = 0; i < 1000; ++i)
        REQUIRE (buf.getSample (1, i) == Catch::Approx (ref.getSample (1, i)).margin (1e-6));
}

TEST_CASE ("State round-trips through save and load", "[processor][state]")
{
    JuceInit j;
    juce::MemoryBlock saved;
    {
        AfaxProcessor p;
        setParam (p, ParamIDs::effect, (float) EffectId::limitteri);
        setParam (p, ParamIDs::mix, 42.0f);
        p.getStateInformation (saved);
    }

    AfaxProcessor q;
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (q.getSelectedEffect() == EffectId::limitteri);
    CHECK (q.getState().getRawParameterValue (ParamIDs::mix)->load() == Catch::Approx (42.0f).margin (0.05));
}

TEST_CASE ("Only the selected effect is prepared", "[processor][resources]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, block);
    auto& host = p.getEffectHost();
    CHECK (host.getNumPrepared() == 1);
    CHECK (host.isPrepared ((int) EffectId::iikuu));

    setParam (p, ParamIDs::effect, (float) EffectId::riiverbi);
    // Run past the crossfade, then let the service free the old effect.
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (int k = 0; k < 20; ++k)
    {
        fillSine (buf, k * block);
        p.processBlock (buf, midi);
    }
    p.serviceEffects();

    CHECK (p.getActiveEffect() == EffectId::riiverbi);
    CHECK (host.getNumPrepared() == 1);
    CHECK (host.isPrepared ((int) EffectId::riiverbi));
    CHECK_FALSE (host.isPrepared ((int) EffectId::iikuu));

    p.releaseResources();
    CHECK (host.getNumPrepared() == 0);
}

TEST_CASE ("Real-time switch waits until the new effect is prepared", "[processor][resources]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, block);

    auto* param = p.getState().getParameter (ParamIDs::effect);
    param->setValueNotifyingHost (param->convertTo0to1 ((float) EffectId::diilei)); // no service yet

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    p.processBlock (buf, midi);
    CHECK (p.getActiveEffect() == EffectId::iikuu);

    p.serviceEffects();
    p.processBlock (buf, midi);
    CHECK (p.getActiveEffect() == EffectId::diilei);
}

TEST_CASE ("Offline rendering switches effect immediately", "[processor][resources]")
{
    JuceInit j;
    AfaxProcessor p;
    p.setNonRealtime (true);
    configure (p, block);

    auto* param = p.getState().getParameter (ParamIDs::effect);
    param->setValueNotifyingHost (param->convertTo0to1 ((float) EffectId::limitteri));

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    p.processBlock (buf, midi);
    CHECK (p.getActiveEffect() == EffectId::limitteri);
}

TEST_CASE ("Sidechain bus is offered and optional", "[processor][sidechain]")
{
    JuceInit j;
    AfaxProcessor p;
    REQUIRE (p.getBusCount (true) == 2);

    auto layout = p.getBusesLayout();
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    CHECK (p.checkBusesLayoutSupported (layout));
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::disabled();
    CHECK (p.checkBusesLayoutSupported (layout));
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::create5point1();
    CHECK_FALSE (p.checkBusesLayoutSupported (layout));
}

TEST_CASE ("Processing with the sidechain enabled leaves the main signal intact", "[processor][sidechain]")
{
    JuceInit j;
    AfaxProcessor p;
    auto layout = p.getBusesLayout();
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    REQUIRE (p.setBusesLayout (layout));
    p.prepareToPlay (sr, block);

    juce::AudioBuffer<float> buf (4, block), ref (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    for (int ch = 2; ch < 4; ++ch)
        buf.applyGain (ch, 0, block, 0.25f); // key signal
    ref.makeCopyOf (buf);
    p.processBlock (buf, midi);
    for (int i = 0; i < block; ++i)
        REQUIRE (buf.getSample (0, i) == Catch::Approx (ref.getSample (0, i)).margin (1e-6));
}

TEST_CASE ("Output gain applies to the whole signal, even at Mix 0", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    setParam (p, ParamIDs::mix, 0.0f);
    setParam (p, ParamIDs::outGain, -6.0206f);
    configure (p, block);

    juce::AudioBuffer<float> buf (2, block), ref (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    ref.makeCopyOf (buf);
    p.processBlock (buf, midi);
    for (int i = 0; i < block; ++i)
        CHECK (buf.getSample (0, i) == Catch::Approx (ref.getSample (0, i) * 0.5f).margin (1e-4));
}

TEST_CASE ("Delta on a pass-through effect is silent", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    setParam (p, ParamIDs::delta, 1.0f);
    configure (p, block);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    p.processBlock (buf, midi);
    CHECK (buf.getMagnitude (0, block) < 1e-6f);
}

TEST_CASE ("Meters report input and output peaks", "[processor][meters]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p, block);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    fillSine (buf, 0);
    p.processBlock (buf, midi);
    CHECK (p.getMeters().inPeak[0].load() == Catch::Approx (0.5f).margin (0.01));
    CHECK (p.getMeters().outPeak[1].load() == Catch::Approx (0.5f).margin (0.01));
}

TEST_CASE ("Knob readouts never show stray digits", "[processor][ui]")
{
    // juce::String (v, 0) prints every digit ("12.7857 dB"); readouts must stay short at any value,
    // including the in-between values automation and dragging produce.
    AfaxProcessor processor;
    for (auto* p : processor.getParameters())
    {
        auto* f = dynamic_cast<juce::AudioParameterFloat*> (p);
        if (f == nullptr)
            continue;
        for (int i = 0; i <= 200; ++i)
        {
            const float norm = (float) i / 200.0f * 0.9973f + 0.0011f; // avoid round numbers
            const auto text = static_cast<juce::AudioProcessorParameter*> (f)->getText (norm, 0);
            int run = -1; // digits after the last '.', or -1 when not inside a decimal part
            int longest = 0;
            for (auto c : text)
            {
                if (c == '.')
                    run = 0;
                else if (juce::CharacterFunctions::isDigit (c) && run >= 0)
                    longest = std::max (longest, ++run);
                else
                    run = -1;
            }
            INFO (f->paramID << " = " << text);
            CHECK (longest <= 2);
        }
    }
}
