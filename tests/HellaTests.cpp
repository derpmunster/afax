// Hella: the curves are what the window draws, Low and Low Cut don't cancel, and Drive adds the overtones it should.
#include "TestRig.h"
#include "effects/Hella.h"
#include <catch2/catch_approx.hpp>
#include <functional>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    Buffer sine (double seconds, double hz, float amp, double sr = rate)
    {
        Buffer b (2, (int) (sr * seconds));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    /** The level of one tone in the last half of a second, in dB. */
    double toneDb (const Buffer& b, double hz, double sr = rate)
    {
        const int n = (int) (0.5 * sr), start = b.getNumSamples() - n;
        std::complex<double> sum;
        for (int i = 0; i < n; ++i)
            sum += (double) b.getSample (1, start + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / sr);
        return 20.0 * std::log10 (2.0 * std::abs (sum) / n + 1.0e-10);
    }

    using Settings = std::vector<std::pair<const char*, float>>;

    /** Settings by name; Drive is off unless they say otherwise. */
    struct Stove : Rig
    {
        explicit Stove (const Settings& settings, double sampleRate = rate) : Rig (EffectId::hella, sampleRate)
        {
            set ("hella.drive", 0.0f);
            for (const auto& [name, value] : settings)
                set (juce::String ("hella.") + name, value);
            fx().reset();
        }
        Hella& fx() { return static_cast<Hella&> (p.getEffectHost().get ((int) EffectId::hella)); }
        /** What it does to a quiet tone, in dB. */
        double at (double hz) { return toneDb (run (sine (1.0, hz, 0.01f, sr)), hz, sr) + 40.0; }
    };
} // namespace

TEST_CASE ("Hella with every ring cold changes nothing", "[hella]")
{
    for (float model : { 0.0f, 1.0f })
    {
        Stove r ({ { "model", model } });
        const auto in = noise (rate, 1.0, 0.3f, 4), out = r.run (in);
        float most = 0.0f;
        for (int i = 0; i < in.getNumSamples(); ++i)
            most = std::max (most, std::abs (out.getSample (0, i) - in.getSample (0, i)));
        CHECK (most < 1.0e-6f);
        CHECK (r.fx().getStatusText().isEmpty());
    }
}

TEST_CASE ("Hella does to the sound what the curve in the window says, at every sample rate", "[hella]")
{
    const Settings settings[] { { { "low", 9.0f }, { "lowat", 3.0f }, { "lowcut", 7.0f }, { "mid", -6.0f }, { "midat", 4.0f }, { "high", 8.0f }, { "highat", 5.0f }, { "highcut", 5.0f } },
                                { { "model", 1.0f }, { "low", 8.0f }, { "lowat", 5.0f }, { "mid", 9.0f }, { "midat", 7.0f }, { "high", -7.0f }, { "highpass", 2.0f }, { "width", 20.0f } },
                                { { "low", -10.0f }, { "lowat", 6.0f }, { "high", -8.0f }, { "highat", 3.0f }, { "highcut", 10.0f }, { "highcutat", 0.0f } } };
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (const auto& s : settings)
        {
            Stove r (s, sr);
            for (double hz : { 30.0, 60.0, 150.0, 400.0, 1000.0, 3000.0, 8000.0, 14000.0 })
            {
                INFO (sr << ", " << hz << " Hz");
                CHECK (r.at (hz) == Approx (r.fx().responseAt ((float) hz)).margin (0.15));
            }
        }
}

TEST_CASE ("Hella's bells are as high as the knob says and as wide at 44.1 kHz as at 192", "[hella]")
{
    for (float model : { 0.0f, 1.0f })
        for (float gain : { -12.0f, 6.0f, 16.0f })
        {
            INFO (model << ", " << gain);
            Stove r ({ { "model", model }, { "mid", gain }, { "midat", 9.0f } });
            CHECK (r.at (7200.0) == Approx (gain).margin (0.15));
        }
    for (float width : { 0.0f, 100.0f })
    {
        const Settings s { { "high", 12.0f }, { "highat", 6.0f }, { "width", width } };
        Stove slow (s, 44100.0), fast (s, 192000.0);
        CHECK (slow.at (16000.0) == Approx (12.0).margin (0.15));
        for (double hz : { 2000.0, 6000.0, 11000.0 })
            CHECK (slow.at (hz) == Approx (fast.at (hz)).margin (1.5));
    }
}

TEST_CASE ("Hella Low and Low Cut lift the bottom and dig above it", "[hella]")
{
    // Both knobs a quarter up: a review of the original read off about +3 dB in the lows and -2 dB in a dip whose place
    // goes from about 250 Hz to 2 kHz as the frequency switch goes from 20 to 100 Hz.
    for (auto [ringNumber, from, to] : { std::tuple { 0.0f, 200.0f, 600.0f }, { 4.0f, 1300.0f, 2600.0f } })
    {
        Stove r ({ { "low", 6.0f }, { "lowcut", 3.0f }, { "lowat", ringNumber } });
        constexpr int points = 300;
        const auto db = r.fx().getCurve (Hella::Part::all, 10.0f, 20000.0f, points);
        const auto dip = std::min_element (db.begin(), db.end());
        const float dipHz = 10.0f * std::pow (2000.0f, (float) (dip - db.begin()) / (float) (points - 1));
        CHECK (db.front() == Approx (3.0f).margin (0.5));
        CHECK (*dip == Approx (-2.0f).margin (0.4));
        CHECK (dipHz > from);
        CHECK (dipHz < to);
    }
    // The console's shelf doesn't cancel it either.
    Stove r ({ { "model", 1.0f }, { "low", 9.0f }, { "lowcut", 7.0f } });
    CHECK (r.at (50.0) > 1.0);
    CHECK (r.at (400.0) < -3.0);
}

