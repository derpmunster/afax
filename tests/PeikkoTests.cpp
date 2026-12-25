// Peikko (v0.8.0): the note, the size, hits in time, chords, Freeze, Spread, Melody, and what the window says about it.
#include "TestRig.h"
#include "PluginEditor.h"
#include "effects/Peikko.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi, rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;
    using Shifter = dsp::GrainShifter;
    using Settings = Shifter::Settings;

    /** Somebody singing "aah" on one note. The resonances stay where they are, whatever the note. */
    Buffer voice (double seconds, double hz, float amp = 0.2f)
    {
        Buffer b (2, (int) (rate * seconds));
        b.clear();
        for (int h = 1; h * hz < 6000.0; ++h)
        {
            const double f = h * hz;
            double strength = 0.03;
            for (auto [centre, width, height] : { std::array { 700.0, 130.0, 1.0 }, { 1150.0, 150.0, 0.7 }, { 2700.0, 250.0, 0.25 } })
                strength += height / (1.0 + std::pow ((f - centre) / width, 2.0));
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.addSample (0, i, amp * (float) (strength * std::sin (twoPi * f * i / rate + 0.4 * h * h)));
        }
        b.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
        return b;
    }

    /** Low hits with a short tail, one at each of `times`. */
    Buffer drums (double seconds, const std::vector<double>& times)
    {
        Buffer b (2, (int) (rate * seconds));
        b.clear();
        juce::Random rng (3);
        for (double at : times)
            for (int i = 0; i < (int) (0.25 * rate); ++i)
            {
                const double t = i / rate;
                const float v = (float) (0.5 * std::exp (-t * 22.0) * std::sin (twoPi * 170.0 * t) + 0.15 * std::exp (-t * 300.0) * (rng.nextDouble() * 2.0 - 1.0));
                if (const int k = (int) (at * rate) + i; k < b.getNumSamples())
                    for (int ch = 0; ch < 2; ++ch)
                        b.addSample (ch, k, v);
            }
        return b;
    }

    Buffer chord (double seconds)
    {
        Buffer b (2, (int) (rate * seconds));
        b.clear();
        for (double root : { 261.63, 329.63, 392.0 })
            for (int h = 1; h <= 5; ++h)
                for (int i = 0; i < b.getNumSamples(); ++i)
                    b.addSample (0, i, 0.09f / (float) h * (float) std::sin (twoPi * root * h * i / rate));
        b.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
        return b;
    }

    /** Runs the engine; `at` may change the settings along the way (seconds, called before each block). */
    Buffer shift (const Buffer& in, Settings s, int size = 256, const std::function<void (Settings&, double)>& at = {}, Shifter* engine = nullptr)
    {
        Shifter own;
        auto& e = engine != nullptr ? *engine : own;
        e.prepare (rate);
        Buffer out (in);
        for (int pos = 0; pos < out.getNumSamples(); pos += size)
        {
            if (at)
                at (s, pos / rate);
            e.process (out.getWritePointer (0, pos), out.getWritePointer (1, pos), std::min (size, out.getNumSamples() - pos), s);
        }
        return out;
    }

    Buffer part (const Buffer& b, double from, double seconds)
    {
        Buffer out (2, (int) (rate * seconds));
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, 0, b, ch, (int) (rate * from), out.getNumSamples());
        return out;
    }

    /** How often the sound repeats itself, in Hz (45 to 1000). */
    double noteOf (const Buffer& b)
    {
        const auto* x = b.getReadPointer (0);
        const int n = b.getNumSamples(), longest = (int) (rate / 45.0);
        std::vector<double> alike;
        for (int lag = 0; lag <= longest + 1; ++lag)
        {
            double cross = 0.0, energy = 1.0e-9;
            for (int i = 0; i + longest + 1 < n; ++i)
            {
                cross += (double) x[i] * x[i + lag];
                energy += (double) x[i + lag] * x[i + lag];
            }
            alike.push_back (cross / std::sqrt (energy));
        }
        double best = 0.0;
        for (int lag = (int) (rate / 1000.0); lag <= longest; ++lag)
            best = std::max (best, alike[(size_t) lag]);
        for (int lag = (int) (rate / 1000.0); lag <= longest; ++lag)
        {
            const auto k = (size_t) lag;
            if (alike[k] > 0.93 * best && alike[k] >= alike[k - 1] && alike[k] >= alike[k + 1])
                return rate / (lag + 0.5 * (alike[k - 1] - alike[k + 1]) / (alike[k - 1] - 2.0 * alike[k] + alike[k + 1]));
        }
        return 0.0;
    }
    double semitones (double hz, double from) { return 12.0 * std::log2 (hz / from); }

    std::vector<double> spectrum (const Buffer& b)
    {
        constexpr int order = 15, size = 1 << order;
        std::vector<float> d ((size_t) size * 2, 0.0f);
        for (int i = 0; i < std::min (size, b.getNumSamples()); ++i)
            d[(size_t) i] = b.getSample (0, i) * (float) (0.5 - 0.5 * std::cos (twoPi * i / std::min (size, b.getNumSamples())));
        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (d.data());
        std::vector<double> power;
        for (int k = 0; k < size / 2; ++k)
            power.push_back ((double) d[(size_t) k] * d[(size_t) k]);
        return power;
    }

    /** Where the middle of the sound lies between 300 Hz and 8 kHz, in semitones: it moves with the resonances. */
    double colourOf (const Buffer& b)
    {
        const auto power = spectrum (b);
        double sum = 0.0, all = 0.0;
        for (size_t k = 1; k < power.size(); ++k)
            if (const double hz = (double) k * rate / (2.0 * (double) power.size()); hz > 300.0 && hz < 8000.0)
            {
                sum += power[k] * 12.0 * std::log2 (hz);
                all += power[k];
            }
        return sum / all;
    }

    /** What is left above 9 kHz at its loudest, in dB: clicks, when the input has nothing up there. */
    double clickDb (const Buffer& b, double from, double to)
    {
        juce::dsp::IIR::Filter<float> f[4];
        for (auto& x : f)
            x.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 9000.0f);
        float peak = 0.0f;
        for (int i = 0; i < std::min (b.getNumSamples(), (int) (to * rate)); ++i)
        {
            float v = b.getSample (0, i);
            for (auto& x : f)
                v = x.processSample (v);
            if (i >= (int) (from * rate))
                peak = std::max (peak, std::abs (v));
        }
        return juce::Decibels::gainToDecibels ((double) peak, -200.0);
    }

    double level (const Buffer& b, double from, double seconds) { return rmsDb (part (b, from, seconds), 0); }

    Settings with (Shifter::Mode mode, float pitch, float size)
    {
        Settings s;
        s.mode = mode;
        s.pitch = pitch;
        s.size = size;
        return s;
    }

    /** A drum loop at 120 BPM after one beat of silence: when the kicks and snares come that carry the beat, and when the hits in between (seconds). */
    struct Groove
    {
        Buffer sound;
        std::vector<double> main, between;
    };

    enum class Drum { kick, snare, softSnare, hat, conga };

    void hit (Buffer& b, double sr, double at, Drum drum, juce::Random& rng)
    {
        const double hz = 220.0 + 180.0 * rng.nextDouble(); // no two congas are tuned alike
        double phase = 0.0, last = 0.0;
        for (int i = 0; i < (int) (0.5 * sr); ++i) // until nothing is left: an end that is cut off would be a hit of its own
        {
            const double t = i / sr, noise = rng.nextDouble() * 2.0 - 1.0;
            phase += twoPi * (45.0 + 70.0 * std::exp (-t / 0.02)) / sr;
            const double snare = 0.3 * std::exp (-t / 0.05) * std::sin (twoPi * 190.0 * t) + 0.35 * std::exp (-t / 0.06) * noise;
            const double v = drum == Drum::kick        ? 0.6 * std::exp (-t / 0.09) * std::sin (phase) + 0.05 * std::exp (-t / 0.002) * noise
                             : drum == Drum::snare     ? snare
                             : drum == Drum::softSnare ? 0.2 * snare
                             : drum == Drum::hat       ? 0.1 * std::exp (-t / 0.03) * (noise - last)
                                                       : 0.5 * std::exp (-t / 0.05) * std::sin (twoPi * hz * t);
            last = noise;
            if (const int k = juce::roundToInt (at * sr) + i; k < b.getNumSamples())
                for (int ch = 0; ch < 2; ++ch)
                    b.addSample (ch, k, (float) v);
        }
    }

    /** Kicks on 1 and on the "and" of 3, snares on 2 and 4, hats and soft snares in between. */
    Groove twoStep (double sr, int bars)
    {
        Groove g { Buffer (2, (int) ((0.5 + 2.0 * bars) * sr)), {}, {} };
        g.sound.clear();
        juce::Random rng (11);
        const std::pair<double, Drum> hits[] { { 0.0, Drum::kick }, { 0.5, Drum::hat }, { 1.0, Drum::snare }, { 1.5, Drum::hat }, { 1.75, Drum::softSnare },
                                               { 2.0, Drum::hat }, { 2.5, Drum::kick }, { 3.0, Drum::snare }, { 3.5, Drum::hat }, { 3.75, Drum::softSnare } };
        for (int bar = 0; bar < bars; ++bar)
            for (auto [beat, drum] : hits)
            {
                const double at = 0.5 + 2.0 * bar + 0.5 * beat;
                hit (g.sound, sr, at, drum, rng);
                (drum == Drum::kick || drum == Drum::snare ? g.main : g.between).push_back (at);
            }
        return g;
    }

    /** How alike two sounds are just after a time, however loud: 1 the same, 0 something else. */
    double likeness (const Buffer& out, const Buffer& in, double sr, double at, int late)
    {
        double cross = 0.0, a = 1.0e-9, b = 1.0e-9;
        for (int i = (int) ((at + 0.002) * sr); i < (int) ((at + 0.05) * sr); ++i)
            if (i + late < out.getNumSamples())
            {
                const double x = in.getSample (0, i), y = out.getSample (0, i + late);
                cross += x * y;
                a += x * x;
                b += y * y;
            }
        return cross / std::sqrt (a * b);
    }

    /** How many of the hits play themselves, in percent; those of the first bar don't count, because little has come before them. */
    int stayed (const Buffer& out, const Groove& g, const std::vector<double>& times, double sr, int late)
    {
        int all = 0, same = 0;
        for (double at : times)
            if (at > 2.4)
            {
                ++all;
                same += likeness (out, g.sound, sr, at, late) > 0.97 ? 1 : 0;
            }
        REQUIRE (all > 0);
        return 100 * same / all;
    }
} // namespace

