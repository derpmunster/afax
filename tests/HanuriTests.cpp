// Hanuri: how far the pitch moves, when the echoes come, the climb, the middle of a stereo sound and the loop's limit.
#include "TestRig.h"
#include "effects/Hanuri.h"
#include <catch2/catch_approx.hpp>
#include <complex>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    Buffer tone (double seconds, double hz, float level, double length = 1.0e9, double sr = rate)
    {
        Buffer b (2, (int) (sr * seconds));
        b.clear();
        for (int i = 0; i < std::min (b.getNumSamples(), (int) std::min (1.0e9, length * sr)); ++i)
        {
            const double ends = std::min (1.0, std::min (i / (0.005 * sr), std::max (0.0, length * sr - i) / (0.005 * sr)));
            const float v = level * (float) (ends * std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    }

    /** The strength of one frequency between two moments. */
    double strength (const Buffer& b, int ch, double from, double to, double hz, double sr = rate)
    {
        const int first = (int) (from * sr), n = (int) ((to - from) * sr);
        std::complex<double> sum;
        double weight = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i + 0.5) / n);
            sum += w * (double) b.getSample (ch, first + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / sr);
            weight += w;
        }
        return 2.0 * std::abs (sum) / weight;
    }

    /** The strongest frequency near `hz`, as cents away from it. */
    double centsFrom (const Buffer& b, int ch, double from, double to, double hz, double range, double sr = rate)
    {
        double best = 0.0, at = 0.0;
        auto look = [&] (double middle, double width, double by)
        {
            best = 0.0;
            for (double c = middle - width; c <= middle + width; c += by)
                if (const double s = strength (b, ch, from, to, hz * std::exp2 (c / 1200.0), sr); s > best)
                {
                    best = s;
                    at = c;
                }
        };
        look (0.0, range, 4.0);
        look (at, 4.0, 0.5);
        return at;
    }

    struct Hall : Rig
    {
        explicit Hall (std::initializer_list<std::pair<const char*, float>> values, double atRate = rate) : Rig (EffectId::hanuri, atRate)
        {
            for (auto [name, v] : { std::pair { "age", 0.0f }, std::pair { "level", 100.0f }, std::pair { "killdry", 1.0f }, std::pair { "detune", 0.0f } })
                set (juce::String ("hanuri.") + name, v);
            for (auto [name, v] : values)
                set (juce::String ("hanuri.") + name, v);
            fx().reset();
        }
        Hanuri& fx() { return static_cast<Hanuri&> (p.getEffectHost().get ((int) EffectId::hanuri)); }
    };
} // namespace

TEST_CASE ("Hanuri moves the left voice up and the right one down by Detune", "[hanuri]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (float cents : { 9.0f, 30.0f })
        {
            INFO (sr << " Hz, " << cents << " cents");
            Hall r ({ { "detune", cents } }, sr);
            const auto out = r.run (tone (3.0, 440.0, 0.25f, 1.0e9, sr));
            CHECK (centsFrom (out, 0, 1.0, 3.0, 440.0, 48.0, sr) == Approx (cents).margin (1.0));
            CHECK (centsFrom (out, 1, 1.0, 3.0, 440.0, 48.0, sr) == Approx (-cents).margin (1.0));
            CHECK (r.p.getLatencySamples() == 0);
        }
}

TEST_CASE ("Hanuri moves the pitch by semitones and keeps the loudness", "[hanuri]")
{
    for (float st : { -12.0f, -5.0f, -1.0f, 3.0f, 7.0f, 12.0f })
        for (double hz : { 110.0, 440.0, 1500.0 })
        {
            INFO (st << " semitones, " << hz << " Hz");
            Hall r ({ { "pitch", st } });
            const auto out = r.run (tone (3.0, hz, 0.25f));
            const double wanted = hz * std::exp2 (st / 12.0);
            CHECK (std::abs (centsFrom (out, 0, 1.0, 3.0, wanted, 40.0)) < 2.6);
            CHECK (juce::Decibels::gainToDecibels (strength (out, 0, 1.0, 3.0, wanted) / 0.25) == Approx (0.0).margin (0.7));
        }
}

