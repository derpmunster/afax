// v0.6.0: the tools that make sounds fit together.
#include "TestRig.h"
#include "effects/Dissari.h"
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

namespace
{
    /** What is left above 4 kHz while a control jumps back and forth under a 220 Hz tone (dB):
        clicks and zipper noise. */
    double clicks (EffectId fx, const juce::String& id, float a, float b, std::vector<std::pair<const char*, float>> settings = {})
    {
        static const auto in = tones (2.0, { { 220.0, 0.3f } });
        Rig r (fx, sr, true);
        for (auto [name, v] : settings)
            r.set (name, v);
        auto* prm = r.p.getState().getParameter (id);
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
    }
} // namespace

TEST_CASE ("The new controls that fit sounds together move without clicks", "[v060][mix][smoothing]")
{
    const std::vector<std::pair<const char*, float>> lift { { "iikuu.b2gain", 6.0f } };
    CHECK (clicks (EffectId::iikuu, "iikuu.makeroom", 0.0f, 100.0f, lift) < -75.0);
    CHECK (clicks (EffectId::iikuu, "iikuu.tame", 0.0f, 100.0f, lift) < -75.0);
    CHECK (clicks (EffectId::iikuu, "iikuu.autogain", 0.0f, 1.0f, lift) < -75.0);
    CHECK (clicks (EffectId::iikuu, "iikuu.listen", 0.0f, 2.0f, lift) < -70.0);
    CHECK (clicks (EffectId::moltibandi, "moltibandi.density", 0.0f, 100.0f) < -75.0);
    CHECK (clicks (EffectId::presoori, "presoori.punch", -100.0f, 100.0f) < -75.0);
    CHECK (clicks (EffectId::presoori, "presoori.sclisten", 0.0f, 1.0f, { { "presoori.schp", 200.0f } }) < -70.0);
    CHECK (clicks (EffectId::dissari, "dissari.cleanlow", 20.0f, 400.0f, { { "dissari.drive", 0.0f }, { "dissari.autogain", 0.0f }, { "dissari.postlp", 1000.0f } }) < -70.0);
}

//==============================================================================
namespace
{
    /** Alternating quiet and loud seconds of noise, `gap` dB apart. */
    juce::AudioBuffer<float> steps (float amp, float gapDb, int seconds = 8)
    {
        auto b = pink (seconds, amp, 11);
        for (int s = 0; s < seconds; s += 2)
            b.applyGain (s * 48000, 48000, juce::Decibels::decibelsToGain (-gapDb));
        return b;
    }
    /** Level of whole second `s`, without its first 0.4 s. */
    double secondDb (const juce::AudioBuffer<float>& b, int s, double from = 0.4)
    {
        juce::AudioBuffer<float> part (2, (int) ((1.0 - from) * 48000));
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, (int) ((s + from) * 48000), part.getNumSamples());
        return rmsDb (part, 0);
    }
    float peakOf (const juce::AudioBuffer<float>& b, int start, int len) { return b.getMagnitude (start, len); }
    void flatten (Rig& r) // MultiKompro with only what the test turns on
    {
        for (auto* id : { "lowamount", "midamount", "highamount" })
            r.set (juce::String ("moltibandi.") + id, 0.0f);
    }
} // namespace

TEST_CASE ("MultiKompro Density evens out the level at any volume and keeps the tone", "[v060][mix][moltibandi]")
{
    double range[2] {};
    int k = 0;
    for (float amp : { 0.4f, 0.04f }) // 20 dB apart
    {
        Rig r (EffectId::moltibandi);
        flatten (r);
        r.set ("moltibandi.density", 100.0f);
        const auto in = steps (amp, 14.0f);
        const auto out = r.run (in);
        range[k++] = secondDb (out, 7) - secondDb (out, 6);
        INFO ("input " << amp << ": loud to quiet " << secondDb (in, 7) - secondDb (in, 6) << " -> " << range[k - 1]
                       << " dB, level " << rmsDb (in, 96000) << " -> " << rmsDb (out, 96000));
        CHECK (range[k - 1] < 9.0);
        CHECK (rmsDb (out, 96000) == Approx (rmsDb (in, 96000)).margin (1.5));

        // Low and high keep their balance.
        const auto pair = tones (4.0, { { 80.0, amp * 0.5f }, { 6000.0, amp * 0.1f } });
        r.run (silence (48000));
        const auto two = r.run (pair);
        CHECK (toneDb (two, 80.0) - toneDb (two, 6000.0) == Approx (toneDb (pair, 80.0) - toneDb (pair, 6000.0)).margin (1.0));
    }
    CHECK (std::abs (range[0] - range[1]) < 1.0);

    // Silence stays silent: the noise floor is not lifted.
    Rig r (EffectId::moltibandi);
    flatten (r);
    r.set ("moltibandi.density", 100.0f);
    r.set ("moltibandi.autogain", 0.0f);
    r.run (pink (3.0, 0.3f, 3));
    const auto hiss = pink (2.0, 0.0001f, 5);
    CHECK (rmsDb (r.run (hiss), 48000) < rmsDb (hiss, 48000) + 1.0);
}

