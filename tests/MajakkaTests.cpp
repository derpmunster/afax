// Majakka: the beam goes round where the window and the song say it is, and nothing clicks on the way.
#include "TestRig.h"
#include "effects/Majakka.h"
#include <catch2/catch_approx.hpp>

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

    /** Loudness of `seconds` around a moment. */
    double levelAt (const Buffer& b, int ch, double moment, double seconds = 0.01, double sr = rate)
    {
        const int n = (int) (seconds * sr), from = juce::jlimit (0, b.getNumSamples() - n, (int) (moment * sr) - n / 2);
        return juce::Decibels::gainToDecibels ((double) b.getRMSLevel (ch, from, n), -160.0);
    }

    struct Rock : Rig
    {
        explicit Rock (std::initializer_list<std::pair<const char*, float>> settings, double sampleRate = rate) : Rig (EffectId::majakka, sampleRate)
        {
            for (const auto& [name, value] : settings)
                set (juce::String ("majakka.") + name, value);
            fx().reset();
        }
        Majakka& fx() { return static_cast<Majakka&> (p.getEffectHost().get ((int) EffectId::majakka)); }
    };

    float furthest (const Buffer& a, const Buffer& b, int from = 0)
    {
        float most = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < a.getNumSamples(); ++i)
                most = std::max (most, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return most;
    }
} // namespace

TEST_CASE ("Majakka without Depth changes nothing, in any style", "[majakka]")
{
    const auto in = noise (rate, 1.0, 0.4f, 4);
    for (int style = 0; style < 4; ++style)
        for (float drive : { 0.0f, 100.0f })
        {
            INFO ("style " << style << ", drive " << drive);
            Rock r ({ { "style", (float) style }, { "depth", 0.0f }, { "drive", drive }, { "shape", 60.0f }, { "width", 70.0f } });
            CHECK (furthest (in, r.run (in)) < 3.0e-6f);
        }
}

TEST_CASE ("Majakka points at you on the beat", "[majakka]")
{
    // A quarter note at 120 is half a second. With an edge, the light comes on at the beat and is on for half the turn.
    for (float style : { 1.0f, 2.0f })
    {
        INFO ("style " << style);
        Rock r ({ { "style", style }, { "depth", 100.0f }, { "shape", 100.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "drive", 0.0f } });
        Song song;
        r.p.setPlayHead (&song);
        const auto in = sine (4.0, 1000.0, 0.25f);
        Buffer out (2, in.getNumSamples()), part (2, block);
        for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
        {
            song.beats = 32.0 + pos / rate * 2.0;
            for (int ch = 0; ch < 2; ++ch)
                part.copyFrom (ch, 0, in, ch, pos, block);
            r.p.processBlock (part, r.midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, part, ch, 0, block);
        }
        for (double beat : { 2.0, 2.5, 3.0 })
        {
            CHECK (levelAt (out, 0, beat - 0.03) < -35.0);
            CHECK (levelAt (out, 0, beat + 0.02) > -16.0);
            CHECK (levelAt (out, 0, beat + 0.15) > -16.0);
            CHECK (levelAt (out, 0, beat + 0.35) < -35.0);
        }
        r.p.setPlayHead (nullptr);
    }
}

TEST_CASE ("Majakka goes as deep as the window shows", "[majakka]")
{
    for (int style = 1; style < 3; ++style)
        for (float depth : { 40.0f, 80.0f })
        {
            Rock r ({ { "style", (float) style }, { "depth", depth }, { "rate", 1.0f }, { "drive", 0.0f } });
            const auto out = r.run (sine (3.0, 1000.0, 0.25f));
            double most = -200.0, least = 200.0;
            for (double t = 1.0; t < 2.9; t += 0.005)
            {
                most = std::max (most, levelAt (out, 0, t));
                least = std::min (least, levelAt (out, 0, t));
            }
            auto beam = r.fx().getBeam();
            float top = 0.0f, bottom = 1.0f;
            for (int k = 0; k < 2000; ++k)
            {
                const float open = beam.at (k * 0.001, 0.001f).through().first();
                if (k > 1000)
                {
                    top = std::max (top, open);
                    bottom = std::min (bottom, open);
                }
            }
            INFO ("style " << style << ", depth " << depth);
            CHECK (top == Approx (1.0f).margin (0.02));
            CHECK (most - least == Approx (-20.0 * std::log10 (bottom)).margin (0.6));
        }
}

