// v0.7.0: the new controls in Väpättäjä, Piu-Pau, Monistaja, Löyly, Murskaaja and Suodatin, and Shhh!'s real cut.
#include "TestRig.h"
#include "dsp/Broken.h"
#include "effects/Chorus.h"
#include "effects/Flainsari.h"
#include "effects/Suodatin.h"
#include <catch2/catch_approx.hpp>
#include <iostream>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;

    juce::AudioBuffer<float> tone (double seconds, double hz, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (rate * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
        return b;
    }

    /** Level of one frequency, in dB, over a whole number of windows from `start`. */
    double levelAt (const juce::AudioBuffer<float>& b, double hz, int start, int ch = 0)
    {
        std::complex<double> sum = 0.0;
        double weight = 0.0;
        const int n = b.getNumSamples() - start;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
            sum += w * (double) b.getSample (ch, start + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate);
            weight += w;
        }
        return 20.0 * std::log10 (2.0 * std::abs (sum) / weight + 1.0e-10);
    }

    /** What is left above 6 kHz: clicks, when the input is a low tone. */
    double loudestClickDb (const juce::AudioBuffer<float>& b, int start)
    {
        const auto hp = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 6000.0f);
        juce::dsp::IIR::Filter<float> f[3];
        for (auto& x : f)
            x.coefficients = hp;
        float peak = 0.0f;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float v = b.getSample (0, i);
            for (auto& x : f)
                v = x.processSample (v);
            if (i >= start)
                peak = std::max (peak, std::abs (v));
        }
        return juce::Decibels::gainToDecibels ((double) peak, -200.0);
    }

    juce::AudioBuffer<float> difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        juce::AudioBuffer<float> d (a);
        for (int ch = 0; ch < 2; ++ch)
            d.addFrom (ch, 0, b, ch, 0, a.getNumSamples(), -1.0f);
        return d;
    }

    juce::AudioBuffer<float> part (const juce::AudioBuffer<float>& b, double from, double seconds)
    {
        juce::AudioBuffer<float> out (2, (int) (rate * seconds));
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, 0, b, ch, (int) (rate * from), out.getNumSamples());
        return out;
    }

    /** Runs Beat Glitch over the input in blocks of `size`. */
    juce::AudioBuffer<float> glitched (const juce::AudioBuffer<float>& in, dsp::BeatGlitch::Settings s, int size)
    {
        dsp::BeatGlitch g;
        g.prepare (rate);
        juce::AudioBuffer<float> out (in);
        const double from = s.beats;
        for (int pos = 0; pos < out.getNumSamples(); pos += size)
        {
            const int len = std::min (size, out.getNumSamples() - pos);
            juce::AudioBuffer<float> chunk (out.getArrayOfWritePointers(), 2, pos, len);
            s.beats = from + pos * s.bpm / 60.0 / rate;
            g.process (chunk, len, 2, s);
        }
        return out;
    }
} // namespace

//==============================================================================
TEST_CASE ("Shhh! takes away as much of an S as its meter says, and leaves the rest of the voice alone", "[v070][deesser]")
{
    Rig r (EffectId::diiassari);
    r.set ("diiassari.tracking", 0.0f);
    r.set ("diiassari.freq", 6500.0f);
    r.set ("diiassari.threshold", -30.0f);
    r.set ("diiassari.range", 12.0f);
    const auto vowel = tone (0.5, 1000.0, 0.03f);
    for (double hz : { 6500.0, 7500.0, 9000.0, 12000.0 })
    {
        INFO (hz << " Hz");
        auto in = tone (0.5, hz, 0.1f);
        for (int ch = 0; ch < 2; ++ch)
            in.addFrom (ch, 0, vowel, ch, 0, in.getNumSamples());
        r.set ("diiassari.listen", 0.0f);
        const auto out = r.run (in);
        CHECK (r.p.getEffectHost().get ((int) EffectId::diiassari).getGainReductionDb() == Approx (12.0).margin (0.1));
        CHECK (levelAt (out, hz, 12000) - levelAt (in, hz, 12000) == Approx (-12.0).margin (hz < 7000.0 ? 2.5 : 1.0));
        CHECK (levelAt (out, 1000.0, 12000) - levelAt (in, 1000.0, 12000) == Approx (0.0).margin (0.1));
        // Listen plays the rest: together they are the voice.
        r.set ("diiassari.listen", 1.0f);
        auto removed = r.run (in);
        for (int ch = 0; ch < 2; ++ch)
            removed.addFrom (ch, 0, out, ch, 0, in.getNumSamples());
        CHECK (rmsDb (part (difference (removed, in), 0.25, 0.25), 0) < -90.0);
    }
    r.set ("diiassari.listen", 0.0f);
    r.set ("diiassari.threshold", 0.0f); // nothing is that much of an S
    r.run (silence (24000));
    const auto in = noise (rate, 0.5, 0.2f, 7);
    CHECK (rmsDb (difference (r.run (in), in), 0) < -100.0);
}