TEST_CASE ("Peikko with nothing turned up only delays the sound, by the latency it reports", "[dsp][peikko][v080]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int mode : { 0, 1, 2 })
        {
            INFO (sr << " Hz, mode " << mode);
            Rig r (EffectId::peikko, sr);
            r.set ("peikko.mode", (float) mode);
            r.run (silence ((int) (0.2 * sr)));
            const int late = r.p.getLatencySamples();
            CHECK (late == juce::roundToInt (0.040 * sr));
            const auto in = noise (sr, 1.0, 0.3f, 4);
            const auto out = r.run (in);
            double rest = 0.0;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i + late < in.getNumSamples(); ++i)
                    rest = std::max (rest, (double) std::abs (out.getSample (ch, i + late) - in.getSample (ch, i)));
            CHECK (juce::Decibels::gainToDecibels (rest, -200.0) < -100.0);
        }
}

TEST_CASE ("Pitch moves the note and not the size; Formant moves the size and not the note", "[dsp][peikko][v080]")
{
    for (double hz : { 110.0, 220.0 })
    {
        const auto in = voice (1.4, hz);
        const auto before = part (in, 0.6, 0.6);
        CHECK (noteOf (before) == Approx (hz).epsilon (0.001));
        for (float pitch : { -12.0f, -5.0f, 0.0f, 0.3f, 7.0f, 12.0f })
            for (float size : { -7.0f, 0.0f, 6.0f })
            {
                INFO (hz << " Hz, pitch " << pitch << ", size " << size);
                const auto out = part (shift (in, with (Shifter::Mode::voice, pitch, size)), 0.6, 0.6);
                CHECK (semitones (noteOf (out), hz) == Approx (pitch).margin (0.1));
                if (hz * std::exp2 (pitch / 12.0) < 200.0) // further apart, the overtones miss the resonances
                    CHECK (colourOf (out) - colourOf (before) == Approx (size).margin (2.0));
                CHECK (loudness (out, rate) == Approx (loudness (before, rate)).margin (1.5));
            }
    }
}

