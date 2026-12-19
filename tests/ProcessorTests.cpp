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
    for (auto* id : { ParamIDs::effect, ParamIDs::inGain, ParamIDs::outGain, ParamIDs::mix, ParamIDs::bypass })
        CHECK (p.getState().getParameter (id) != nullptr);
    CHECK (p.getBypassParameter() != nullptr);
}

TEST_CASE ("Default settings pass audio through unchanged for every effect", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);

    for (int e = 0; e < numEffects; ++e)
    {
        setParam (p, ParamIDs::effect, (float) e);
        juce::AudioBuffer<float> buf (2, block), ref (2, block);
        juce::MidiBuffer midi;

        // Let the switch crossfade finish.
        for (int k = 0; k < 20; ++k)
        {
            fillSine (buf, k * block);
            p.processBlock (buf, midi);
        }

        fillSine (buf, 0);
        ref.makeCopyOf (buf);
        p.processBlock (buf, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
                REQUIRE (buf.getSample (ch, i) == Catch::Approx (ref.getSample (ch, i)).margin (1e-6));
    }
}

TEST_CASE ("Output gain of -6 dB halves the level", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, sr, block);
    setParam (p, ParamIDs::outGain, -6.0206f);
    p.prepareToPlay (sr, block);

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
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    float prev = 0.0f;
    for (int k = 0; k < 200; ++k)
    {
        if (k % 7 == 0)
            setParam (p, ParamIDs::effect, (float) ((k / 7) % numEffects));
        fillSine (buf, k * block);
        p.processBlock (buf, midi);
        REQUIRE (allFinite (buf));
        // Max step of a 0.5-amplitude 440 Hz sine at 48 kHz is ~0.029.
        for (int i = 0; i < block; ++i)
        {
            const float s = buf.getSample (0, i);
            REQUIRE (std::abs (s - prev) < 0.05f);
            prev = s;
        }
    }
}

TEST_CASE ("Blocks larger than announced are handled without reallocation", "[processor]")
{
    JuceInit j;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, sr, 64);
    p.prepareToPlay (sr, 64);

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