TEST_CASE ("Flanger: a one-shot sweep is silent, plays once over its length in the song's tempo, and ends", "[v070][flanger]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "autogain", 0.0f);
    r.set (k + "length", 0.0f); // one bar: 2 s at 120 bpm
    const auto in = noise (rate, 3.0, 0.2f, 3);
    for (int way : { (int) Flainsari::shotUp, (int) Flainsari::shotDown })
    {
        INFO ("sweep " << way);
        r.set (k + "start", 0.0f);
        r.set (k + "sweep", (float) way);
        CHECK (rmsDb (difference (r.run (in), in), 4800) < -100.0); // waiting: nothing but the dry sound
        for (int again = 0; again < 2; ++again)
        {
            r.set (k + "start", 1.0f);
            const auto d = difference (r.run (in), in);
            CHECK (rmsDb (part (d, 0.8, 0.4), 0) > -28.0);
            CHECK (rmsDb (part (d, 1.6, 0.3), 0) > -40.0);
            CHECK (rmsDb (part (d, 2.05, 0.9), 0) < -100.0); // over at the end of the bar
            r.set (k + "start", 0.0f);
            r.run (silence (4800));
        }
    }
}

TEST_CASE ("Flanger: every sweep, and starting or stopping one, is free of clicks", "[v070][flanger]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "age", 0.0f);
    const auto in = tone (1.0, 200.0, 0.25f);
    for (int style = 0; style < 4; ++style)
        for (int way = 0; way < 5; ++way)
        {
            INFO ("style " << style << ", sweep " << way);
            r.set (k + "style", (float) style);
            r.set (k + "sweep", (float) way);
            r.set (k + "length", 0.0f);
            r.set (k + "rate", 1.0f);
            r.set (k + "start", 0.0f);
            r.run (in);
            r.set (k + "start", 1.0f);
            const auto on = r.run (in);
            CHECK (loudestClickDb (part (on, 0.05, 0.9), 2400) < -62.0);
            CHECK (rmsDb (on, 9600) == Approx (rmsDb (in, 9600)).margin (7.0));
            r.set (k + "start", 0.0f);
            r.run (in);
        }
}

TEST_CASE ("Flanger: the default stays a flanger in mono", "[v070][flanger][mono]")
{
    // How much a mono sum still moves: the spread of its level through the sweep, in bands.
    Rig r (EffectId::flainsari);
    auto movement = [&] (float stereoPhase)
    {
        r.set ("flainsari.stereo", stereoPhase);
        const auto out = r.run (noise (rate, 8.0, 0.2f, 8));
        double spread = 0.0;
        for (double hz : { 700.0, 1500.0, 3000.0 })
        {
            juce::dsp::IIR::Filter<float> f;
            f.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (rate, (float) hz, 8.0f);
            double lo = 100.0, hi = -200.0, sum = 0.0;
            int count = 0;
            for (int i = 0; i < out.getNumSamples(); ++i)
            {
                const double y = f.processSample (0.5f * (out.getSample (0, i) + out.getSample (1, i)));
                sum += y * y;
                if (++count == 9600)
                {
                    const double db = 10.0 * std::log10 (sum / count + 1.0e-12);
                    lo = std::min (lo, db);
                    hi = std::max (hi, db);
                    sum = 0.0;
                    count = 0;
                }
            }
            spread += (hi - lo) / 3.0;
        }
        return spread;
    };
    const double usual = movement (r.get ("flainsari.stereo")), same = movement (0.0f);
    CHECK (usual > 0.75 * same);
}

//==============================================================================
TEST_CASE ("Phaser: Sharp narrows the notches and keeps them deep", "[v070][phaser]")
{
    Rig r (EffectId::feisseri);
    const juce::String k ("feisseri.");
    r.set (k + "autogain", 0.0f);
    r.set (k + "depth", 0.0f);
    r.set (k + "feedback", 0.0f);
    r.set (k + "stereo", 0.0f);
    struct Shape { int inside = 0; double deepest = 0.0; };
    auto shape = [&] (float sharp)
    {
        r.set (k + "sharp", sharp);
        Shape s;
        for (int i = 0; i < 90; ++i)
        {
            const double hz = 100.0 * std::pow (2.0, i / 14.0);
            const auto in = tone (0.12, hz, 0.1f);
            const double db = levelAt (r.run (in), hz, 2400) - levelAt (in, hz, 2400);
            s.inside += db < -6.0 ? 1 : 0;
            s.deepest = std::min (s.deepest, db);
        }
        return s;
    };
    const auto wide = shape (0.0f), narrow = shape (80.0f);
    CHECK (wide.deepest < -15.0);
    CHECK (narrow.deepest < -12.0);
    CHECK (narrow.inside > 0);
    CHECK (narrow.inside < 0.5 * wide.inside);
}