TEST_CASE ("Peikko sounds the same whatever the host's block size", "[dsp][peikko][v080]")
{
    const auto song = voice (1.0, 160.0);
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::drums, Shifter::Mode::texture })
    {
        auto s = with (mode, 5.0f, -3.0f);
        s.scatter = 0.3f;
        s.spread = 0.5f;
        const auto a = shift (song, s, 512);
        for (int size : { 1, 37, 1000 })
        {
            auto b = shift (song, s, size);
            for (int ch = 0; ch < 2; ++ch)
                b.addFrom (ch, 0, a, ch, 0, a.getNumSamples(), -1.0f);
            CHECK (rmsDb (b, 0) < -110.0);
        }
    }
}

TEST_CASE ("Drums stay in time and whole, however far they are moved", "[dsp][peikko][v080]")
{
    std::vector<double> times;
    for (double t = 0.2; t < 3.6; t += times.size() % 3 == 2 ? 0.17 : 0.25) // not on one grid
        times.push_back (t);
    const auto in = drums (4.0, times);
    auto start = [] (const Buffer& b, double near)
    {
        const int from = (int) ((near - 0.030) * rate), to = (int) ((near + 0.050) * rate);
        const float top = b.getMagnitude (0, from, to - from);
        for (int i = from; i < to; ++i)
            if (std::abs (b.getSample (0, i)) > 0.3f * top)
                return i / rate;
        return 0.0;
    };
    for (float pitch : { -12.0f, -5.0f, 3.0f, 7.0f, 12.0f })
    {
        INFO ("pitch " << pitch);
        const auto out = shift (in, with (Shifter::Mode::drums, pitch, 0.0f));
        for (size_t k = 1; k + 1 < times.size(); ++k)
        {
            INFO ("hit " << k);
            CHECK (std::abs (start (out, times[k] + 0.040) - 0.040 - start (in, times[k])) < 0.004);
            CHECK (out.getMagnitude (0, (int) ((times[k] + 0.040) * rate), 2400) > 0.2f);
        }
        CHECK (loudness (out, rate) == Approx (loudness (in, rate)).margin (1.5));
    }
}