TEST_CASE ("MultiKompro keeps its level however hard it works, and pauses don't make it jump", "[v060][mix][moltibandi]")
{
    struct Case { float amount, threshold, up, speed; };
    for (auto c : { Case { 100, -60, 0, 50 }, Case { 100, -60, 0, 100 }, Case { 100, -40, 100, 100 }, Case { 100, -10, 100, 0 }, Case { 60, -50, 50, 50 } })
    {
        Rig r (EffectId::moltibandi);
        for (auto* band : { "low", "mid", "high" })
        {
            r.set (juce::String ("moltibandi.") + band + "amount", c.amount);
            r.set (juce::String ("moltibandi.") + band + "thr", c.threshold);
        }
        r.set ("moltibandi.upward", c.up);
        r.set ("moltibandi.speed", c.speed);
        const auto in = pink (5.0, 0.4f, 21);
        const auto out = r.run (in);
        INFO ("amount " << c.amount << ", threshold " << c.threshold << ", upward " << c.up << ", speed " << c.speed);
        CHECK (rmsDb (out, 3 * 48000) == Approx (rmsDb (in, 3 * 48000)).margin (1.5));

        r.run (silence (2 * 48000));
        const auto again = r.run (in);
        INFO ("peak before the pause " << peakOf (out, 3 * 48000, 48000) << ", first 50 ms after it " << peakOf (again, 0, 2400));
        CHECK (peakOf (again, 0, 2400) < 8.5f * peakOf (in, 0, 2400)); // never more than the 18 dB it had before
    }
}

TEST_CASE ("MultiKompro's Attack and Release work on their own band only", "[v060][mix][moltibandi]")
{
    // A burst in the lows and one in the highs, straight after silence: a slower attack lets more of the start through.
    auto start = [] (const char* id, float times, double hz)
    {
        Rig r (EffectId::moltibandi);
        r.set ("moltibandi.autogain", 0.0f);
        for (auto* band : { "low", "mid", "high" })
        {
            r.set (juce::String ("moltibandi.") + band + "amount", 100.0f);
            r.set (juce::String ("moltibandi.") + band + "thr", -40.0f);
        }
        if (id != nullptr)
            r.set (id, times);
        const auto out = r.run (tones (1.0, { { hz, 0.5f } }));
        double e = 0.0;
        for (int i = 480; i < 2400; ++i)
            e += (double) out.getSample (0, i) * out.getSample (0, i);
        return 10.0 * std::log10 (e / 1920);
    };
    const double low = start (nullptr, 1, 60.0), high = start (nullptr, 1, 8000.0);
    CHECK (start ("moltibandi.lowattack", 5.0f, 60.0) > low + 3.0);
    CHECK (start ("moltibandi.lowattack", 5.0f, 8000.0) == Approx (high).margin (0.1));
    CHECK (start ("moltibandi.highattack", 5.0f, 8000.0) > high + 3.0);

    auto recovery = [] (float times)
    {
        Rig r (EffectId::moltibandi);
        r.set ("moltibandi.autogain", 0.0f);
        r.set ("moltibandi.midamount", 100.0f);
        r.set ("moltibandi.midthr", -40.0f);
        r.set ("moltibandi.midrelease", times);
        auto in = tones (1.0, { { 1000.0, 0.5f } });
        in.applyGain (24000, 24000, 0.02f);
        const auto out = r.run (in);
        return rmsDb (out, 24000 + 4800);
    };
    CHECK (recovery (0.2f) > recovery (5.0f) + 3.0);
}