TEST_CASE ("Phaser: Follow moves the notches with the playing, both ways, and stays stable", "[v070][phaser]")
{
    Rig r (EffectId::feisseri);
    const juce::String k ("feisseri.");
    r.set (k + "autogain", 0.0f);
    r.set (k + "depth", 0.0f);
    r.set (k + "feedback", 0.0f);
    r.set (k + "stages", 0.0f); // one notch, at the centre
    r.set (k + "centre", 1000.0f);
    const auto low = tone (0.3, 1000.0, 0.2f);
    const auto notchDepth = [&] { return levelAt (r.run (low), 1000.0, 9600) - levelAt (low, 1000.0, 9600); };
    CHECK (notchDepth() < -25.0);
    r.set (k + "follow", 60.0f);
    CHECK (notchDepth() > -6.0); // pushed away while the tone plays
    r.set (k + "follow", -60.0f);
    CHECK (notchDepth() > -6.0);

    const auto in = noise (rate, 0.5, 0.3f, 6);
    for (float follow : { -100.0f, 100.0f })
        for (int style = 0; style < 3; ++style)
            for (float feedback : { -95.0f, 95.0f })
            {
                INFO ("follow " << follow << ", style " << style << ", feedback " << feedback);
                r.set (k + "follow", follow);
                r.set (k + "sharp", 100.0f);
                r.set (k + "depth", 100.0f);
                r.set (k + "rate", 8.0f);
                r.set (k + "stages", 6.0f);
                r.set (k + "style", (float) style);
                r.set (k + "feedback", feedback);
                CHECK (r.run (in).getMagnitude (0, in.getNumSamples()) < 4.0f);
            }
}

//==============================================================================
TEST_CASE ("Double: separate takes on each side, in tune, and as solid in mono", "[v070][chorus][mono]")
{
    Rig r (EffectId::chorus);
    const juce::String k ("chorus.");
    r.set (k + "style", 9.0f);
    r.set (k + "drift", 0.0f);
    r.set (k + "warmth", 0.0f);
    const auto in = noise (rate, 4.0, 0.2f, 12);
    for (int voices : { 0, 1, 3, 7 })
    {
        INFO (voices + 1 << " doubles");
        r.set (k + "voices", (float) voices);
        r.set (k + "killdry", 1.0f);
        const auto wet = r.run (in);
        double lr = 0.0, ll = 0.0, rr = 0.0, mono = 0.0;
        for (int i = 24000; i < wet.getNumSamples(); ++i)
        {
            const double a = wet.getSample (0, i), b = wet.getSample (1, i);
            lr += a * b; ll += a * a; rr += b * b;
            mono += 0.25 * (a + b) * (a + b);
        }
        CHECK (std::abs (lr) / std::sqrt (ll * rr) < 0.15);

        // With the dry sound: mono must not lose anything against the stereo, or thin out.
        r.set (k + "killdry", 0.0f);
        const auto out = r.run (in);
        double sum = 0.0, dry = 0.0, both = 0.0, cross = 0.0;
        for (int i = 24000; i < out.getNumSamples(); ++i)
        {
            const double m = 0.5 * (out.getSample (0, i) + out.getSample (1, i)), d = 0.5 * (in.getSample (0, i) + in.getSample (1, i));
            sum += m * m;
            dry += d * d;
            cross += m * d;
            both += 0.5 * (std::pow (out.getSample (0, i), 2) + std::pow (out.getSample (1, i), 2));
        }
        CHECK (cross / std::sqrt (sum * dry) > 0.75); // the original is still most of the middle
        CHECK (10.0 * std::log10 (sum / dry) > -2.5);
    }

    // The takes stay within the cents the knob promises.
    r.set (k + "voices", 0.0f);
    r.set (k + "killdry", 1.0f);
    r.set (k + "depth", 60.0f);
    const auto out = r.run (tone (8.0, 1000.0, 0.2f));
    const double promised = r.p.getEffectHost().get ((int) EffectId::chorus).getStatusText().fromLastOccurrenceOf ("within ", false, false).getDoubleValue();
    REQUIRE (promised > 5.0);
    double most = 0.0;
    std::complex<double> before;
    constexpr int hop = 480, window = 2 * hop;
    for (int start = 48000; start + window <= out.getNumSamples(); start += hop)
    {
        std::complex<double> now = 0.0;
        for (int i = 0; i < window; ++i)
            now += (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / window)) * out.getSample (0, start + i)
                   * std::polar (1.0, -juce::MathConstants<double>::twoPi * 1000.0 * (start + i) / rate);
        if (start > 48000)
        {
            const double hz = 1000.0 + std::arg (now * std::conj (before)) / juce::MathConstants<double>::twoPi * rate / hop;
            most = std::max (most, std::abs (1200.0 * std::log2 (hz / 1000.0)));
        }
        before = now;
    }
    INFO ("promised " << promised << ", reached " << most);
    CHECK (most < promised + 3.0);
    CHECK (most > 0.25 * promised);
}