TEST_CASE ("The attack of a drum hit is as tall as it was, also in a new order", "[dsp][peikko][v080]")
{
    // Mostly attack: a loud click and a quiet shell.
    Buffer in (2, (int) (4.0 * rate));
    in.clear();
    juce::Random rng (5);
    for (int k = 0; k < 15; ++k)
        for (int i = 0; i < (int) (0.2 * rate); ++i)
        {
            const double t = i / rate, loud = k % 3 == 1 ? 0.3 : 1.0;
            const float v = (float) (loud * (0.5 * std::exp (-t * 500.0) * (rng.nextDouble() * 2.0 - 1.0) + 0.12 * std::exp (-t * 25.0) * std::sin (twoPi * 190.0 * t)));
            for (int ch = 0; ch < 2; ++ch)
                in.addSample (ch, (int) ((0.2 + 0.25 * k) * rate) + i, v);
        }
    const float before = in.getMagnitude (0, in.getNumSamples());
    for (float pitch : { -9.0f, -2.0f, 3.0f, 9.0f })
        for (float scatter : { 0.0f, 0.6f })
        {
            INFO ("pitch " << pitch << ", scatter " << scatter);
            auto s = with (Shifter::Mode::drums, pitch, 0.0f);
            s.scatter = scatter;
            CHECK (juce::Decibels::gainToDecibels (shift (in, s).getMagnitude (0, in.getNumSamples()) / before) < 3.0f);
        }
}

TEST_CASE ("Scatter leaves the kicks and snares that carry the beat where they are", "[peikko][v110]")
{
    using Sound = Effect::Sound;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto loop = twoStep (sr, 8);
        auto play = [&] (Sound sound)
        {
            Rig r (EffectId::peikko, sr);
            r.p.getEffectHost().get ((int) EffectId::peikko).setSound (sound);
            r.set ("peikko.mode", 1.0f);
            r.set ("peikko.scatter", 100.0f);
            return std::pair { r.run (loop.sound), r.p.getLatencySamples() };
        };
        INFO (sr << " Hz");
        const auto [now, late] = play (Sound::latest);
        CHECK (stayed (now, loop, loop.main, sr, late) == 100);
        CHECK (stayed (now, loop, loop.between, sr, late) < 25); // one in ten finds nothing to swap with that is new enough
        const auto [then, late2] = play (Sound::v1); // a project of v1.0.0 keeps its own new order
        CHECK (stayed (then, loop, loop.main, sr, late2) < 50);
    }
}

TEST_CASE ("Where every hit is a strong one, Scatter leaves those on the host's beats", "[dsp][peikko][v110]")
{
    // Congas on every sixteenth, at several tempos. At 70 BPM people nod twice as often as the host counts.
    for (auto [bpm, nods] : { std::pair { 120.0, 1.0 }, { 70.0, 0.5 }, { 174.0, 1.0 }, { 200.0, 1.0 } })
    {
        Groove g { Buffer (2, (int) (12.0 * rate)), {}, {} };
        g.sound.clear();
        juce::Random rng (12);
        for (int k = 0; 15.0 * k / bpm < 11.5; ++k)
        {
            const double at = 15.0 * k / bpm, along = 0.25 * k / nods;
            hit (g.sound, rate, at, Drum::conga, rng);
            (std::abs (along - std::round (along)) < 0.01 ? g.main : g.between).push_back (at);
        }
        auto s = with (Shifter::Mode::drums, 0.0f, 0.0f);
        s.scatter = 1.0f;
        s.keepsBeat = true;
        Shifter engine;
        const auto out = shift (g.sound, s, 256, [&, tempo = bpm] (Settings&, double t) { engine.setBeat (tempo, t * tempo / 60.0); }, &engine);
        INFO (bpm << " BPM");
        CHECK (stayed (out, g, g.main, rate, engine.getLatencySamples()) == 100);
        CHECK (stayed (out, g, g.between, rate, engine.getLatencySamples()) < 25);
    }
}

