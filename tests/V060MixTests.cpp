// v0.6.0: the tools that make sounds fit together.
#include "TestRig.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double sr = 48000.0;

    /** A mix of steady sines: { Hz, amplitude }. */
    juce::AudioBuffer<float> tones (double seconds, std::vector<std::pair<double, float>> parts)
    {
        auto b = silence ((int) (seconds * sr));
        for (auto [hz, amp] : parts)
            for (int i = 0; i < b.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.addSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    /** Amplitude (dB) of one sine in the last half second. */
    double toneDb (const juce::AudioBuffer<float>& b, double hz, int ch = 0)
    {
        const int n = 24000, start = b.getNumSamples() - n;
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * hz * i / sr;
            const double w = 1.0 - std::cos (juce::MathConstants<double>::twoPi * i / n);
            re += w * b.getSample (ch, start + i) * std::cos (a);
            im += w * b.getSample (ch, start + i) * std::sin (a);
        }
        return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / n + 1.0e-9);
    }

    /** Pink-ish noise: equal power per octave from about 30 Hz up. */
    juce::AudioBuffer<float> pink (double seconds, float amp, int seed)
    {
        auto b = noise (sr, seconds, 1.0f, seed);
        for (int ch = 0; ch < 2; ++ch)
        {
            float b0 = 0, b1 = 0, b2 = 0;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float w = b.getSample (ch, i);
                b0 = 0.99765f * b0 + w * 0.0990460f;
                b1 = 0.96300f * b1 + w * 0.2965164f;
                b2 = 0.57000f * b2 + w * 1.0526913f;
                b.setSample (ch, i, amp * 0.25f * (b0 + b1 + b2 + w * 0.1848f));
            }
        }
        return b;
    }
} // namespace

TEST_CASE ("Iikuu Make Room dips only where the key plays", "[v060][mix][iikuu]")
{
    Rig r (EffectId::iikuu, sr, true);
    r.set ("iikuu.makeroom", 100.0f);
    const auto track = tones (2.0, { { 120.0, 0.1f }, { 900.0, 0.1f }, { 7000.0, 0.1f } });
    const auto vocal = tones (2.0, { { 850.0, 0.2f }, { 950.0, 0.2f } });
    const auto quiet = silence (track.getNumSamples());

    const auto alone = r.run (track, &quiet);
    const auto under = r.run (track, &vocal);
    INFO ("120 Hz " << toneDb (under, 120.0) << ", 900 Hz " << toneDb (under, 900.0) << ", 7 kHz " << toneDb (under, 7000.0));
    for (double hz : { 120.0, 900.0, 7000.0 })
        CHECK (toneDb (alone, hz) == Approx (-20.0).margin (0.1)); // no key playing: nothing happens
    CHECK (toneDb (under, 900.0) < -26.0);
    CHECK (toneDb (under, 120.0) > -21.0);
    CHECK (toneDb (under, 7000.0) > -21.0);
    CHECK (r.p.getEffectHost().get ((int) EffectId::iikuu).getResponseDb (900.0f) < -5.0f); // and the curve shows it

    // A track that already sits far below the key is left alone.
    const auto faint = tones (2.0, { { 900.0, 0.005f } });
    CHECK (toneDb (r.run (faint, &vocal), 900.0) == Approx (-46.0).margin (0.5));

    Rig none (EffectId::iikuu);
    none.set ("iikuu.makeroom", 100.0f);
    const auto out = none.run (track);
    CHECK (toneDb (out, 900.0) == Approx (-20.0).margin (0.1));
    CHECK (none.p.getEffectHost().get ((int) EffectId::iikuu).getStatusText().contains ("NO KEY"));
}

TEST_CASE ("Iikuu Tame turns down the frequency that sticks out, and only that", "[v060][mix][iikuu]")
{
    Rig r (EffectId::iikuu);
    auto in = pink (3.0, 0.3f, 4);
    const auto clean = in;
    const auto whistle = tones (3.0, { { 3200.0, 0.1f } });
    for (int ch = 0; ch < 2; ++ch)
        in.addFrom (ch, 0, whistle, ch, 0, in.getNumSamples());

    r.set ("iikuu.tame", 100.0f);
    const auto out = r.run (in);
    INFO ("whistle " << toneDb (in, 3200.0) << " -> " << toneDb (out, 3200.0));
    CHECK (toneDb (out, 3200.0) < toneDb (in, 3200.0) - 6.0);

    // Even noise has nothing sticking out.
    r.run (silence (48000));
    const auto even = r.run (clean);
    INFO ("noise " << rmsDb (clean, 24000) << " -> " << rmsDb (even, 24000));
    CHECK (rmsDb (even, 24000) > rmsDb (clean, 24000) - 0.4);
}