//==============================================================================
TEST_CASE ("Worn: nothing at zero, then duller, thinner and less steady, without clicks", "[v070][warmth]")
{
    juce::AudioBuffer<float> in = noise (rate, 20.0, 0.2f, 21);
    auto worn = [&] (const juce::AudioBuffer<float>& x, float amount)
    {
        dsp::Wear w;
        w.reset();
        juce::AudioBuffer<float> b (x);
        for (int pos = 0; pos < b.getNumSamples(); pos += 480)
        {
            const int len = std::min (480, b.getNumSamples() - pos);
            juce::AudioBuffer<float> chunk (b.getArrayOfWritePointers(), 2, pos, len);
            w.process (chunk, len, 2, amount, rate);
        }
        return b;
    };
    CHECK (rmsDb (difference (worn (in, 0.0f), in), 0) < -200.0);

    double lastSteady = 1.0e9, lastTop = 1.0e9;
    for (float amount : { 0.1f, 0.4f, 1.0f })
    {
        INFO ("worn " << amount);
        const auto out = worn (in, amount);
        double top = 0.0;
        for (double hz : { 7000.0, 9000.0, 11000.0 })
        {
            juce::dsp::IIR::Filter<float> f;
            f.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (rate, (float) hz, 4.0f);
            for (int i = 0; i < out.getNumSamples(); ++i)
                top += std::pow (f.processSample (out.getSample (0, i)), 2.0f);
        }
        CHECK (top < lastTop);
        lastTop = top;

        double quietest = 0.0;
        const double usual = rmsDb (out, 0);
        for (double t = 0.0; t < 19.9; t += 0.05)
            quietest = std::min (quietest, rmsDb (part (out, t, 0.05), 0) - usual);
        CHECK (quietest < lastSteady);
        lastSteady = quietest;
        CHECK (usual > rmsDb (in, 0) - 22.0);
        CHECK (loudestClickDb (worn (tone (10.0, 200.0, 0.25f), amount), 4800) < -60.0);
    }
    CHECK (lastSteady < -12.0);
}

TEST_CASE ("Every character has its own tone at the same Warmth; Character Depth at 0 % keeps the old one", "[v070][warmth]")
{
    Rig r (EffectId::loyly);
    r.set ("loyly.warmth", 50.0f);
    r.set ("loyly.grain", 0.0f);
    static constexpr double bands[] { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0, 12000.0 };
    auto curveOf = [&] (int character)
    {
        r.set ("loyly.character", (float) character);
        const auto in = noise (rate, 3.0, 0.2f, 31), out = r.run (in);
        std::vector<double> db;
        for (double hz : bands)
        {
            juce::dsp::IIR::Filter<float> a, b;
            a.coefficients = b.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (rate, (float) hz, 2.0f);
            double x = 0.0, y = 0.0;
            for (int i = 0; i < in.getNumSamples(); ++i)
            {
                const float u = a.processSample (in.getSample (0, i)), v = b.processSample (out.getSample (0, i));
                if (i > 96000)
                {
                    x += u * u;
                    y += v * v;
                }
            }
            db.push_back (10.0 * std::log10 (y / x));
        }
        return db;
    };
    auto closest = [&]
    {
        std::vector<std::vector<double>> all;
        for (int k = 0; k < 5; ++k)
            all.push_back (curveOf (k));
        double least = 100.0;
        for (size_t a = 0; a < all.size(); ++a)
            for (size_t b = a + 1; b < all.size(); ++b)
            {
                double sum = 0.0;
                for (size_t i = 0; i < std::size (bands); ++i)
                    sum += std::pow (all[a][i] - all[b][i], 2);
                least = std::min (least, std::sqrt (sum / std::size (bands)));
            }
        return least;
    };
    const double apart = closest();
    r.set ("loyly.chardepth", 0.0f);
    const double before = closest();
    std::cout << "closest two characters: " << apart << " dB apart, " << before << " dB with Character Depth at 0 %\n";
    CHECK (apart > 1.5);
    CHECK (apart > 1.5 * before);
}

