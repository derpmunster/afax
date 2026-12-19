// DSP checks for the 13 real effects: stability, silence, ceilings and neutral settings.
#include "PluginProcessor.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace afax;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct JuceInit
    {
        juce::ScopedJuceInitialiser_GUI init;
    };

    void setParam (AfaxProcessor& p, const juce::String& id, float plainValue)
    {
        auto* param = p.getState().getParameter (id);
        INFO ("parameter " << id);
        REQUIRE (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        p.serviceEffects();
    }

    void configure (AfaxProcessor& p)
    {
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
    }

    void sine (juce::AudioBuffer<float>& b, int offset, float freq, float amp)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * std::sin (2.0f * juce::MathConstants<float>::pi * freq * (float) (offset + i) / (float) sr));
    }

    void noise (juce::AudioBuffer<float>& b, juce::Random& rng, float amp)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (rng.nextFloat() * 2.0f - 1.0f));
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    void selectAndSettle (AfaxProcessor& p, EffectId id)
    {
        setParam (p, ParamIDs::effect, (float) id);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        for (int k = 0; k < 12; ++k) // past the 30 ms switch crossfade
        {
            buf.clear();
            p.processBlock (buf, midi);
        }
        p.serviceEffects();
        REQUIRE (p.getActiveEffect() == id);
    }

    juce::String key (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }

    double rms (const juce::AudioBuffer<float>& b, int ch)
    {
        double sum = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
            sum += (double) b.getSample (ch, i) * b.getSample (ch, i);
        return std::sqrt (sum / b.getNumSamples());
    }
} // namespace

TEST_CASE ("Every effect stays finite and bounded at default settings, and falls silent after its tail", "[dsp]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);

    for (const auto& info : getAllEffects())
    {
        INFO ("effect " << key (info.id));
        selectAndSettle (p, info.id);

        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        for (int k = 0; k < 400; ++k) // ~2 s of a loud sine
        {
            sine (buf, k * block, 220.0f, 0.7f);
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            peak = std::max (peak, buf.getMagnitude (0, block));
        }
        CHECK (peak < 4.0f); // nothing runs away (+12 dBFS is a generous bound)
        CHECK (peak > 0.01f); // and something comes out

        const double tail = std::min (12.0, p.getTailLengthSeconds()) + 1.0;
        const int tailBlocks = (int) std::ceil (tail * sr / block);
        for (int k = 0; k < tailBlocks; ++k)
        {
            buf.clear();
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
        }
        CHECK (buf.getMagnitude (0, block) < 1.0e-3f);
    }
}