TEST_CASE ("Texture moves a whole chord, and every note in it stays a note", "[dsp][peikko][v080]")
{
    const auto in = chord (2.0);
    for (float pitch : { -5.0f, 3.0f, 7.0f })
    {
        INFO ("pitch " << pitch);
        const auto out = part (shift (in, with (Shifter::Mode::texture, pitch, 0.0f)), 0.8, 0.68);
        const auto power = spectrum (out);
        double notes = 0.0, rest = 0.0;
        for (size_t k = 60; k < 4000; ++k)
        {
            const double hz = (double) k * rate / (2.0 * (double) power.size());
            bool belongs = false;
            for (double root : { 261.63, 329.63, 392.0 })
                for (int h = 1; h <= 5; ++h)
                    belongs = belongs || std::abs (12.0 * std::log2 (hz / (root * h * std::exp2 (pitch / 12.0)))) < 0.6;
            (belongs ? notes : rest) += power[k];
        }
        CHECK (10.0 * std::log10 (notes / rest) > 9.0);
        CHECK (loudness (out, rate) == Approx (loudness (part (in, 0.8, 0.68), rate)).margin (1.5));
    }
}

TEST_CASE ("Freeze holds the sound for as long as it is on, and lets go of it", "[dsp][peikko][v080]")
{
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::texture })
        for (float pitch : { 0.0f, 5.0f })
        {
            INFO ("mode " << (int) mode << ", pitch " << pitch);
            auto in = voice (6.0, 200.0);
            in.clear ((int) (1.5 * rate), in.getNumSamples() - (int) (1.5 * rate)); // the singer stops
            const auto out = shift (in, with (mode, pitch, 0.0f), 256, [] (Settings& s, double t) { s.freeze = t > 1.0 && t < 4.5; });
            const double sung = level (in, 0.5, 0.5);
            for (double t = 1.2; t < 4.4; t += 0.5)
            {
                CHECK (level (out, t, 0.3) == Approx (sung).margin (2.5));
                CHECK (semitones (noteOf (part (out, t, 0.3)), 200.0) == Approx (pitch).margin (0.2));
            }
            CHECK (level (out, 4.7, 1.0) < -90.0);
            CHECK (clickDb (out, 0.9, 1.4) < -55.0);
            CHECK (clickDb (out, 4.4, 4.9) < -55.0);
        }
}

TEST_CASE ("What Freeze holds stays as loud as it was while the knobs turn", "[dsp][peikko][v080]")
{
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::texture })
        for (float to : { -12.0f, 12.0f })
        {
            INFO ("mode " << (int) mode << ", Formant and Pitch to " << to);
            auto in = voice (9.0, 147.0);
            in.clear ((int) (1.5 * rate), (int) (4.5 * rate)); // the singer stops, and comes back
            const auto out = shift (in, with (mode, 0.0f, 0.0f), 256, [to] (Settings& s, double t)
            {
                s.freeze = t > 1.0 && t < 6.5;
                s.size = (float) juce::jlimit (0.0, 1.0, (t - 1.5) / 1.5) * to;
                s.pitch = t > 4.5 && t < 6.5 ? to : 0.0f;
            });
            const double sung = (double) loudness (part (in, 0.3, 0.7), rate);
            for (double t : { 1.1, 2.0, 2.5, 3.0, 3.5, 4.0, 5.0, 5.5, 6.0, 7.5, 8.0 })
            {
                INFO ("at " << t << " s");
                CHECK (loudness (part (out, t, 0.45), rate) == Approx (sung).margin (1.5));
            }
            if (to < 0.0f) // an octave up, the voice itself reaches where clicks are looked for
                CHECK (clickDb (out, 0.9, 8.9) < -50.0);
        }
}

TEST_CASE ("Freeze that is switched on in silence waits for a sound", "[dsp][peikko][v080]")
{
    Settings s;
    s.freeze = true; // a project that was saved frozen
    auto song = voice (5.0, 200.0);
    song.clear (0, (int) (1.0 * rate));
    song.clear ((int) (2.0 * rate), song.getNumSamples() - (int) (2.0 * rate));
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::texture, Shifter::Mode::drums })
    {
        INFO ("mode " << (int) mode);
        s.mode = mode;
        Shifter engine;
        const auto out = shift (song, s, 256, {}, &engine);
        CHECK (engine.isFrozen());
        CHECK (level (out, 0.2, 0.7) < -100.0);
        CHECK (level (out, 3.0, 1.9) > level (song, 1.2, 0.7) - 6.0); // a drum roll has gaps
    }
}