//==============================================================================
TEST_CASE ("Beat Glitch: pieces land on the beat and are what they should be", "[v070][glitch]")
{
    using B = dsp::BeatGlitch;
    // 120 bpm: a beat is 24000 samples, a sixteenth 6000. The piece starts on beat 4 of the bar.
    const auto in = noise (rate, 2.0, 0.3f, 41);
    B::Settings s;
    s.when = 2;
    s.slice = 0.25;
    constexpr int beat4 = 72000, slice = 6000, margin = 200;

    auto same = [&] (const juce::AudioBuffer<float>& out, int at, auto&& source, int len)
    {
        double e = 0.0, x = 0.0;
        for (int i = at + margin; i < at + len - margin; ++i)
        {
            const double want = in.getSample (0, source (i)), d = out.getSample (0, i) - want;
            e += d * d;
            x += want * want;
        }
        return 10.0 * std::log10 (e / x + 1.0e-20);
    };

    for (int mode : { (int) B::stutter, (int) B::reverse, (int) B::tapeStop, (int) B::gate })
    {
        INFO ("mode " << mode);
        s.mode = mode;
        const auto out = glitched (in, s, 512);
        CHECK (same (out, 24000, [] (int i) { return i; }, 48000) < -100.0); // untouched before
        CHECK (rmsDb (difference (glitched (in, s, 64), out), 0) < -90.0);   // the same with any block size
        CHECK (rmsDb (difference (glitched (in, s, 333), out), 0) < -90.0);
    }
    s.mode = B::stutter;
    {
        const auto out = glitched (in, s, 512);
        for (int k = 0; k < 4; ++k)
            CHECK (same (out, beat4 + k * slice, [&] (int i) { return i - k * slice; }, slice) < -60.0);
    }
    s.mode = B::reverse;
    {
        const auto out = glitched (in, s, 512);
        for (int k = 0; k < 4; ++k)
            CHECK (same (out, beat4 + k * slice, [&] (int i) { return i - 2 * (i - beat4 - k * slice); }, slice) < -60.0);
    }
    s.mode = B::tapeStop;
    {
        const auto t = tone (2.0, 1000.0, 0.3f), out = glitched (t, s, 512);
        // Half way through the beat the tape runs at half speed.
        juce::AudioBuffer<float> middle (2, 1200);
        for (int ch = 0; ch < 2; ++ch)
            middle.copyFrom (ch, 0, out, ch, beat4 + 12000 - 600, 1200);
        CHECK (levelAt (middle, 500.0, 0) > levelAt (middle, 1000.0, 0) + 12.0);
        CHECK (rmsDb (part (out, 1.995, 0.005), 0) < -40.0);
    }
    s.mode = B::gate;
    s.when = 0;
    {
        const auto out = glitched (in, s, 512);
        for (int step = 1; step < 16; ++step)
        {
            const double db = rmsDb (part (out, (step * slice + margin) / rate, 0.8 * (slice - 2 * margin) / rate), 0);
            CHECK ((B::gateOpen (0, step) ? db > -20.0 : db < -100.0));
        }
    }
}

TEST_CASE ("Beat Glitch: no clicks on a steady tone, and safe at any tempo", "[v070][glitch]")
{
    using B = dsp::BeatGlitch;
    const auto t = tone (4.0, 100.0, 0.25f);
    for (int mode = 1; mode <= 4; ++mode)
        for (double slice : { 0.0625, 0.25, 1.0, 16.0 })
            for (double bpm : { 20.0, 120.0, 300.0 })
            {
                INFO ("mode " << mode << ", slice " << slice << ", bpm " << bpm);
                B::Settings s;
                s.mode = mode;
                s.slice = slice;
                s.bpm = bpm;
                s.when = 0;
                const auto out = glitched (t, s, 256);
                CHECK (out.getMagnitude (0, out.getNumSamples()) < 0.4f);
                CHECK (loudestClickDb (out, 9600) < -45.0);
            }
}

TEST_CASE ("Murskaaja: Beat Glitch works in the plugin, and is silent about it when off", "[v070][glitch]")
{
    Rig r (EffectId::bittikrassari);
    auto& e = r.p.getEffectHost().get ((int) EffectId::bittikrassari);
    CHECK (e.getStatusText().isEmpty());
    const auto in = noise (rate, 2.0, 0.2f, 5);
    const double off = rmsDb (r.run (in), 0);
    r.set ("bittikrassari.beat", 4.0f);
    r.set ("bittikrassari.beatwhen", 0.0f);
    CHECK (e.getStatusText().startsWith ("Gate"));
    CHECK (rmsDb (r.run (in), 0) == Approx (off - 3.4).margin (0.7)); // open a little under half of the time
}

