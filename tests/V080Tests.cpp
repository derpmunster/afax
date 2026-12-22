// v0.8.0: treble and quiet sounds through the saturation stages.
#include "TestRig.h"
#include "dsp/DspCore.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    juce::AudioBuffer<float> sine (double sr, double seconds, double hz, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (twoPi * hz * i / sr));
        return b;
    }

    /** Level of one frequency in dB, from `start` to the end. */
    double toneDb (const juce::AudioBuffer<float>& b, double sr, double hz, int start)
    {
        std::complex<double> sum = 0.0;
        double weight = 0.0;
        const int n = b.getNumSamples() - start;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (twoPi * i / n);
            sum += w * (double) b.getSample (0, start + i) * std::polar (1.0, -twoPi * hz * i / sr);
            weight += w;
        }
        return 20.0 * std::log10 (2.0 * std::abs (sum) / weight + 1.0e-10);
    }

    template <typename Shaper>
    juce::AudioBuffer<float> shape (const juce::AudioBuffer<float>& in, bool early = false)
    {
        dsp::Adaa<Shaper> s;
        s.stepInEarly (early);
        auto out = in;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < in.getNumSamples(); ++i)
                out.setSample (ch, i, s.process (in.getSample (ch, i), ch));
        return out;
    }

    template <typename Shaper>
    void checkShaper (const char* name)
    {
        INFO (name);
        constexpr double sr = 48000.0;
        for (bool early : { false, true })
        {
            const double low = toneDb (shape<Shaper> (sine (sr, 0.3, 1000.0, 0.03f), early), sr, 1000.0, 4800);
            for (double hz : { 10000.0, 16000.0, 20000.0 })
            {
                INFO (hz << " Hz");
                CHECK (toneDb (shape<Shaper> (sine (sr, 0.3, hz, 0.03f), early), sr, hz, 4800) == Approx (low).margin (0.05));
            }
        }
        // A quiet note must not come out grainy.
        CHECK (aliasDb (shape<Shaper> (sine (sr, 0.6, 3000.0, 0.001f)), sr, 3000.0) < -90.0);
        // Driven far over the top the output stays within the curve.
        const auto hot = shape<Shaper> (sine (sr, 0.6, 7000.0, 4.0f));
        CHECK (hot.getMagnitude (0, hot.getNumSamples()) <= 1.0f);
    }
}

TEST_CASE ("Saturation keeps the treble of everyday sounds and adds no grain to quiet ones", "[dsp][v080]")
{
    checkShaper<dsp::shapers::Tanh> ("Tanh");
    checkShaper<dsp::shapers::Atan> ("Atan");
    checkShaper<dsp::shapers::Cubic> ("Cubic");
    checkShaper<dsp::shapers::HardClip> ("HardClip");
    checkShaper<dsp::shapers::SineFold> ("SineFold");
}

TEST_CASE ("Saturation still hides the false tones of loud, high notes", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    const auto loud = sine (sr, 1.0, 7000.0, 2.0f);
    auto bare = loud;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < bare.getNumSamples(); ++i)
            bare.setSample (ch, i, dsp::shapers::Tanh::at (loud.getSample (ch, i)).y);
    const double bareDb = aliasDb (bare, sr, 7000.0), shapedDb = aliasDb (shape<dsp::shapers::Tanh> (loud), sr, 7000.0);
    INFO ("bare curve " << bareDb << " dB, shaped " << shapedDb << " dB");
    CHECK (shapedDb < bareDb - 10.0);
}

TEST_CASE ("Effects with saturation sound the same at 44.1 and 96 kHz", "[dsp][v080]")
{
    struct Case { EffectId id; std::vector<std::pair<const char*, float>> settings; };
    const Case cases[] {
        { EffectId::presoori, { { "threshold", 0.0f }, { "saturation", 50.0f } } },
        { EffectId::diilei, { { "mode", 0.0f }, { "killdry", 1.0f }, { "sync", 0.0f }, { "time", 50.0f }, { "tone", 20000.0f }, { "feedback", 0.0f } } },
        { EffectId::diilei, { { "mode", 1.0f }, { "killdry", 1.0f }, { "sync", 0.0f }, { "time", 50.0f }, { "tone", 20000.0f }, { "feedback", 0.0f } } },
        { EffectId::chorus, { { "killdry", 1.0f }, { "voices", 0.0f }, { "depth", 0.0f }, { "drift", 0.0f }, { "tone", 20000.0f } } },
        { EffectId::masteri, { { "warmth", 100.0f }, { "quality", 0.0f } } },
        { EffectId::loyly, { { "grain", 0.0f }, { "wobble", 0.0f }, { "quality", 0.0f } } },
        { EffectId::nakkimuki, {} },
        { EffectId::limitteri, { { "style", 2.0f } } },
        { EffectId::dissari, { { "drive", 6.0f } } },
    };
    constexpr std::array<double, 8> tones { 180.0, 700.0, 1900.0, 3700.0, 5900.0, 7900.0, 10100.0, 12300.0 };
    for (const auto& c : cases)
    {
        INFO (key (c.id));
        std::array<std::array<double, tones.size()>, 2> level {};
        for (int at = 0; at < 2; ++at)
        {
            const double sr = at == 0 ? 44100.0 : 96000.0;
            Rig r (c.id, sr);
            for (auto [k, v] : c.settings)
                r.set (key (c.id) + "." + k, v);
            auto in = silence ((int) (sr * 1.5));
            for (double hz : tones)
                for (int ch = 0; ch < 2; ++ch)
                    in.addFrom (ch, 0, sine (sr, 1.5, hz, 0.015f), ch, 0, in.getNumSamples());
            const auto out = r.run (in);
            for (size_t t = 0; t < tones.size(); ++t)
                level[(size_t) at][t] = toneDb (out, sr, tones[t], (int) (sr * 0.7));
        }
        for (size_t t = 0; t < tones.size(); ++t)
        {
            INFO (tones[t] << " Hz: " << level[0][t] << " dB at 44.1 kHz, " << level[1][t] << " dB at 96 kHz");
            CHECK (level[0][t] == Approx (level[1][t]).margin (0.6));
        }
    }
}