TEST_CASE ("Freeze that is on before a pad begins lets it open up first", "[dsp][peikko][v080]")
{
    auto song = chord (4.0);
    song.clear (0, (int) (0.5 * rate));
    song.applyGainRamp ((int) (0.5 * rate), (int) (0.9 * rate), 0.0f, 1.0f);
    auto s = with (Shifter::Mode::texture, 0.0f, 0.0f);
    s.freeze = true;
    CHECK (level (shift (song, s), 3.0, 0.9) > level (song, 2.0, 0.9) - 3.0);
}

TEST_CASE ("Freeze rolls the last drum hit in time", "[dsp][peikko][v080]")
{
    const auto in = drums (5.0, { 0.5, 0.75, 1.0, 1.25, 1.5 });
    Shifter engine;
    const auto out = shift (in, with (Shifter::Mode::drums, 0.0f, 0.0f), 256, [] (Settings& s, double t) { s.freeze = t > 1.6; }, &engine);
    // On and on, as far apart as the last two hits were.
    for (int k = 1; k < 13; ++k)
    {
        INFO ("round " << k);
        const int at = (int) ((1.54 + 0.25 * k) * rate);
        CHECK (out.getMagnitude (0, at - 480, 1440) > 0.35f);
        CHECK (out.getMagnitude (0, at - 2400, 1800) < 0.05f);
    }
    std::array<Shifter::Piece, 100> pieces;
    const int n = engine.readPieces (pieces.data(), (int) pieces.size());
    REQUIRE (n > 10);
    for (int k = n - 8; k < n; ++k)
    {
        CHECK (pieces[(size_t) k].onHit);
        CHECK (pieces[(size_t) k].start - pieces[(size_t) k - 1].start == Approx (0.25).margin (0.004));
    }
}

TEST_CASE ("Spread is wide in stereo and gone in mono", "[dsp][peikko][mono][v080]")
{
    const auto in = voice (2.0, 180.0);
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::texture })
    {
        auto s = with (mode, 0.0f, 0.0f);
        const auto dry = part (shift (in, s), 0.8, 1.0);
        s.spread = 1.0f;
        const auto wide = part (shift (in, s), 0.8, 1.0);
        double cross = 0.0, left = 0.0, right = 0.0;
        Buffer middle (dry);
        for (int i = 0; i < wide.getNumSamples(); ++i)
        {
            const double l = wide.getSample (0, i), r = wide.getSample (1, i);
            cross += l * r;
            left += l * l;
            right += r * r;
            for (int ch = 0; ch < 2; ++ch)
                middle.setSample (ch, i, (float) (0.5 * (l + r)));
        }
        CHECK (cross / std::sqrt (left * right) < 0.6);
        CHECK (rmsDb (wide, 0) == Approx (rmsDb (dry, 0)).margin (1.0));
        // The middle is the sound itself, a little quieter.
        const double down = rmsDb (dry, 0) - rmsDb (middle, 0);
        CHECK (down < 3.0);
        middle.applyGain ((float) std::pow (10.0, down / 20.0));
        for (int ch = 0; ch < 2; ++ch)
            middle.addFrom (ch, 0, dry, ch, 0, dry.getNumSamples(), -1.0f);
        CHECK (rmsDb (middle, 0) < rmsDb (dry, 0) - 30.0);
    }
}

TEST_CASE ("Nearest Note tunes a voice, and One Note keeps it on one", "[dsp][peikko][v080]")
{
    auto sung = [] (Shifter::Melody melody, double hz, float pitch)
    {
        auto s = with (Shifter::Mode::voice, pitch, 0.0f);
        s.melody = melody;
        s.note = 60.0f;
        s.glideMs = 30.0f;
        return noteOf (part (shift (voice (1.4, hz), s), 0.7, 0.5));
    };
    CHECK (semitones (sung (Shifter::Melody::nearest, 226.0, 0.0f), 220.0) == Approx (0.0).margin (0.06)); // 47 cents sharp
    CHECK (semitones (sung (Shifter::Melody::nearest, 227.5, 0.0f), 220.0) == Approx (1.0).margin (0.06)); // 58: the next one up
    CHECK (semitones (sung (Shifter::Melody::nearest, 226.0, 7.0f), 220.0) == Approx (7.0).margin (0.06));
    for (double hz : { 196.0, 226.0, 330.0 })
        CHECK (semitones (sung (Shifter::Melody::one, hz, 0.0f), 261.63) == Approx (0.0).margin (0.06));
}