//==============================================================================
TEST_CASE ("Filter: Ring Mod and Shift put the frequencies where they say", "[v070][filter]")
{
    Rig r (EffectId::suodatin);
    r.set ("suodatin.autogain", 0.0f);
    r.set ("suodatin.drive", 0.0f);
    r.set ("suodatin.resonance", 0.0f);
    const auto in = tone (1.0, 1000.0, 0.1f);
    const double dry = levelAt (in, 1000.0, 24000);

    r.set ("suodatin.type", (float) Suodatin::ringMod);
    r.set ("suodatin.cutoff", 300.0f);
    auto out = r.run (in);
    CHECK (levelAt (out, 700.0, 24000) == Approx (dry - 3.0).margin (0.5));
    CHECK (levelAt (out, 1300.0, 24000) == Approx (dry - 3.0).margin (0.5));
    CHECK (levelAt (out, 1000.0, 24000) < dry - 50.0);

    r.set ("suodatin.cutoff", 4000.0f); // 200 Hz
    r.set ("suodatin.type", (float) Suodatin::shiftUp);
    out = r.run (in);
    CHECK (levelAt (out, 1200.0, 24000) == Approx (dry).margin (0.3));
    CHECK (levelAt (out, 800.0, 24000) < dry - 45.0);
    CHECK (levelAt (out, 1000.0, 24000) < dry - 50.0);
    CHECK (r.p.getEffectHost().get ((int) EffectId::suodatin).getStatusText().contains ("200"));
    r.set ("suodatin.type", (float) Suodatin::shiftDown);
    out = r.run (in);
    CHECK (levelAt (out, 800.0, 24000) == Approx (dry).margin (0.3));
    CHECK (levelAt (out, 1200.0, 24000) < dry - 45.0);

    // Resonance goes round and round, but never away.
    for (int type : { (int) Suodatin::ringMod, (int) Suodatin::shiftUp, (int) Suodatin::shiftDown })
    {
        r.set ("suodatin.type", (float) type);
        r.set ("suodatin.resonance", 100.0f);
        r.set ("suodatin.drive", 24.0f);
        CHECK (r.run (noise (rate, 2.0, 0.5f, 3)).getMagnitude (0, 96000) < 4.0f);
        r.run (silence (96000));
        INFO ("type " << type);
        CHECK (rmsDb (r.run (silence (48000)), 0) < -80.0);
        r.set ("suodatin.drive", 0.0f);
    }
}

TEST_CASE ("Filter: Formant moves the vowel, and ready-made patterns play without the Step knobs", "[v070][filter]")
{
    Rig r (EffectId::suodatin);
    r.set ("suodatin.autogain", 0.0f);
    r.set ("suodatin.type", (float) Suodatin::vowel);
    r.set ("suodatin.resonance", 60.0f);
    const auto in = noise (rate, 2.0, 0.2f, 51);
    auto balance = [&] (float formant) // highs against lows
    {
        r.set ("suodatin.formant", formant);
        const auto out = r.run (in);
        juce::dsp::IIR::Filter<float> lo, hi;
        lo.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (rate, 700.0f);
        hi.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 700.0f);
        double a = 0.0, b = 0.0;
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            a += std::pow (lo.processSample (out.getSample (0, i)), 2.0f);
            b += std::pow (hi.processSample (out.getSample (0, i)), 2.0f);
        }
        return 10.0 * std::log10 (b / a);
    };
    const double small = balance (7.0f), usual = balance (0.0f), big = balance (-7.0f);
    CHECK (small > usual + 1.0);
    CHECK (usual > big + 1.0);

    r.set ("suodatin.formant", 0.0f);
    r.set ("suodatin.type", 0.0f);
    r.set ("suodatin.cutoff", 200.0f);
    r.set ("suodatin.seqamount", 60.0f);
    for (int s = 1; s <= 8; ++s)
        r.set ("suodatin.step" + juce::String (s), 0.0f);
    const double still = rmsDb (r.run (in), 24000);
    r.set ("suodatin.pattern", 1.0f);
    CHECK (rmsDb (r.run (in), 24000) > still + 3.0);
}

TEST_CASE ("Filter: changing the type keeps the level", "[v070][filter]")
{
    Rig r (EffectId::suodatin);
    const auto in = noise (rate, 4.0, 0.15f, 61), after = noise (rate, 1.0, 0.15f, 62);
    r.run (in);
    for (int type : { (int) Suodatin::vowel, 0, 2, (int) Suodatin::ringMod, (int) Suodatin::vowel, (int) Suodatin::shiftUp })
    {
        INFO ("type " << type);
        r.set ("suodatin.type", (float) type);
        const auto out = r.run (after);
        CHECK (rmsDb (part (out, 0.3, 0.7), 0) == Approx (rmsDb (after, 0)).margin (1.5));
        CHECK (rmsDb (part (out, 0.0, 0.3), 0) < rmsDb (after, 0) + 6.0);
    }
}