namespace
{
    /** A plucked bass note without its own lowest tone, as a thin recording leaves it. */
    juce::AudioBuffer<float> thinNote (double sr, double seconds, double hz)
    {
        auto b = silence ((int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            double x = 0.0;
            for (int h = 2; h <= 7; ++h)
                x += std::sin (twoPi * hz * h * t + 0.7 * h) / h;
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) (0.25 * std::exp (-t) * x));
        }
        return b;
    }

    float loudness (const juce::AudioBuffer<float>& b, double sr)
    {
        dsp::LoudnessMeter m;
        m.prepare (sr);
        m.process (b, b.getNumSamples());
        return m.integrated;
    }

    struct FattenerRig : Rig
    {
        explicit FattenerRig (int source, double rate = 48000.0) : Rig (EffectId::nakkimuki, rate)
        {
            set ("nakkimuki.source", (float) source);
            set ("nakkimuki.fat", 0.0f);
            set ("nakkimuki.grease", 0.0f);
        }
    };
}

TEST_CASE ("Sub Note plays the note of a thin bass, an octave down when it is high, and no louder", "[dsp][v080]")
{
    for (double sr : { 44100.0, 96000.0 })
        for (float quality : { 0.0f, 1.0f })
            for (auto [hz, subHz] : { std::pair { 41.2, 41.2 }, { 61.7, 61.7 }, { 98.0, 49.0 }, { 146.8, 73.4 } })
            {
                INFO (sr << " Hz, quality " << quality << ", note " << hz << " Hz");
                const auto note = thinNote (sr, 1.5, hz);
                const int from = (int) (0.3 * sr);
                FattenerRig r (1, sr);
                r.set ("nakkimuki.quality", quality);
                r.run (note);
                const auto without = r.run (note);
                r.set ("nakkimuki.subnote", 100.0f);
                r.run (note);
                const auto with = r.run (note);
                const double sub = toneDb (with, sr, subHz, from);
                CHECK (sub > rmsDb (without, from) - 4.0);
                CHECK (sub > toneDb (without, sr, subHz, from) + 25.0);
                for (double other : { 0.841, 1.189 }) // three semitones either way
                    CHECK (toneDb (with, sr, subHz * other, from) < sub - 25.0);
                CHECK (loudness (with, sr) == Approx (loudness (without, sr)).margin (0.8));
            }
}

TEST_CASE ("Sub Note keeps out where nothing is missing or nothing has a note", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    auto changeDb = [&] (int source, const juce::AudioBuffer<float>& in)
    {
        FattenerRig plain (source), withSub (source);
        withSub.set ("nakkimuki.subnote", 100.0f);
        const auto a = plain.run (in);
        auto b = withSub.run (in);
        for (int ch = 0; ch < 2; ++ch)
            b.addFrom (ch, 0, a, ch, 0, a.getNumSamples(), -1.0f);
        return rmsDb (b, (int) (0.5 * sr)) - rmsDb (a, (int) (0.5 * sr));
    };
    CHECK (changeDb (1, sine (sr, 1.5, 55.0, 0.3f)) < -20.0);  // a full, low bass
    CHECK (changeDb (0, noise (sr, 1.5, 0.3f, 3)) < -30.0);    // a hiss
    CHECK (changeDb (3, sine (sr, 1.5, 659.3, 0.3f)) < -60.0); // a lead far above the range
    CHECK (changeDb (7, sine (sr, 1.5, 55.0, 0.3f)) < -100.0); // hats have no note to follow
}

TEST_CASE ("Sub Note comes and goes without a click", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    const auto note = thinNote (sr, 0.4, 55.0);
    FattenerRig plain (1), moved (1);
    for (auto* r : { &plain, &moved })
    {
        r->set ("nakkimuki.autogain", 0.0f);
        r->set ("nakkimuki.ceiling", 0.0f);
        r->run (note);
    }
    dsp::CutFilter high;
    high.setup (true, sr, 1000.0f, 8);
    double loudest = -200.0;
    for (float amount : { 100.0f, 100.0f, 0.0f, 60.0f, 0.0f })
    {
        moved.set ("nakkimuki.subnote", amount);
        auto sub = moved.run (note);
        const auto a = plain.run (note);
        for (int ch = 0; ch < 2; ++ch)
            sub.addFrom (ch, 0, a, ch, 0, a.getNumSamples(), -1.0f);
        for (int i = 0; i < sub.getNumSamples(); ++i)
            loudest = std::max (loudest, (double) dsp::gainToDb (std::abs (high.process (sub.getSample (0, i), 0))));
    }
    INFO ("loudest thing above 1 kHz " << loudest << " dBFS");
    CHECK (loudest < -60.0);
}