TEST_CASE ("Random parameter automation never produces NaN, Inf or runaway output", "[dsp][fuzz]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    juce::Random rng (20261219);

    for (const auto& info : getAllEffects())
    {
        INFO ("effect " << key (info.id));
        selectAndSettle (p, info.id);

        // Collect this effect's parameters from its group.
        std::vector<juce::RangedAudioParameter*> params;
        const auto prefix = key (info.id) + ".";
        for (auto* param : p.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                if (ranged->getParameterID().startsWith (prefix))
                    params.push_back (ranged);
        REQUIRE (! params.empty());

        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        for (int k = 0; k < 300; ++k)
        {
            if (k % 6 == 0)
            {
                auto* param = params[(size_t) rng.nextInt ((int) params.size())];
                param->setValueNotifyingHost (rng.nextFloat());
                p.serviceEffects();
            }
            noise (buf, rng, 0.5f);
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            REQUIRE (buf.getMagnitude (0, block) < 32.0f);
        }

        // Put the defaults back so the next effect starts clean.
        for (auto* param : params)
            param->setValueNotifyingHost (param->getDefaultValue());
        p.serviceEffects();
    }
}

TEST_CASE ("Limitteri never lets a sample past its ceiling", "[dsp][limitteri]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::limitteri);
    setParam (p, "limitteri.gain", 12.0f);
    setParam (p, "limitteri.ceiling", -1.0f);

    const float ceiling = juce::Decibels::decibelsToGain (-1.0f);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (7);
    float peak = 0.0f;
    for (int k = 0; k < 600; ++k)
    {
        // A sine with sudden drum-like bursts on top.
        sine (buf, k * block, 110.0f, 0.6f);
        if (k % 20 == 0)
            for (int i = 0; i < 64; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    buf.addSample (ch, i, (rng.nextFloat() * 2.0f - 1.0f) * 0.9f);
        p.processBlock (buf, midi);
        if (k > 20)
            peak = std::max (peak, std::max (buf.getMagnitude (0, 0, block), buf.getMagnitude (1, 0, block)));
    }
    CHECK (peak <= ceiling * 1.001f);
    CHECK (peak > ceiling * 0.8f); // and it actually drives up to the ceiling
}

TEST_CASE ("Iikuu at default settings is bit-transparent", "[dsp][iikuu]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::iikuu);

    juce::AudioBuffer<float> buf (2, block), ref (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    for (int k = 0; k < 20; ++k)
    {
        noise (buf, rng, 0.5f);
        ref.makeCopyOf (buf);
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
            REQUIRE (buf.getSample (0, i) == Catch::Approx (ref.getSample (0, i)).margin (1e-6));
    }
}

TEST_CASE ("Iikuu bell boosts by its gain at its centre frequency", "[dsp][iikuu]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::iikuu);
    setParam (p, "iikuu.b3type", 0.0f); // Bell
    setParam (p, "iikuu.b3freq", 1000.0f);
    setParam (p, "iikuu.b3gain", 6.0f);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    double inRms = 0.0, outRms = 0.0;
    for (int k = 0; k < 80; ++k)
    {
        sine (buf, k * block, 1000.0f, 0.1f);
        const double in = rms (buf, 0);
        p.processBlock (buf, midi);
        if (k >= 40)
        {
            inRms += in;
            outRms += rms (buf, 0);
        }
    }
    CHECK (juce::Decibels::gainToDecibels (outRms / inRms) == Catch::Approx (6.0).margin (0.3));
}

TEST_CASE ("Moltibandi with no compression sums back to a flat response", "[dsp][moltibandi]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::moltibandi);
    for (auto* name : { "lowamount", "midamount", "highamount", "upward" })
        setParam (p, juce::String ("moltibandi.") + name, 0.0f);

    for (float freq : { 60.0f, 200.0f, 1000.0f, 3000.0f, 8000.0f })
    {
        INFO ("frequency " << freq);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        double inRms = 0.0, outRms = 0.0;
        for (int k = 0; k < 120; ++k)
        {
            sine (buf, k * block, freq, 0.25f);
            const double in = rms (buf, 0);
            p.processBlock (buf, midi);
            if (k >= 60)
            {
                inRms += in;
                outRms += rms (buf, 0);
            }
        }
        CHECK (juce::Decibels::gainToDecibels (outRms / inRms) == Catch::Approx (0.0).margin (0.2));
    }
}

TEST_CASE ("Presoori reduces gain above threshold and reports it", "[dsp][presoori]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::presoori);
    setParam (p, "presoori.threshold", -30.0f);
    setParam (p, "presoori.ratio", 4.0f);
    setParam (p, "presoori.makeup", 0.0f);
    setParam (p, "presoori.automakeup", 0.0f);

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    double inRms = 0.0, outRms = 0.0;
    for (int k = 0; k < 200; ++k)
    {
        sine (buf, k * block, 440.0f, 0.5f);
        const double in = rms (buf, 0);
        p.processBlock (buf, midi);
        if (k >= 150)
        {
            inRms += in;
            outRms += rms (buf, 0);
        }
    }
    CHECK (juce::Decibels::gainToDecibels (outRms / inRms) < -6.0);
    CHECK (p.getEffectHost().get ((int) EffectId::presoori).getGainReductionDb() > 6.0f);
}

TEST_CASE ("Diilei repeats the input after the set delay time", "[dsp][diilei]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::diilei);
    setParam (p, "diilei.sync", 0.0f);
    setParam (p, "diilei.time", 100.0f);
    setParam (p, "diilei.mode", 0.0f); // Digital
    setParam (p, "diilei.mod", 0.0f);
    setParam (p, "diilei.drive", 0.0f);
    setParam (p, "diilei.lowcut", 20.0f);
    setParam (p, "diilei.tone", 20000.0f);
    setParam (p, "diilei.killdry", 1.0f);

    // Let the delay time glide to its new setting, then send one click and find the first echo.
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (int k = 0; k < 400; ++k)
    {
        buf.clear();
        p.processBlock (buf, midi);
    }
    int firstEcho = -1;
    for (int k = 0; k < 40 && firstEcho < 0; ++k)
    {
        buf.clear();
        if (k == 0)
            buf.setSample (0, 0, 1.0f), buf.setSample (1, 0, 1.0f);
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
            if (std::abs (buf.getSample (0, i)) > 0.05f)
            {
                firstEcho = k * block + i;
                break;
            }
    }
    CHECK (firstEcho == Catch::Approx (4800).margin (8));
}