TEST_CASE ("Lists that got longer leave old automation, versions and projects where they were", "[v070][state]")
{
    Rig r (EffectId::chorus);
    auto& state = r.p.getState();
    for (const auto& [id, before] : { std::pair { "chorus.style", 9 }, std::pair { "suodatin.type", 18 }, std::pair { "suodatin.typeb", 18 }, std::pair { "effect", 16 } })
    {
        INFO (id);
        juce::RangedAudioParameter* p = state.getParameter (id);
        REQUIRE (p != nullptr);
        const auto& choice = dynamic_cast<const juce::AudioParameterChoice&> (*p);
        CHECK (choice.choices.size() > before);
        if (p->paramID != ParamIDs::effect) // which this test has chosen
            CHECK (choice.getIndex() == juce::roundToInt (p->convertFrom0to1 (p->getDefaultValue())));
        for (int i = 0; i < choice.choices.size(); ++i)
        {
            if (i < before)
            {
                p->setValueNotifyingHost ((float) i / (float) (before - 1)); // as v0.6.0 wrote it
                CHECK (choice.getIndex() == i);
            }
            p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
            CHECK (choice.getIndex() == i);
            CHECK (juce::roundToInt (state.getRawParameterValue (id)->load()) == i);
            CHECK (p->getCurrentValueAsText() == choice.choices[i]);
            CHECK (p->getValueForText (choice.choices[i]) == Approx (p->getValue()));
        }
        CHECK (p->convertFrom0to1 (0.0f) == 0.0f);
        CHECK (juce::roundToInt (p->convertFrom0to1 (1.0f)) == before - 1);
    }

    juce::MemoryBlock saved;
    r.set ("chorus.style", 9.0f);
    r.p.getStateInformation (saved);
    r.set ("chorus.style", 2.0f);
    r.p.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (r.get ("chorus.style") == 9.0f);
}

TEST_CASE ("Projects and presets from before v0.7.0 keep the old Loyly", "[v070][state]")
{
    const juce::ScopedJuceInitialiser_GUI init; // p and q outlive the rig below
    AfaxProcessor p;
    auto tree = p.getState().copyState();
    for (const char* id : { "loyly.chardepth", "loyly.worn", "amount", "motion" })
        tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);
    AfaxProcessor q;
    q.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (q.getState().getRawParameterValue ("loyly.chardepth")->load() == 0.0f);
    CHECK (q.getState().getRawParameterValue ("loyly.worn")->load() == 0.0f);
    CHECK (q.getState().getRawParameterValue (ParamIDs::amount)->load() == 100.0f);

    // A user's own preset, too.
    Rig r (EffectId::loyly);
    auto& presets = r.p.getPresets();
    const auto folder = juce::File::createTempFile ("afaxpresets");
    presets.setUserRoot (folder);
    REQUIRE (presets.saveUser (EffectId::loyly, "Mine"));
    auto entry = presets.getEntries (EffectId::loyly).back();
    REQUIRE (entry.kind == PresetManager::Entry::Kind::user);
    presets.load (entry);
    CHECK (r.get ("loyly.chardepth") == 100.0f);
    auto text = entry.file.loadFileAsString();
    juce::StringArray lines;
    lines.addLines (text);
    for (int i = lines.size(); --i >= 0;)
        if (lines[i].contains ("loyly.chardepth"))
            lines.remove (i);
    entry.file.replaceWithText (lines.joinIntoString ("\n"));
    presets.load (entry);
    CHECK (r.get ("loyly.chardepth") == 0.0f);
    folder.deleteRecursively();
}

//==============================================================================
namespace
{
    /** Sends a quiet click through and compares what comes out with the picture, frequency by frequency: the
        largest difference in dB. The bottoms of notches are left out. The sweep goes on while the click
        rings, so the picture may be from just before or just after it. */
    template <typename Fx>
    double pictureErrorDb (Rig& r, const Fx& fx, double highest)
    {
        std::vector<double> frequencies, before;
        for (double hz = 60.0; hz < highest; hz *= 1.11)
        {
            frequencies.push_back (hz);
            before.push_back (fx.responseNow ((float) hz));
        }
        auto click = silence (4800);
        for (int ch = 0; ch < 2; ++ch)
            click.setSample (ch, 0, 0.01f);
        const auto out = r.run (click);
        double worst = 0.0;
        for (size_t k = 0; k < frequencies.size(); ++k)
        {
            std::complex<double> sum = 0.0;
            for (int i = 0; i < out.getNumSamples(); ++i)
                sum += (double) out.getSample (0, i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * frequencies[k] * i / rate);
            const double heard = 20.0 * std::log10 (std::abs (sum) / 0.01 + 1.0e-9), after = fx.responseNow ((float) frequencies[k]);
            if (std::max (heard, std::max (before[k], after)) > -15.0)
                worst = std::max (worst, std::min (std::abs (before[k] - heard), std::abs (after - heard)));
        }
        return worst;
    }
} // namespace