//==============================================================================
namespace
{
    /** A drum-like hit every half second: a quick decay over a quiet body. */
    juce::AudioBuffer<float> hits (double seconds, float amp)
    {
        auto b = silence ((int) (seconds * sr));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = std::fmod (i / sr, 0.5);
            const float v = amp * (float) ((0.8 * std::exp (-t / 0.02) + 0.2 * std::exp (-t / 0.2)) * std::sin (juce::MathConstants<double>::twoPi * 180.0 * t));
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    }
    /** How far the first 20 ms of the hits stand above what follows (dB). */
    double snap (const juce::AudioBuffer<float>& b)
    {
        double head = 0.0, body = 0.0;
        for (int i = 48000; i < b.getNumSamples(); ++i)
        {
            const double t = std::fmod (i / sr, 0.5), e = (double) b.getSample (0, i) * b.getSample (0, i);
            if (t < 0.02)
                head += e / 960;
            else if (t > 0.1 && t < 0.3)
                body += e / 9600;
        }
        return 10.0 * std::log10 (head / body);
    }
} // namespace

TEST_CASE ("PaineKompura Punch shapes hits at any level and leaves steady sound alone", "[v060][mix][presoori]")
{
    for (float amp : { 0.5f, 0.05f })
    {
        Rig r (EffectId::presoori);
        r.set ("presoori.threshold", 0.0f); // no compression at all
        r.set ("presoori.automakeup", 0.0f);
        const auto in = hits (3.0, amp);
        const double plain = snap (r.run (in));
        r.set ("presoori.punch", 100.0f);
        const double hard = snap (r.run (in));
        r.set ("presoori.punch", -100.0f);
        const double soft = snap (r.run (in));
        INFO ("amp " << amp << ": " << soft << " / " << plain << " / " << hard);
        CHECK (plain == Approx (snap (in)).margin (0.05));
        CHECK (hard > plain + 3.0);
        CHECK (soft < plain - 3.0);
    }
    Rig r (EffectId::presoori);
    r.set ("presoori.threshold", 0.0f);
    r.set ("presoori.automakeup", 0.0f);
    for (float v : { -100.0f, 100.0f })
    {
        r.set ("presoori.punch", v);
        const auto in = tones (1.5, { { 220.0, 0.3f } });
        CHECK (toneDb (r.run (in), 220.0) == Approx (toneDb (in, 220.0)).margin (0.1));
    }
}

TEST_CASE ("PaineKompura Sidechain Listen plays what the detector hears", "[v060][mix][presoori]")
{
    Rig r (EffectId::presoori, sr, true);
    r.set ("presoori.scsource", 1.0f);
    r.set ("presoori.schp", 500.0f);
    r.set ("presoori.sclisten", 1.0f);
    const auto track = tones (1.5, { { 3000.0, 0.2f } });
    const auto key = tones (1.5, { { 60.0, 0.2f }, { 5000.0, 0.2f } });
    for (float ahead : { 0.0f, 5.0f })
    {
        r.set ("presoori.lookahead", ahead);
        const auto out = r.run (track, &key);
        CHECK (toneDb (out, 5000.0) == Approx (-14.0).margin (0.3));
        CHECK (toneDb (out, 60.0) < -40.0);
        CHECK (toneDb (out, 3000.0) < -80.0);
    }
    CHECK (r.p.getEffectHost().get ((int) EffectId::presoori).getStatusText().contains ("LISTENING"));
}

TEST_CASE ("PaineKompura records a history of level and gain reduction", "[v060][mix][presoori]")
{
    Rig r (EffectId::presoori);
    auto& fx = r.p.getEffectHost().get ((int) EffectId::presoori);
    REQUIRE (fx.hasGainHistory());
    std::vector<GainMoment> m (200);
    const auto before = fx.readGainHistory (m.data(), 200);
    auto in = tones (2.0, { { 500.0, 0.5f } });
    in.applyGain (0, 48000, 0.02f); // a quiet second, then a loud one
    r.run (in);
    const auto count = fx.readGainHistory (m.data(), 200) - before;
    CHECK (std::abs ((int) count - 200) <= 2);
    CHECK (m[50].reductionDb < 0.1f);
    CHECK (m[50].levelDb == Approx (-40.0f).margin (0.5f));
    CHECK (m[190].levelDb == Approx (-6.0f).margin (0.5f));
    CHECK (m[190].reductionDb == Approx (9.0f).margin (1.5f)); // 12 dB over at 4:1
}