TEST_CASE ("Majakka Harmonic lets lows and highs take turns and stays as loud", "[majakka]")
{
    auto swing = [] (double hz)
    {
        Rock r ({ { "depth", 80.0f }, { "rate", 1.0f }, { "notch", 0.0f }, { "drive", 0.0f } });
        const auto out = r.run (sine (3.0, hz, 0.2f));
        return levelAt (out, 0, 2.0, 0.05) - levelAt (out, 0, 2.5, 0.05); // the beam at you, then away
    };
    CHECK (swing (80.0) > 10.0);
    CHECK (swing (8000.0) < -10.0);
    Rock r ({ { "depth", 80.0f }, { "rate", 4.0f }, { "notch", 0.0f }, { "drive", 0.0f } });
    const auto in = noise (rate, 4.0, 0.2f, 7);
    CHECK (std::abs (rmsDb (r.run (in), (int) rate) - rmsDb (in, (int) rate)) < 1.5);
}

TEST_CASE ("Majakka's notch lies where the lows end and moves with the beam", "[majakka]")
{
    // With the beam to the side both halves are equally loud: that is where a full notch is at Split itself.
    Rock r ({ { "depth", 100.0f }, { "rate", 0.5f }, { "notch", 100.0f }, { "split", 700.0f }, { "drive", 0.0f } });
    const auto out = r.run (sine (4.0, 700.0, 0.25f));
    CHECK (levelAt (out, 0, 2.5, 0.02) < levelAt (out, 0, 2.0, 0.02) - 20.0);
}

TEST_CASE ("Majakka Pan loses nothing of a stereo sound and keeps its loudness", "[majakka]")
{
    Rock r ({ { "style", 3.0f }, { "depth", 100.0f }, { "rate", 0.5f } });
    auto in = sine (4.0, 500.0, 0.2f);
    in.copyFrom (1, 0, sine (4.0, 3000.0, 0.2f), 1, 0, in.getNumSamples());
    const auto out = r.run (in);
    CHECK (levelAt (out, 1, 2.0, 0.02) < -40.0); // all of it on the left
    CHECK (levelAt (out, 0, 3.0, 0.02) < -40.0); // and on the right
    const double both = juce::Decibels::gainToDecibels (0.2 / std::sqrt (2.0));
    CHECK (levelAt (out, 0, 2.0, 0.02) == Approx (both).margin (0.5)); // two sounds at 3 dB less each

    Rock mono ({ { "style", 3.0f }, { "depth", 100.0f }, { "rate", 0.5f } });
    const auto turned = mono.run (sine (4.0, 500.0, 0.2f));
    for (double t = 1.0; t < 3.9; t += 0.1)
    {
        const double l = juce::Decibels::decibelsToGain (levelAt (turned, 0, t, 0.02), -200.0), rr = juce::Decibels::decibelsToGain (levelAt (turned, 1, t, 0.02), -200.0);
        CHECK (10.0 * std::log10 ((l * l + rr * rr) / (0.2 * 0.2)) == Approx (0.0).margin (0.3));
    }
}

TEST_CASE ("Majakka Tube gets rough on the way down and lets loud notes through", "[majakka]")
{
    auto dip = [] (float amp, float drive)
    {
        Rock r ({ { "style", 2.0f }, { "depth", 90.0f }, { "rate", 0.5f }, { "drive", drive } });
        const auto out = r.run (sine (4.0, 300.0, amp));
        return levelAt (out, 0, 3.0, 0.02) - levelAt (out, 0, 2.0, 0.02);
    };
    CHECK (dip (0.002f, 100.0f) == Approx (dip (0.002f, 0.0f)).margin (0.5));
    CHECK (dip (0.5f, 100.0f) > dip (0.002f, 100.0f) + 6.0);
    CHECK (dip (0.5f, 0.0f) == Approx (dip (0.002f, 0.0f)).margin (0.1));
}

TEST_CASE ("Majakka Flashes leaves out the turns it says", "[majakka]")
{
    for (auto [flashes, on] : { std::pair { 1, "11101110" }, { 2, "11001100" }, { 3, "10010010" } })
    {
        Rock r ({ { "style", 2.0f }, { "depth", 100.0f }, { "flashes", (float) flashes }, { "rate", 4.0f }, { "drive", 0.0f } });
        const auto out = r.run (sine (4.2, 1000.0, 0.25f));
        for (int k = 0; k < 8; ++k)
        {
            INFO ("flashes " << flashes << ", turn " << k);
            CHECK ((levelAt (out, 0, 2.0 + 0.25 * k) > -25.0) == (on[k] == '1'));
        }
    }
}

TEST_CASE ("Majakka turns faster when you play harder", "[majakka]")
{
    auto speeds = [] (float touch)
    {
        Rock r ({ { "rate", 4.0f }, { "touchspeed", touch } });
        r.run (sine (4.0, 220.0, 0.1f));
        const float usual = r.fx().getHz();
        r.run (sine (0.3, 220.0, 0.4f));
        const float hard = r.fx().getHz();
        r.run (silence ((int) rate));
        return std::array { usual, hard, r.fx().getHz() };
    };
    const auto up = speeds (100.0f), down = speeds (-100.0f), none = speeds (0.0f);
    CHECK (up[0] == Approx (4.0f).margin (0.4));
    CHECK (up[1] > 8.0f);
    CHECK (up[2] < 2.0f);
    CHECK (down[1] < 2.0f);
    CHECK (none[1] == Approx (4.0f));
}