TEST_CASE ("The flanger's picture is what the flanger does", "[v070][look][flanger]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    const auto& fx = static_cast<const Flainsari&> (r.p.getEffectHost().get ((int) EffectId::flainsari));
    r.set (k + "autogain", 0.0f);
    r.set (k + "rate", 0.02f); // as good as standing still
    r.set (k + "length", 4.0f);
    for (float depth : { 0.0f, 80.0f })
        for (float feedback : { 30.0f, -30.0f })
            for (int style : { 0, 1, 3 })
                for (int sweep : { (int) Flainsari::backAndForth, (int) Flainsari::endlessUp, (int) Flainsari::endlessDown, (int) Flainsari::shotUp, (int) Flainsari::shotDown })
                {
                    INFO ("style " << style << ", sweep " << sweep << ", feedback " << feedback << ", depth " << depth);
                    r.set (k + "start", 0.0f);
                    r.set (k + "style", (float) style);
                    r.set (k + "sweep", (float) sweep);
                    r.set (k + "feedback", feedback);
                    r.set (k + "depth", depth);
                    r.run (silence (4800));
                    if (sweep == Flainsari::shotUp || sweep == Flainsari::shotDown)
                    {
                        CHECK_FALSE (fx.isSweeping());
                        CHECK (std::abs (fx.responseNow (700.0f)) < 0.01f);
                    }
                    r.set (k + "start", 1.0f);
                    r.run (silence (4 * 48000));
                    CHECK (pictureErrorDb (r, fx, depth > 0.0f ? 1200.0 : 8000.0) < 1.5);
                }
}

TEST_CASE ("The phaser's picture is what the phaser does", "[v070][look][phaser]")
{
    Rig r (EffectId::feisseri);
    const juce::String k ("feisseri.");
    const auto& fx = static_cast<const Feisseri&> (r.p.getEffectHost().get ((int) EffectId::feisseri));
    r.set (k + "autogain", 0.0f);
    r.set (k + "rate", 0.02f);
    r.set (k + "depth", 25.0f);
    for (int style : { (int) Feisseri::vintage, (int) Feisseri::modern, (int) Feisseri::endless })
        for (int stages : { 1, 3, 6 })
            for (float sharp : { 0.0f, 50.0f })
            {
                INFO ("style " << style << ", stages choice " << stages << ", sharp " << sharp);
                r.set (k + "style", (float) style);
                r.set (k + "stages", (float) stages);
                r.set (k + "sharp", sharp);
                r.run (silence (3 * 48000));
                CHECK (pictureErrorDb (r, fx, 8000.0) < 1.5);
            }

    // With Follow, playing moves the notches in the picture as well.
    r.set (k + "depth", 0.0f);
    r.set (k + "follow", 50.0f);
    r.run (silence (96000));
    const float resting = fx.centreNow();
    r.run (tone (0.5, 200.0, 0.3f));
    CHECK (fx.centreNow() > 2.0f * resting);
}

TEST_CASE ("The copier's picture is the pitch that the chorus really makes", "[v070][look][chorus]")
{
    Rig r (EffectId::chorus);
    const juce::String k ("chorus.");
    const auto& fx = static_cast<const Chorus&> (r.p.getEffectHost().get ((int) EffectId::chorus));
    r.set (k + "killdry", 1.0f);
    r.set (k + "drift", 0.0f);
    r.set (k + "warmth", 0.0f);
    r.set (k + "voices", 0.0f);
    r.set (k + "depth", 60.0f);
    r.set (k + "rate", 0.7f);
    for (int style : { (int) Chorus::modern, (int) Chorus::ensemble, (int) Chorus::dimension, (int) Chorus::poly60I, (int) Chorus::poly60II, (int) Chorus::bluePedal, (int) Chorus::doubler })
    {
        INFO ("style " << style);
        r.set (k + "style", (float) style);
        if (style == Chorus::dimension)
            continue; // each side carries both voices there: no single pitch to measure
        r.run (tone (1.0, 1000.0, 0.2f));
        const auto out = r.run (tone (4.0, 1000.0, 0.2f));
        const auto sweep = fx.getSweep();
        CHECK (sweep.mostCents() > 3.0f);

        // The pitch every 10 ms, against how fast the picture says the delay changed.
        constexpr int hop = 480, window = 2 * hop;
        std::complex<double> before;
        double error = 0.0, size = 0.0;
        for (int start = 0; start + window <= out.getNumSamples(); start += hop)
        {
            std::complex<double> now = 0.0;
            for (int i = 0; i < window; ++i)
                now += (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / window)) * out.getSample (0, start + i)
                       * std::polar (1.0, -juce::MathConstants<double>::twoPi * 1000.0 * (start + i) / rate);
            if (start > 0)
            {
                const double heard = 1200.0 * std::log2 (1.0 + std::arg (now * std::conj (before)) / juce::MathConstants<double>::twoPi * rate / hop / 1000.0);
                auto from = sweep, to = sweep;
                from.advance ((start - out.getNumSamples()) / rate); // the middle of the window before
                to.advance ((start + hop - out.getNumSamples()) / rate);
                const double shown = 1200.0 * std::log2 (1.0 - 0.001 * (double) (to.at (0, 0) - from.at (0, 0)) / (hop / rate));
                error += (heard - shown) * (heard - shown);
                size += heard * heard;
            }
            before = now;
        }
        CHECK (error < 0.05 * size);
    }
}
