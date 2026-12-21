// DSP checks for the 14 real effects: stability, silence, ceilings and neutral settings.
#include "PluginProcessor.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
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

TEST_CASE ("Kuri-Kalle never lets a sample past its ceiling", "[dsp][limitteri]")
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

TEST_CASE ("Chorus detune follows Depth in cents, whatever the Rate", "[dsp][chorus]")
{
    const float rate = GENERATE (0.5f, 1.0f, 3.0f);
    const float depth = GENERATE (40.0f, 80.0f); // 20 and 40 cents
    INFO ("rate " << rate << " Hz, depth " << depth << " %");
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::chorus);
    for (const auto& [name, value] : std::initializer_list<std::pair<const char*, float>> {
             { "killdry", 1.0f }, { "level", 100.0f }, { "voices", 0.0f }, { "style", 0.0f }, { "drift", 0.0f },
             { "warmth", 0.0f }, { "lowcut", 20.0f }, { "tone", 20000.0f }, { "rate", rate }, { "depth", depth } })
        setParam (p, juce::String ("chorus.") + name, value);

    // Pitch of a 2 kHz tone from its zero crossings, over 20 cycles at a time.
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    std::vector<double> crossings;
    float last = 0.0f;
    for (int k = 0; k < (int) (5.0 * sr) / block; ++k)
    {
        sine (buf, k * block, 2000.0f, 0.25f);
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            const float x = buf.getSample (0, i);
            if (k * block > (int) sr && last < 0.0f && x >= 0.0f)
                crossings.push_back (k * block + i - (double) x / ((double) x - last));
            last = x;
        }
    }
    double sharpest = 0.0, flattest = 0.0;
    for (size_t i = 20; i < crossings.size(); ++i)
    {
        const double hz = 20.0 * sr / (crossings[i] - crossings[i - 20]);
        const double cents = 1200.0 * std::log2 (hz / 2000.0);
        sharpest = std::max (sharpest, cents);
        flattest = std::min (flattest, cents);
    }
    const double expected = 0.5 * depth;
    CHECK (sharpest == Catch::Approx (expected).epsilon (0.08));
    CHECK (-flattest == Catch::Approx (expected).epsilon (0.08));
}

TEST_CASE ("Chorus level at zero is the dry sound, and Width at zero keeps it mono", "[dsp][chorus]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    selectAndSettle (p, EffectId::chorus);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    auto run = [&] (auto&& perSample)
    {
        for (int k = 0; k < 400; ++k)
        {
            sine (buf, k * block, 440.0f, 0.25f);
            const juce::AudioBuffer<float> dry (buf);
            p.processBlock (buf, midi);
            if (k >= 300)
                for (int i = 0; i < block; ++i)
                    perSample (dry.getSample (0, i), buf.getSample (0, i), buf.getSample (1, i));
        }
    };

    float most = 0.0f;
    run ([&] (float, float l, float r) { most = std::max (most, std::abs (l - r)); });
    CHECK (most > 0.01f); // stereo by default, from a mono input

    setParam (p, "chorus.width", 0.0f);
    most = 0.0f;
    run ([&] (float, float l, float r) { most = std::max (most, std::abs (l - r)); });
    CHECK (most < 1.0e-4f);

    setParam (p, "chorus.level", 0.0f);
    most = 0.0f;
    run ([&] (float x, float l, float) { most = std::max (most, std::abs (l - x)); });
    CHECK (most < 1.0e-4f);
}

TEST_CASE ("Chorus Poly 60 modes ignore Rate, Depth and Voices, and sweep the sides in opposite directions", "[dsp][chorus]")
{
    auto render = [] (float styleIndex, float rate, float depth, float voices)
    {
        JuceInit j;
        AfaxProcessor p;
        configure (p);
        selectAndSettle (p, EffectId::chorus);
        setParam (p, "chorus.style", styleIndex);
        setParam (p, "chorus.rate", rate);
        setParam (p, "chorus.depth", depth);
        setParam (p, "chorus.voices", voices);
        setParam (p, "chorus.level", 100.0f);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        std::vector<float> left, right;
        for (int k = 0; k < 200; ++k)
        {
            sine (buf, k * block, 440.0f, 0.25f);
            p.processBlock (buf, midi);
            for (int i = 0; i < block; ++i)
            {
                left.push_back (buf.getSample (0, i));
                right.push_back (buf.getSample (1, i));
            }
        }
        return std::pair { left, right };
    };

    for (const float mode : { 4.0f, 5.0f, 6.0f })
    {
        INFO ("style " << mode);
        const auto a = render (mode, 0.1f, 10.0f, 0.0f);
        const auto b = render (mode, 6.0f, 90.0f, 7.0f);
        float differs = 0.0f, stereo = 0.0f;
        for (size_t i = 0; i < a.first.size(); ++i)
        {
            differs = std::max (differs, std::abs (a.first[i] - b.first[i]));
            stereo = std::max (stereo, std::abs (a.first[i] - a.second[i]));
            REQUIRE (std::isfinite (a.first[i]));
        }
        CHECK (differs < 1.0e-5f); // fixed like the original's buttons
        CHECK (stereo > 0.01f);    // the inverted sweep makes a mono input stereo
    }
}