TEST_CASE ("Iikuu Auto Gain keeps the loudness while the curve changes", "[v060][mix][iikuu]")
{
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    auto filtered = [] (juce::AudioBuffer<float> b, Coeffs::Ptr c)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            juce::dsp::IIR::Filter<float> f;
            f.coefficients = c;
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, f.processSample (b.getSample (ch, i)));
        }
        return b;
    };
    // Noise with a mix's balance, measured the way LUFS meters listen (K-weighting).
    const auto in = filtered (pink (3.0, 0.2f, 7), Coeffs::makeFirstOrderLowPass (sr, 3500.0f));
    auto loudness = [&] (const juce::AudioBuffer<float>& b)
    { return rmsDb (filtered (filtered (b, Coeffs::makeHighPass (sr, 38.0f, 0.5f)), Coeffs::makeHighShelf (sr, 1500.0f, 0.707f, 1.585f)), 48000); };
    struct Case { std::vector<std::pair<const char*, float>> set; };
    const std::vector<Case> cases { { { { "b2gain", 9.0f } } }, { { { "b3gain", -12.0f }, { "b3freq", 800.0f } } },
                                    { { { "b4gain", 6.0f }, { "b5gain", 6.0f }, { "b2gain", 6.0f } } }, { { { "b1freq", 200.0f } } } };
    for (size_t k = 0; k < cases.size(); ++k)
    {
        Rig r (EffectId::iikuu);
        for (auto& [n, v] : cases[k].set)
            r.set (juce::String ("iikuu.") + n, v);
        const double plain = loudness (r.run (in)) - loudness (in);
        r.set ("iikuu.autogain", 1.0f);
        r.run (silence (48000));
        const double level = loudness (r.run (in)) - loudness (in);
        INFO ("case " << k << ": " << plain << " dB, with Auto Gain " << level << " dB");
        CHECK (std::abs (level) < 1.2);
    }
    Rig flat (EffectId::iikuu);
    flat.set ("iikuu.autogain", 1.0f);
    CHECK (rmsDb (flat.run (in), 48000) == Approx (rmsDb (in, 48000)).margin (0.01));
}

TEST_CASE ("Iikuu Listen plays one band, and bands 7 and 8 work", "[v060][mix][iikuu]")
{
    Rig r (EffectId::iikuu);
    const auto in = tones (1.5, { { 100.0, 0.1f }, { 1000.0, 0.1f }, { 9000.0, 0.1f } });
    CHECK (toneDb (r.run (in), 1000.0) == Approx (-20.0).margin (0.02)); // off by default
    r.set ("iikuu.b7on", 1.0f);
    r.set ("iikuu.b7freq", 1000.0f);
    r.set ("iikuu.b7gain", 6.0f);
    r.set ("iikuu.b8on", 1.0f);
    r.set ("iikuu.b8freq", 9000.0f);
    r.set ("iikuu.b8gain", -6.0f);
    auto out = r.run (in);
    CHECK (toneDb (out, 1000.0) == Approx (-14.0).margin (0.2));
    CHECK (toneDb (out, 9000.0) == Approx (-26.0).margin (0.2));

    r.set ("iikuu.b7q", 3.0f);
    r.set ("iikuu.listen", 7.0f);
    out = r.run (in);
    CHECK (toneDb (out, 1000.0) == Approx (-14.0).margin (0.5));
    CHECK (toneDb (out, 100.0) < -40.0);
    CHECK (toneDb (out, 9000.0) < -40.0);

    // Listening to a cut plays what it takes away.
    r.set ("iikuu.b1freq", 300.0f);
    r.set ("iikuu.listen", 1.0f);
    out = r.run (in);
    CHECK (toneDb (out, 1000.0) < -50.0);
}

TEST_CASE ("Iikuu's new controls move without clicks", "[v060][mix][smoothing][iikuu]")
{
    auto clicks = [] (const juce::String& id, float a, float b)
    {
        static const auto in = tones (2.0, { { 220.0, 0.3f } });
        Rig r (EffectId::iikuu, sr, true);
        r.set ("iikuu.b2gain", 6.0f);
        auto* prm = r.p.getState().getParameter ("iikuu." + id);
        juce::AudioBuffer<float> out (2, in.getNumSamples()), buf (4, block);
        for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
        {
            prm->setValueNotifyingHost (prm->convertTo0to1 ((pos / block / 40) % 2 == 0 ? a : b));
            for (int ch = 0; ch < 4; ++ch)
                buf.copyFrom (ch, 0, in, ch % 2, pos, block);
            r.p.processBlock (buf, r.midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, block);
        }
        juce::dsp::IIR::Filter<float> f1, f2;
        f1.coefficients = f2.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 4000.0f);
        double sum = 0.0;
        for (int i = 0; i < 90000; ++i)
        {
            const float v = f2.processSample (f1.processSample (out.getSample (0, i)));
            sum += i > 9600 ? (double) v * v : 0.0;
        }
        return 10.0 * std::log10 (sum / 80400 + 1.0e-20);
    };
    CHECK (clicks ("makeroom", 0.0f, 100.0f) < -75.0);
    CHECK (clicks ("tame", 0.0f, 100.0f) < -75.0);
    CHECK (clicks ("autogain", 0.0f, 1.0f) < -75.0);
    CHECK (clicks ("listen", 0.0f, 2.0f) < -70.0);
}