TEST_CASE ("Hanuri's echoes climb with every round, or stay a step away with Climb off", "[hanuri]")
{
    for (bool climbs : { true, false })
    {
        INFO ("Climb " << (climbs ? "on" : "off"));
        Hall r ({ { "pitch", 2.0f }, { "delay", 500.0f }, { "feedback", 80.0f }, { "climb", climbs ? 1.0f : 0.0f } });
        const auto out = r.run (tone (2.6, 440.0, 0.25f, 0.3));
        for (int echo = 1; echo <= 4; ++echo)
        {
            INFO ("echo " << echo);
            const double at = 0.5 * echo, hz = 440.0 * std::exp2 ((climbs ? 2.0 * echo : 2.0) / 12.0);
            CHECK (std::abs (centsFrom (out, 0, at + 0.03, at + 0.27, hz, 60.0)) < 8.0);
            CHECK (out.getMagnitude (0, (int) ((at + 0.4) * rate), 2000) < 0.004f); // and silent in between
        }
    }
}

TEST_CASE ("Hanuri follows the host's tempo with Sync, and Right Later moves only the right side", "[hanuri]")
{
    Hall r ({ { "sync", 1.0f }, { "note", 6.0f }, { "offset", 40.0f } });
    Buffer in (2, (int) rate);
    in.clear();
    const auto click = tone (0.02, 1000.0, 0.5f, 0.01);
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, click, ch, 0, click.getNumSamples());
    const auto out = r.run (in);
    auto start = [&] (int ch)
    {
        for (int i = 0; i < out.getNumSamples(); ++i)
            if (std::abs (out.getSample (ch, i)) > 0.05f)
                return 1000.0 * i / rate;
        return -1.0;
    };
    const double echo = r.fx().getEchoMs();
    CHECK (echo == Approx (250.0).margin (0.5)); // an eighth at 120 BPM, which the plugin takes without a host's tempo
    CHECK (start (0) == Approx (echo).margin (6.0));
    CHECK (start (1) - start (0) == Approx (40.0).margin (6.0));
}

TEST_CASE ("Hanuri keeps the middle of a stereo sound in the middle", "[hanuri]")
{
    // Both sides of a sound that isn't detuned have to jump together.
    Hall r ({ { "pitch", 4.0f }, { "age", 60.0f } });
    juce::Random random (7);
    Buffer in (2, (int) (2.0 * rate));
    float low = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        low += 0.1f * (random.nextFloat() - 0.5f - low);
        in.setSample (0, i, low);
        in.setSample (1, i, low);
    }
    const auto out = r.run (in);
    float apart = 0.0f;
    for (int i = 0; i < out.getNumSamples(); ++i)
        apart = std::max (apart, std::abs (out.getSample (0, i) - out.getSample (1, i)));
    CHECK (apart < 1.0e-6f);
    CHECK (out.getMagnitude (0, 24000, 48000) > 0.01f);
}

TEST_CASE ("Hanuri's Width at 0 % is mono, and Voices at 0 % is the dry sound", "[hanuri]")
{
    Hall narrow ({ { "detune", 25.0f }, { "width", 0.0f } });
    const auto in = tone (1.0, 330.0, 0.25f);
    const auto mono = narrow.run (in);
    Hall dry ({ { "detune", 25.0f }, { "level", 0.0f }, { "killdry", 0.0f } });
    const auto same = dry.run (in);
    float side = 0.0f, change = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        side = std::max (side, std::abs (mono.getSample (0, i) - mono.getSample (1, i)));
        change = std::max (change, std::abs (same.getSample (0, i) - in.getSample (0, i)));
    }
    CHECK (side < 1.0e-6f);
    CHECK (change < 1.0e-6f);
}