TEST_CASE ("Distortion cabinets roll off the fizz above the speaker's range", "[dsp][dissari]")
{
    auto highBandRms = [] (float cabinet)
    {
        JuceInit j;
        AfaxProcessor p;
        configure (p);
        selectAndSettle (p, EffectId::dissari);
        setParam (p, "dissari.character", 11.0f); // British Stack
        setParam (p, "dissari.drive", 30.0f);
        setParam (p, "dissari.cabinet", cabinet);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        std::vector<float> out;
        for (int k = 0; k < 200; ++k)
        {
            noise (buf, rng, 0.3f);
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            if (k >= 100)
                for (int i = 0; i < block; ++i)
                    out.push_back (buf.getSample (0, i));
        }
        constexpr int order = 13, size = 1 << order;
        juce::dsp::FFT fft (order);
        double high = 0.0, all = 0.0;
        for (size_t start = 0; start + size <= out.size(); start += size)
        {
            std::vector<float> data (2 * size, 0.0f);
            std::copy (out.begin() + (long) start, out.begin() + (long) start + size, data.begin());
            fft.performFrequencyOnlyForwardTransform (data.data());
            for (int bin = 1; bin < size / 2; ++bin)
            {
                const double power = (double) data[(size_t) bin] * data[(size_t) bin];
                all += power;
                if (bin * sr / size > 8000.0)
                    high += power;
            }
        }
        return high / all; // the share of the sound above 8 kHz, whatever Auto Gain does to the level
    };
    const double open = highBandRms (0.0f);
    const double cab = highBandRms (3.0f); // 4x12 British
    CHECK (juce::Decibels::gainToDecibels (std::sqrt (cab / open)) < -10.0);
}

TEST_CASE ("Bitcrusher models stay finite, and Broken Digital freezes and drops out", "[dsp][bittikrassari]")
{
    for (const float model : { 1.0f, 2.0f, 3.0f })
    {
        INFO ("model " << model);
        JuceInit j;
        AfaxProcessor p;
        configure (p);
        selectAndSettle (p, EffectId::bittikrassari);
        setParam (p, "bittikrassari.model", model);
        setParam (p, "bittikrassari.bits", 12.0f);
        setParam (p, "bittikrassari.rate", 32000.0f);
        setParam (p, "bittikrassari.glitch", 100.0f);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        int longestRun = 0, run = 0;
        float last = 0.0f;
        for (int k = 0; k < 400; ++k)
        {
            sine (buf, k * block, 220.0f, 0.4f);
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            for (int i = 0; i < block; ++i)
            {
                const float y = buf.getSample (0, i);
                run = (std::abs (y - last) < 1.0e-7f) ? run + 1 : 0;
                longestRun = std::max (longestRun, run);
                last = y;
            }
        }
        if (model > 2.5f)
            CHECK (longestRun > (int) (0.01 * sr)); // at least one 10 ms freeze or dropout
        else
            CHECK (longestRun < (int) (0.002 * sr)); // a 220 Hz sine never holds still that long
    }
}

TEST_CASE ("Nakkimuki Lard lifts the hits of a drum loop, and every source stays finite", "[dsp][nakkimuki]")
{
    // A kick-like hit every 250 ms: a decaying 70 Hz body plus a short noise click.
    auto measure = [] (float lard, float source)
    {
        JuceInit j;
        AfaxProcessor p;
        configure (p);
        selectAndSettle (p, EffectId::nakkimuki);
        setParam (p, "nakkimuki.source", source);
        setParam (p, "nakkimuki.fat", 60.0f);
        setParam (p, "nakkimuki.lard", lard);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        juce::Random rng (7);
        const int period = (int) (0.25 * sr);
        double attackDb = 0.0, bodyDb = 0.0;
        int hits = 0;
        std::vector<float> hit ((size_t) period);
        int pos = 0;
        for (int k = 0; k < 1200; ++k)
        {
            for (int i = 0; i < block; ++i)
            {
                const int t = (pos + i) % period;
                const float ts = (float) t / (float) sr;
                const float x = 0.12f * std::exp (-ts / 0.04f) * std::sin (2.0f * juce::MathConstants<float>::pi * 70.0f * ts)
                                + 0.06f * std::exp (-ts / 0.003f) * (rng.nextFloat() * 2.0f - 1.0f);
                buf.setSample (0, i, x);
                buf.setSample (1, i, x);
            }
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            for (int i = 0; i < block; ++i)
            {
                const int t = (pos + i) % period;
                hit[(size_t) t] = buf.getSample (0, i);
                if (t == period - 1 && pos + i > (int) (2.0 * sr)) // skip the first 2 s while Auto Gain settles
                {
                    float peak = 0.0f;
                    for (int s = 0; s < (int) (0.005 * sr); ++s)
                        peak = std::max (peak, std::abs (hit[(size_t) s]));
                    double body = 0.0;
                    const int b0 = (int) (0.06 * sr), b1 = (int) (0.15 * sr);
                    for (int s = b0; s < b1; ++s)
                        body += (double) hit[(size_t) s] * hit[(size_t) s];
                    attackDb += juce::Decibels::gainToDecibels (peak);
                    bodyDb += juce::Decibels::gainToDecibels ((float) std::sqrt (body / (b1 - b0)));
                    ++hits;
                }
            }
            pos += block;
        }
        REQUIRE (hits > 0);
        return std::pair { attackDb / hits, bodyDb / hits };
    };

    const auto [dryAttack, dryBody] = measure (0.0f, 0.0f);
    const auto [lardAttack, lardBody] = measure (100.0f, 0.0f);
    INFO ("attack-to-body " << dryAttack - dryBody << " dB without Lard, " << lardAttack - lardBody << " dB with it");
    CHECK ((lardAttack - lardBody) > (dryAttack - dryBody) + 3.0);

    for (const float source : { 5.0f, 6.0f, 7.0f, 8.0f })
    {
        INFO ("source " << source);
        const auto [attack, body] = measure (60.0f, source);
        CHECK (std::isfinite (attack));
        CHECK (attack < 0.0);
    }
}