TEST_CASE ("Hella turns a ring down as well as up", "[hella]")
{
    for (float model : { 0.0f, 1.0f })
    {
        Stove down ({ { "model", model }, { "low", -12.0f }, { "high", -12.0f }, { "highat", 2.0f } });
        CHECK (down.at (25.0) == Approx (-12.0).margin (1.5));
        CHECK (down.at (18000.0) == Approx (-12.0).margin (1.5));
        CHECK (std::abs (down.fx().responseAt (60.0f)) > 8.0f);
    }
}

TEST_CASE ("Hella High-Pass falls by 18 dB an octave", "[hella]")
{
    Stove r ({ { "highpass", 3.0f } });
    CHECK (r.at (160.0) == Approx (-3.0).margin (0.1));
    CHECK (r.at (40.0) == Approx (-36.1).margin (0.3));
    CHECK (r.at (1000.0) == Approx (0.0).margin (0.05));
}

TEST_CASE ("Hella Drive: Tube adds even overtones, Console odd ones and more of them in the lows", "[hella]")
{
    auto overtone = [] (float model, double hz, int number, float amp)
    {
        Stove r ({ { "model", model }, { "drive", 50.0f } });
        const auto out = r.run (sine (1.5, hz, amp));
        return toneDb (out, number * hz) - toneDb (out, hz);
    };
    CHECK (overtone (0.0f, 1000.0, 2, 0.1f) > overtone (0.0f, 1000.0, 3, 0.1f) + 6.0);
    CHECK (overtone (0.0f, 1000.0, 2, 0.1f) > overtone (0.0f, 1000.0, 2, 0.02f) + 10.0); // it rises with the level
    CHECK (overtone (1.0f, 1000.0, 3, 0.25f) > overtone (1.0f, 1000.0, 2, 0.25f) + 6.0);
    CHECK (overtone (1.0f, 50.0, 3, 0.1f) > overtone (1.0f, 1000.0, 3, 0.1f) + 6.0);
}

TEST_CASE ("Hella Drive keeps the loudness and leaves no DC", "[hella]")
{
    for (float model : { 0.0f, 1.0f })
        for (float drive : { 5.0f, 30.0f, 100.0f })
        {
            INFO (model << ", " << drive);
            Stove r ({ { "model", model }, { "drive", drive } });
            const auto in = noise (rate, 2.0, 0.35f, 6), out = r.run (in);
            CHECK (rmsDb (out, 48000) == Approx (rmsDb (in, 48000)).margin (2.0));
            double mean = 0.0;
            for (int i = 48000; i < out.getNumSamples(); ++i)
                mean += out.getSample (0, i);
            CHECK (std::abs (mean / 48000.0) < 0.002);
        }
}

TEST_CASE ("Hella knobs, rings and models don't click", "[hella]")
{
    Stove r ({ { "low", 6.0f }, { "lowcut", 4.0f }, { "mid", 4.0f }, { "high", 5.0f }, { "highcut", 4.0f }, { "drive", 30.0f } });
    const auto in = sine (1.0, 200.0, 0.3f);
    r.run (in);
    auto around = [&] (const std::function<void()>& change)
    {
        Buffer both (2, 2 * in.getNumSamples());
        for (int part = 0; part < 2; ++part)
        {
            if (part == 1)
                change();
            const auto out = r.run (in);
            for (int ch = 0; ch < 2; ++ch)
                both.copyFrom (ch, part * in.getNumSamples(), out, ch, 0, in.getNumSamples());
        }
        return loudestClickDb (both, in.getNumSamples() / 2);
    };
    const double still = around ([] {});
    for (auto [name, low, high] : { std::tuple { "model", 1.0f, 0.0f }, { "low", -16.0f, 16.0f }, { "lowat", 0.0f, 6.0f }, { "lowcut", 0.0f, 16.0f }, { "mid", -16.0f, 16.0f }, { "midat", 0.0f, 9.0f },
                                    { "high", -16.0f, 16.0f }, { "highat", 0.0f, 6.0f }, { "drive", 0.0f, 100.0f }, { "width", 0.0f, 100.0f }, { "highcut", 0.0f, 16.0f },
                                    { "highcutat", 0.0f, 2.0f }, { "highpass", 0.0f, 4.0f }, { "level", -10.0f, 6.0f } })
        for (float v : { low, high, low })
        {
            INFO (name << " to " << v << ", still " << still);
            CHECK (around ([&, id = juce::String ("hella.") + name] { r.set (id, v); }) < std::max (still + 6.0, -60.0));
        }
}

TEST_CASE ("Hella's pot boils only while Drive has something to bend", "[hella]")
{
    Stove r ({ { "drive", 60.0f } });
    CHECK (r.fx().getBoil() < 1.0e-9f);
    r.run (sine (0.5, 300.0, 0.5f));
    CHECK (r.fx().getBoil() > 0.4f);
    r.run (silence (144000));
    CHECK (r.fx().getBoil() < 0.01f);
    Stove off ({});
    off.run (sine (0.5, 300.0, 0.5f));
    CHECK (off.fx().getBoil() < 1.0e-9f);
}