TEST_CASE ("Majakka sounds the same at every sample rate and buffer size", "[majakka]")
{
    for (int style = 0; style < 4; ++style)
    {
        INFO ("style " << style);
        auto curve = [style] (double sr)
        {
            Rock r ({ { "style", (float) style }, { "depth", 90.0f }, { "shape", 50.0f }, { "rate", 5.0f }, { "width", 30.0f } }, sr);
            return r.run (sine (2.0, 300.0, 0.25f, sr));
        };
        const auto a = curve (48000.0), b = curve (96000.0), d = curve (192000.0);
        for (double t = 1.0; t < 1.95; t += 0.013)
        {
            const double here = juce::Decibels::decibelsToGain (levelAt (a, 0, t, 0.02));
            CHECK (juce::Decibels::decibelsToGain (levelAt (b, 0, t, 0.02, 96000.0)) == Approx (here).margin (0.006));
            CHECK (juce::Decibels::decibelsToGain (levelAt (d, 0, t, 0.02, 192000.0)) == Approx (here).margin (0.006));
        }

        const auto in = noise (rate, 1.0, 0.3f, 3);
        Rock whole ({ { "style", (float) style } }), parts ({ { "style", (float) style } });
        const auto expected = whole.run (in);
        Buffer out (2, in.getNumSamples());
        juce::Random dice (1);
        for (int pos = 0; pos < in.getNumSamples();)
        {
            const int n = std::min (1 + dice.nextInt (block), in.getNumSamples() - pos);
            Buffer part (2, n);
            for (int ch = 0; ch < 2; ++ch)
                part.copyFrom (ch, 0, in, ch, pos, n);
            parts.p.processBlock (part, parts.midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, part, ch, 0, n);
            pos += n;
        }
        CHECK (furthest (expected, out) < 1.0e-4f);
    }
}

TEST_CASE ("Majakka never clicks, however hard the shape and whatever is turned", "[majakka]")
{
    // A bass note has nothing above 3 kHz, so what is there is a click.
    auto above = [] (const Buffer& b, int from)
    {
        juce::dsp::IIR::Filter<float> f[2];
        for (auto& x : f)
            x.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 3000.0f);
        float most = 0.0f;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = std::abs (f[1].processSample (f[0].processSample (b.getSample (0, i))));
            if (i >= from)
                most = std::max (most, v);
        }
        return juce::Decibels::gainToDecibels (most, -160.0f);
    };
    for (int style = 0; style < 4; ++style)
    {
        INFO ("style " << style);
        Rock hard ({ { "style", (float) style }, { "depth", 100.0f }, { "shape", 100.0f }, { "lean", 100.0f }, { "rate", 8.0f }, { "drive", 0.0f } });
        CHECK (above (hard.run (sine (2.0, 60.0, 0.5f)), (int) rate / 2) < -52.0f);
    }
    for (auto [name, value] : { std::pair { "style", 1.0f }, { "style", 2.0f }, { "style", 3.0f }, { "depth", 100.0f }, { "shape", 100.0f }, { "lean", 100.0f }, { "flashes", 2.0f },
                                { "sync", 1.0f }, { "start", 180.0f }, { "split", 3000.0f }, { "notch", 0.0f }, { "drive", 0.0f }, { "width", 100.0f }, { "rate", 20.0f } })
    {
        INFO (name << " to " << value);
        Rock r ({ { "rate", 1.0f } });
        r.run (sine (1.0, 60.0, 0.5f)); // whole waves, so that the next one goes on where it ended
        r.set (juce::String ("majakka.") + name, value);
        CHECK (above (r.run (sine (0.5, 60.0, 0.5f)), 30) < -50.0f);
    }
}

TEST_CASE ("Majakka's window shows the gain that is heard", "[majakka]")
{
    for (int style = 0; style < 4; ++style)
    {
        INFO ("style " << style);
        Rock r ({ { "style", (float) style }, { "depth", 90.0f }, { "rate", 0.25f }, { "drive", 0.0f }, { "notch", 0.0f } });
        std::vector<double> ratio;
        for (int k = 0; k < 8; ++k)
        {
            const auto out = r.run (sine (0.45, style == 0 ? 40.0 : 1000.0, 0.25f));
            const double heard = juce::Decibels::decibelsToGain (levelAt (out, 0, 0.44, 0.025), -200.0) / 0.1768, seen = r.fx().getOpening (0);
            if (seen > 0.15)
                ratio.push_back (heard / seen);
        }
        REQUIRE (ratio.size() > 2);
        const auto [least, most] = std::minmax_element (ratio.begin(), ratio.end());
        CHECK (*most / *least < 1.2);
    }
}