TEST_CASE ("Loyly Warmth adds harmonics, Grain follows the music, and Wobble bends the pitch", "[dsp][loyly]")
{
    // Plays a sine through Löyly and returns the last second of the left channel.
    auto play = [] (std::initializer_list<std::pair<const char*, float>> settings, float freq, float amp)
    {
        JuceInit j;
        AfaxProcessor p;
        configure (p);
        selectAndSettle (p, EffectId::loyly);
        setParam (p, "loyly.grain", 0.0f);
        for (const auto& [name, value] : settings)
            setParam (p, juce::String ("loyly.") + name, value);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        std::vector<float> out;
        const int blocks = (int) (2.0 * sr / block);
        for (int k = 0; k < blocks; ++k)
        {
            sine (buf, k * block, freq, amp);
            p.processBlock (buf, midi);
            REQUIRE (allFinite (buf));
            if (k >= blocks / 2)
                for (int i = 0; i < block; ++i)
                    out.push_back (buf.getSample (0, i));
        }
        return out;
    };
    auto level = [] (const std::vector<float>& x, float freq)
    {
        // Goertzel: amplitude of one frequency.
        const double w = 2.0 * juce::MathConstants<double>::pi * freq / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (float v : x)
        {
            const double s0 = v + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) * 2.0 / (double) x.size();
    };

    SECTION ("Warmth adds harmonics in every character")
    {
        for (const float character : { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f })
        {
            INFO ("character " << character);
            const auto clean = play ({ { "warmth", 0.0f }, { "character", character } }, 200.0f, 0.3f);
            const auto warm = play ({ { "warmth", 90.0f }, { "character", character } }, 200.0f, 0.3f);
            auto harmonics = [&] (const std::vector<float>& x) { return (level (x, 400.0f) + level (x, 600.0f)) / level (x, 200.0f); };
            INFO ("clean " << juce::Decibels::gainToDecibels ((float) harmonics (clean)) << " dB, warm " << juce::Decibels::gainToDecibels ((float) harmonics (warm)) << " dB, h2 " << level (warm, 400.0f) << " h3 " << level (warm, 600.0f) << " f " << level (warm, 200.0f));
            CHECK (juce::Decibels::gainToDecibels ((float) harmonics (warm)) > juce::Decibels::gainToDecibels ((float) harmonics (clean)) + 15.0f);
        }
    }

    SECTION ("Grain adds noise while the music plays")
    {
        const auto quiet = play ({ { "grain", 0.0f } }, 200.0f, 0.3f);
        const auto grainy = play ({ { "grain", 100.0f } }, 200.0f, 0.3f);
        // Energy away from the tone and its first harmonics: 7.3 kHz is nowhere near either.
        CHECK (level (grainy, 7300.0f) > 10.0 * level (quiet, 7300.0f) + 1.0e-6);
    }

    SECTION ("Wobble makes the pitch wander")
    {
        auto periodSpread = [] (const std::vector<float>& x)
        {
            std::vector<double> crossings;
            for (size_t i = 1; i < x.size(); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                    crossings.push_back ((double) i - 1.0 + x[i - 1] / (x[i - 1] - x[i]));
            double mean = 0.0, var = 0.0;
            const size_t n = crossings.size() - 1;
            for (size_t i = 0; i < n; ++i)
                mean += crossings[i + 1] - crossings[i];
            mean /= (double) n;
            for (size_t i = 0; i < n; ++i)
                var += std::pow (crossings[i + 1] - crossings[i] - mean, 2.0);
            return std::sqrt (var / (double) n);
        };
        const auto steady = play ({ { "warmth", 0.0f }, { "wobble", 0.0f } }, 1000.0f, 0.3f);
        const auto wobbly = play ({ { "warmth", 0.0f }, { "wobble", 100.0f } }, 1000.0f, 0.3f);
        CHECK (periodSpread (steady) < 0.01);
        CHECK (periodSpread (wobbly) > 0.05);
    }
}