TEST_CASE ("Peikko's controls jump without a click", "[dsp][peikko][smoothing][v080]")
{
    // A low, dull tone: anything above 9 kHz comes from the change itself.
    Buffer dull (2, (int) (2.0 * rate));
    for (int i = 0; i < dull.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            dull.setSample (ch, i, 0.2f * (float) (std::sin (twoPi * 150.0 * i / rate) + 0.5 * std::sin (twoPi * 300.0 * i / rate) + 0.3 * std::sin (twoPi * 450.0 * i / rate)));
    const std::vector<std::pair<const char*, std::function<void (Settings&)>>> changes {
        { "pitch", [] (Settings& s) { s.pitch = 7.0f; } },      { "pitch down", [] (Settings& s) { s.pitch = -12.0f; } },
        { "formant", [] (Settings& s) { s.size = -8.0f; } },    { "grain", [] (Settings& s) { s.grainMs = 90.0f; } },
        { "scatter", [] (Settings& s) { s.scatter = 0.8f; } },  { "spread", [] (Settings& s) { s.spread = 1.0f; } },
        { "freeze", [] (Settings& s) { s.freeze = true; } },    { "melody", [] (Settings& s) { s.melody = Shifter::Melody::one; } },
        { "mode", [] (Settings& s) { s.mode = s.mode == Shifter::Mode::voice ? Shifter::Mode::texture : Shifter::Mode::voice; } } };
    for (auto mode : { Shifter::Mode::voice, Shifter::Mode::drums, Shifter::Mode::texture })
        for (const auto& [name, change] : changes)
        {
            INFO ("mode " << (int) mode << ", " << name);
            const auto out = shift (dull, with (mode, 0.0f, 0.0f), 256, [&change] (Settings& s, double t)
            {
                if (t >= 1.0 && t < 1.0 + 256.0 / rate)
                    change (s);
            });
            CHECK (clickDb (out, 0.9, 1.9) < -52.0);
        }
}

TEST_CASE ("Mix keeps one loudness when Peikko sings along", "[peikko][v080]")
{
    const auto in = voice (4.0, 196.0);
    const float alone = loudness (part (in, 1.5, 2.4), rate);
    struct Song { const char* control; float value; };
    for (auto [control, value] : { Song { "peikko.pitch", 7.0f }, Song { "peikko.pitch", -5.0f }, Song { "peikko.formant", 5.0f }, Song { "peikko.spread", 80.0f } })
        for (float mix : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
        {
            INFO (control << " at " << value << ", Mix " << mix);
            Rig r (EffectId::peikko);
            r.set (control, value);
            r.set (ParamIDs::mix, mix);
            CHECK (loudness (part (r.run (in), 1.5, 2.4), rate) == Approx (alone).margin (0.8));
        }
}

TEST_CASE ("Amount keeps Peikko's note, and turns down the rest", "[peikko][movement][v080]")
{
    Rig r (EffectId::peikko);
    const auto& e = r.p.getEffectHost().get ((int) EffectId::peikko);
    auto heard = [&] (int control) { float v = 0.0f; e.getMovedValue (control, v); return v; };
    r.set ("peikko.pitch", 7.0f);
    r.set ("peikko.formant", 5.0f);
    r.set ("peikko.spread", 50.0f);
    r.set (ParamIDs::amount, 50.0f);
    r.run (silence (9600));
    CHECK (heard (Peikko::pitch) == Approx (7.0f));
    CHECK (heard (Peikko::formant) == Approx (5.0f)); // the original comes back beside it instead
    CHECK (heard (Peikko::spread) == Approx (30.0f).margin (0.1));
    CHECK (r.p.getMovement().getMixScale() == Approx (0.6f).margin (0.01));
    r.set (ParamIDs::amount, 150.0f);
    r.run (silence (9600));
    CHECK (heard (Peikko::pitch) == Approx (7.0f));
    CHECK (heard (Peikko::formant) == Approx (6.5f).margin (0.05));

    r.set ("peikko.pitch", 0.0f);
    r.set (ParamIDs::amount, 50.0f);
    r.run (silence (9600));
    CHECK (heard (Peikko::formant) == Approx (3.0f).margin (0.05));
    CHECK (r.p.getMovement().getMixScale() == Approx (1.0f));
    r.set ("peikko.freeze", 1.0f);
    r.run (silence (9600));
    CHECK (r.p.getMovement().getMixScale() == Approx (0.6f).margin (0.01));
}

TEST_CASE ("Peikko says what it does, in notes and in words", "[peikko][look][v080]")
{
    CHECK (Peikko::distance (0.0f).isEmpty());
    CHECK (Peikko::distance (7.0f) == "up 7 semitones");
    CHECK (Peikko::distance (-12.0f) == "down an octave");
    CHECK (Peikko::distance (1.0f) == "up a semitone");
    CHECK (Peikko::distance (-0.3f) == "down 30 cents");
    CHECK (Peikko::distance (5.25f) == "up 5.25 semitones");
    CHECK (EffectBase::noteName (60) == "C4");
    CHECK (EffectBase::noteName (57) == "A3");
    for (auto [text, note] : { std::pair { "C4", 60.0f }, { "f#3", 54.0f }, { "Bb2", 46.0f }, { "a", 69.0f }, { "57", 57.0f } })
        CHECK (EffectBase::parse (text, EffectBase::Unit::note, 0.0f) == note);

    Rig r (EffectId::peikko);
    const auto& e = r.p.getEffectHost().get ((int) EffectId::peikko);
    CHECK (e.getStatusText().isEmpty());
    r.set ("peikko.pitch", 7.0f);
    r.set ("peikko.formant", -5.0f);
    r.run (voice (0.6, 220.0));
    CHECK (e.getStatusText() == "Up 7 semitones, sized like a troll");
    CHECK (semitones (e.getNotes().first, 220.0) == Approx (0.0).margin (0.1));
    CHECK (semitones (e.getNotes().second, 220.0) == Approx (7.0).margin (0.1));
    r.set ("peikko.scatter", 40.0f);
    r.run (voice (0.1, 220.0));
    CHECK (e.getStatusText() == "Up 7 semitones, sized like a troll, in loose pieces");
    r.set ("peikko.mode", 1.0f);
    r.run (voice (0.1, 220.0));
    CHECK (e.getStatusText() == "Up 7 semitones, sized like a troll, hits in a new order");
    r.set ("peikko.scatter", 0.0f);
    r.set ("peikko.mode", 2.0f);
    r.run (voice (0.2, 220.0));
    CHECK (e.getNotes() == std::pair { 0.0f, 0.0f }); // a chord has no one note
    r.run (silence (24000));
    r.set ("peikko.freeze", 1.0f);
    r.run (silence (4800));
    CHECK (e.getStatusText() == "Freeze waits for a sound to hold");
    r.run (voice (0.5, 220.0));
    CHECK (e.getStatusText() == "Turned to stone");
}

TEST_CASE ("The Pitch knob turns in whole semitones, one for each notch of the wheel", "[peikko][ui][v080]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    KnobSlider k;
    const juce::AudioProcessorValueTreeState::SliderAttachment attachment (p.getState(), "peikko.pitch", k);
    const juce::MouseEvent event (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &k, &k, {}, {}, {}, 1, false);
    juce::MouseWheelDetails notch { 0.0f, 0.5f, false, false, false };
    for (int n = 1; n <= 7; ++n)
    {
        k.mouseWheelMove (event, notch);
        CHECK (k.getValue() == Approx (n));
    }
    juce::MouseWheelDetails swipe { 0.0f, -0.05f, false, true, false }; // a touchpad sends many small moves
    for (int n = 0; n < 11; ++n)
        k.mouseWheelMove (event, swipe);
    CHECK (k.getValue() < 6.5);
    CHECK (juce::exactlyEqual (k.getValue(), std::round (k.getValue())));
    CHECK (p.getState().getParameter ("peikko.pitch")->getCurrentValueAsText() == "+" + juce::String (juce::roundToInt (k.getValue())) + " st");
}

TEST_CASE ("The menu on top picks the effect it names", "[ui][v080]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    juce::ComboBox* menu = nullptr;
    for (auto* c : editor->getChildComponent (0)->getChildren())
        if (auto* box = dynamic_cast<juce::ComboBox*> (c); box != nullptr && box->getTitle() == "Effect")
            menu = box;
    REQUIRE (menu != nullptr);
    REQUIRE (menu->getNumItems() == numEffects);
    auto* parameter = p.getState().getParameter (ParamIDs::effect);
    for (const auto& info : getAllEffects())
    {
        const auto name = juce::String::fromUTF8 (getFullDisplayName (info.id).c_str());
        INFO (name);
        menu->setSelectedItemIndex ((int) info.id, juce::sendNotificationSync);
        CHECK (p.getSelectedEffect() == info.id);
        menu->setSelectedItemIndex (0, juce::sendNotificationSync);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) info.id)); // as a host or a project does it
        CHECK (menu->getText() == name);
    }
}