TEST_CASE ("Hanuri's Follow Hits falls back to the played pitch after a hit", "[hanuri]")
{
    Hall r ({ { "pitch", -7.0f }, { "follow", 100.0f } });
    r.run (tone (0.3, 220.0, 0.5f));
    CHECK (r.fx().getCents (0) < -500.0f);
    r.run (tone (1.0, 220.0, 0.0f));
    CHECK (std::abs (r.fx().getCents (0)) < 40.0f);
}

TEST_CASE ("Hanuri's loop may sing at full Feedback but never gets out of hand", "[hanuri]")
{
    for (float pitch : { -1.0f, 0.0f, 1.0f, 12.0f })
        for (float age : { 0.0f, 100.0f })
        {
            INFO ("Pitch " << pitch << ", Age " << age);
            Hall r ({ { "pitch", pitch }, { "age", age }, { "feedback", 110.0f }, { "delay", 15.0f }, { "killdry", 0.0f } });
            float most = 0.0f;
            for (int k = 0; k < 6; ++k)
                most = std::max (most, r.run (tone (1.0, 220.0, 0.7f, 0.5)).getMagnitude (0, (int) rate));
            CHECK (std::isfinite (most));
            CHECK (most < 2.0f);
        }
}

TEST_CASE ("Hanuri's Age takes it from clean to the first box", "[hanuri]")
{
    // What is left beside the tone: next to nothing at 0 %, plenty at 100 %, more with every step.
    double before = -200.0;
    for (float age : { 0.0f, 40.0f, 100.0f })
    {
        INFO ("Age " << age);
        Hall r ({ { "pitch", 3.0f }, { "age", age } });
        const auto out = r.run (tone (3.0, 440.0, 0.25f));
        const double hz = 440.0 * std::exp2 (3.0 / 12.0);
        // In short pieces, because the clock of an old one wanders.
        double whole = 0.0, tonal = 0.0;
        const int n = 2880;
        for (int first = (int) rate; first + n <= out.getNumSamples(); first += n)
        {
            for (int i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i + 0.5) / n), v = w * out.getSample (0, first + i);
                whole += v * v / n;
            }
            const double s = strength (out, 0, first / rate, (first + n) / rate, hz);
            tonal += 0.375 * 0.5 * s * s;
        }
        const double rest = 10.0 * std::log10 (std::max (1.0e-9, 1.0 - tonal / whole));
        INFO ("beside the tone " << rest << " dB");
        CHECK (rest > before + 3.0);
        if (age <= 0.0f)
            CHECK (rest < -45.0);
        else if (age >= 100.0f)
            CHECK (rest > -20.0);
        before = rest;
    }
}

TEST_CASE ("Hanuri plays the same in blocks of any size", "[hanuri]")
{
    juce::Random random (3);
    Buffer in (2, 48000);
    for (int i = 0; i < in.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            in.setSample (ch, i, 0.2f * (float) std::sin (0.031 * i * (1 + ch)) + 0.05f * (random.nextFloat() - 0.5f));
    auto play = [&] (int size)
    {
        Hall r ({ { "detune", 12.0f }, { "pitch", -1.0f }, { "delay", 35.0f }, { "feedback", 60.0f }, { "age", 50.0f }, { "offset", 9.0f } });
        r.run (Buffer (tone (0.5, 100.0, 0.0f))); // the knobs have arrived
        r.fx().reset();
        Buffer out (in);
        juce::MidiBuffer midi;
        for (int start = 0; start < in.getNumSamples(); start += size)
        {
            Buffer part (out.getArrayOfWritePointers(), 2, start, std::min (size, in.getNumSamples() - start));
            r.p.processBlock (part, midi);
        }
        return out;
    };
    const auto a = play (512), b = play (77);
    float most = 0.0f;
    for (int i = 0; i < a.getNumSamples(); ++i)
        most = std::max (most, std::abs (a.getSample (0, i) - b.getSample (0, i)));
    CHECK (most < 1.0e-4f);
}