//==============================================================================
TEST_CASE ("Rayhaaja Clean Low keeps the bass as it was under heavy drive", "[v060][mix][dissari]")
{
    for (int quality : { 0, 1 })
        for (int character : { 0, 3, 11 })
        {
            INFO ("quality " << quality << ", character " << character);
            Rig r (EffectId::dissari);
            r.set ("dissari.drive", 36.0f);
            r.set ("dissari.quality", (float) quality);
            r.set ("dissari.character", (float) character);
            // Bass that comes and goes under a steady riff: drive flattens that movement.
            auto in = tones (2.0, { { 55.0, 0.3f } });
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < in.getNumSamples(); ++i)
                    in.setSample (ch, i, in.getSample (ch, i) * (0.6f + 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 2.0 * i / sr)));
            const auto riff = tones (2.0, { { 700.0, 0.1f }, { 1050.0, 0.1f } });
            for (int ch = 0; ch < 2; ++ch)
                in.addFrom (ch, 0, riff, ch, 0, in.getNumSamples());

            r.set ("dissari.cleanlow", 150.0f);
            const auto out = r.run (in);
            CHECK (toneDb (out, 55.0) == Approx (toneDb (in, 55.0)).margin (1.5));
            CHECK (toneDb (out, 53.0) == Approx (toneDb (in, 53.0)).margin (2.0)); // the movement too
            CHECK (rmsDb (out, 48000) == Approx (rmsDb (in, 48000)).margin (1.5));
        }

    // At next to no drive the two halves add back up without a hole at the crossover.
    Rig r (EffectId::dissari);
    r.set ("dissari.drive", 0.0f);
    r.set ("dissari.cleanlow", 150.0f);
    for (double hz : { 60.0, 110.0, 150.0, 220.0, 500.0 })
    {
        const auto in = tones (1.5, { { hz, 0.01f } });
        CHECK (toneDb (r.run (in), hz) == Approx (-40.0).margin (0.7));
    }
}

TEST_CASE ("Rayhaaja plays through a cabinet file, saves it, and copes when it is gone", "[v060][mix][dissari]")
{
    juce::TemporaryFile temp (".wav");
    {
        // A recognisable "cabinet" at another sample rate: a low-pass around 1 kHz, very quiet.
        juce::AudioBuffer<float> ir (1, 2048);
        ir.clear();
        for (int i = 0; i < 2048; ++i)
            ir.setSample (0, i, 0.001f * std::exp (-(float) i * 0.14f));
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (temp.getFile());
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        writer->writeFromAudioSampleBuffer (ir, 0, 2048);
    }

    Rig r (EffectId::dissari);
    auto& cab = dynamic_cast<Dissari&> (r.p.getEffectHost().get ((int) EffectId::dissari)).getOwnCabinet();
    r.set ("dissari.drive", 0.0f);
    r.set ("dissari.autogain", 0.0f);
    const auto in = tones (1.5, { { 200.0, 0.02f }, { 8000.0, 0.02f } });
    const auto plain = r.run (in);

    r.set ("dissari.owncab", 1.0f); // nothing loaded: the sound passes, and it says so
    CHECK (toneDb (r.run (in), 8000.0) == Approx (toneDb (plain, 8000.0)).margin (0.05));
    CHECK (r.p.getEffectHost().get ((int) EffectId::dissari).isWarning());

    cab.load (temp.getFile());
    REQUIRE (cab.isLoaded());
    const auto out = r.run (in);
    INFO ("200 Hz " << toneDb (plain, 200.0) << " -> " << toneDb (out, 200.0) << ", 8 kHz " << toneDb (plain, 8000.0) << " -> " << toneDb (out, 8000.0));
    CHECK (toneDb (out, 8000.0) - toneDb (plain, 8000.0) < toneDb (out, 200.0) - toneDb (plain, 200.0) - 12.0);
    CHECK (std::abs (toneDb (out, 200.0) - toneDb (plain, 200.0)) < 8.0); // the file's own level doesn't matter

    juce::MemoryBlock session;
    r.p.getStateInformation (session);
    Rig again (EffectId::dissari);
    again.p.setStateInformation (session.getData(), (int) session.getSize());
    again.p.serviceEffects();
    again.p.prepareToPlay (sr, block);
    const auto restored = again.run (in);
    CHECK (toneDb (restored, 8000.0) == Approx (toneDb (out, 8000.0)).margin (0.2));

    REQUIRE (temp.getFile().deleteFile());
    Rig gone (EffectId::dissari);
    gone.p.setStateInformation (session.getData(), (int) session.getSize());
    gone.p.serviceEffects();
    auto& lost = dynamic_cast<Dissari&> (gone.p.getEffectHost().get ((int) EffectId::dissari));
    CHECK (lost.getOwnCabinet().getStatus().startsWith ("File not found"));
    CHECK (std::isfinite (rmsDb (gone.run (in), 48000)));
}
