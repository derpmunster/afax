// Takakontti (v1.0.0): the lift, the overtones, even notes, and what it leaves alone.
#include "TestRig.h"
#include "effects/Takakontti.h"
#include <catch2/catch_approx.hpp>
#include <functional>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    Buffer sine (double seconds, double hz, float amp)
    {
        Buffer b (2, (int) (rate * seconds));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
        return b;
    }

    /** The level of one tone in the last second, in dB. */
    double toneDb (const Buffer& b, double hz, int ch = 0, int from = -1)
    {
        const int n = (int) rate, start = from < 0 ? b.getNumSamples() - n : from;
        std::complex<double> sum;
        for (int i = 0; i < n; ++i)
            sum += (double) b.getSample (ch, start + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate);
        return 20.0 * std::log10 (2.0 * std::abs (sum) / n + 1.0e-10);
    }

    struct Boot : Rig
    {
        Boot (float boost, float presence, float frequency, float even = 0.0f, double sampleRate = rate) : Rig (EffectId::takakontti, sampleRate)
        {
            set ("takakontti.boost", boost);
            set ("takakontti.presence", presence);
            set ("takakontti.frequency", frequency);
            set ("takakontti.even", even);
            fx().reset();
        }
        Takakontti& fx() { return static_cast<Takakontti&> (p.getEffectHost().get ((int) EffectId::takakontti)); }
    };
} // namespace

TEST_CASE ("Takakontti with Boost and Presence at zero changes nothing", "[takakontti]")
{
    Boot r (0.0f, 0.0f, 65.0f);
    const auto in = noise (rate, 1.0, 0.3f, 4), out = r.run (in);
    float most = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
        most = std::max (most, std::abs (out.getSample (0, i) - in.getSample (0, i)));
    CHECK (most < 1.0e-6f);
}

TEST_CASE ("Takakontti lifts the lows by what Boost says and leaves the rest", "[takakontti]")
{
    for (float hz : { 40.0f, 80.0f, 160.0f })
        for (float boost : { 6.0f, 15.0f })
        {
            INFO (hz << " Hz, +" << boost << " dB");
            Boot r (boost, 0.0f, hz);
            CHECK (toneDb (r.run (sine (2.0, hz, 0.1f)), hz) == Approx (-20.0 + boost).margin (0.1));
            CHECK (r.fx().getLiftDb() == Approx (boost).margin (0.05));
            for (float other : { 0.5f, 2.0f, 5.0f }) // the window draws what is heard
                CHECK (toneDb (r.run (sine (2.0, other * hz, 0.1f)), other * hz) == Approx (-20.0 + Takakontti::liftAt (other * hz, hz, boost)).margin (0.2));
            CHECK (toneDb (r.run (sine (2.0, 3000.0, 0.1f)), 3000.0) == Approx (-20.0).margin (0.7));
        }
}

TEST_CASE ("Takakontti Presence adds the note's own overtones, as many for quiet notes as for loud ones", "[takakontti]")
{
    for (float amp : { 0.003f, 0.05f, 0.5f })
    {
        INFO ("amplitude " << amp);
        Boot r (0.0f, 100.0f, 60.0f);
        const auto out = r.run (sine (2.0, 55.0, amp));
        const double note = 20.0 * std::log10 (amp);
        CHECK (toneDb (out, 55.0) == Approx (note).margin (1.5));
        CHECK (toneDb (out, 110.0) > note - 10.0);
        CHECK (toneDb (out, 165.0) > note - 6.0);
        CHECK (toneDb (out, 220.0) > note - 10.0);
        CHECK (toneDb (out, 165.0) < note + 3.0);
        CHECK (toneDb (out, 1100.0) < note - 45.0); // bass, not fizz
        CHECK (toneDb (out, 80.0) < note - 60.0);   // and nothing out of tune
        double sum = 0.0;
        for (int i = 48000; i < 96000; ++i)
            sum += out.getSample (0, i);
        CHECK (std::abs (sum / 48000.0) < 0.002 * amp);
    }
}

TEST_CASE ("Takakontti stays out of a voice", "[takakontti]")
{
    Boot r (15.0f, 100.0f, 60.0f, 100.0f);
    for (double hz : { 600.0, 2000.0, 8000.0 })
    {
        const auto out = r.run (sine (2.0, hz, 0.25f));
        CHECK (toneDb (out, hz) == Approx (-12.04 + Takakontti::liftAt ((float) hz, 60.0f, 15.0f)).margin (0.8));
        CHECK (toneDb (out, 2.0 * hz) < -60.0);
    }
}

TEST_CASE ("Takakontti Even Out brings weak and booming notes together", "[takakontti]")
{
    // Two bass notes in turn, one 8 dB weaker, as in a room or on a string that doesn't carry.
    Buffer in (2, (int) (12.0 * rate));
    double phase = 0.0;
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const double t = i / rate, within = std::fmod (t, 1.0);
        const bool weak = ((int) t & 1) != 0;
        phase += juce::MathConstants<double>::twoPi * (weak ? 62.0 : 58.0) / rate;
        const double shape = std::min ({ 1.0, within / 0.01, (1.0 - within) / 0.03 });
        for (int ch = 0; ch < 2; ++ch)
            in.setSample (ch, i, (float) (shape * (weak ? 0.1 : 0.25) * std::sin (phase)));
    }
    auto gap = [] (const Buffer& b)
    {
        auto rms = [&b] (int second)
        {
            double s = 0.0;
            for (int i = (int) ((second + 0.3) * rate); i < (int) ((second + 0.9) * rate); ++i)
                s += juce::square ((double) b.getSample (0, i));
            return 10.0 * std::log10 (s);
        };
        return rms (10) - rms (11);
    };
    CHECK (gap (in) == Approx (8.0).margin (0.2));
    Boot off (4.0f, 0.0f, 60.0f), half (4.0f, 0.0f, 60.0f, 50.0f), full (4.0f, 0.0f, 60.0f, 100.0f);
    CHECK (gap (off.run (in)) == Approx (8.0).margin (0.3));
    CHECK (gap (half.run (in)) == Approx (4.0).margin (1.2));
    CHECK (std::abs (gap (full.run (in))) < 1.5);
}

TEST_CASE ("Takakontti without Original Bass leaves the overtones", "[takakontti]")
{
    Boot r (0.0f, 100.0f, 60.0f);
    r.set ("takakontti.original", 0.0f);
    const auto out = r.run (sine (3.0, 55.0, 0.25f));
    CHECK (toneDb (out, 55.0) < -12.0 - 12.0);
    CHECK (toneDb (out, 165.0) > -12.0 - 6.0);
}

TEST_CASE ("Takakontti Mono Bass brings the lows to the middle and leaves the highs wide", "[takakontti]")
{
    Boot r (0.0f, 0.0f, 60.0f);
    r.set ("takakontti.monobass", 1.0f);
    for (auto [hz, wide] : { std::pair { 30.0, false }, { 1000.0, true } })
    {
        auto in = sine (2.0, hz, 0.25f);
        in.applyGain (1, 0, in.getNumSamples(), -1.0f); // only at the sides
        const auto out = r.run (in);
        CHECK ((toneDb (out, hz) > -13.0) == wide);
        CHECK ((toneDb (out, hz) < -24.0) != wide);
    }
}

TEST_CASE ("Takakontti switches and knobs don't click", "[takakontti]")
{
    Boot r (6.0f, 50.0f, 60.0f, 50.0f);
    const auto in = sine (1.0, 55.0, 0.4f);
    /** The second before the change and the one after it, so that the measuring filter has settled. */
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
    r.run (in);
    const double still = loudestClickDb (r.run (in), 9600);
    for (const char* id : { "takakontti.original", "takakontti.monobass" })
        for (float v : { 0.0f, 1.0f, 0.0f, 1.0f })
        {
            INFO (id << " to " << v);
            CHECK (around ([&] { r.set (id, v); }) < std::max (still + 6.0, -62.0));
        }
    for (float v : { 15.0f, 0.0f, 6.0f })
    {
        INFO ("Boost to " << v);
        CHECK (around ([&] { r.set ("takakontti.boost", v); }) < std::max (still + 6.0, -62.0));
    }
}

TEST_CASE ("Takakontti sounds the same at every sample rate", "[takakontti]")
{
    double levels[2][3];
    int k = 0;
    for (double sr : { 44100.0, 192000.0 })
    {
        Boot r (8.0f, 80.0f, 60.0f, 30.0f, sr);
        Buffer in (2, (int) (2.0 * sr));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < in.getNumSamples(); ++i)
                in.setSample (ch, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 55.0 * i / sr));
        const auto out = r.run (in);
        int h = 0;
        for (double hz : { 55.0, 110.0, 165.0 })
        {
            std::complex<double> sum;
            const int n = (int) sr;
            for (int i = 0; i < n; ++i)
                sum += (double) out.getSample (0, n + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / sr);
            levels[k][h++] = 20.0 * std::log10 (2.0 * std::abs (sum) / n);
        }
        ++k;
    }
    for (int h = 0; h < 3; ++h)
        CHECK (levels[0][h] == Approx (levels[1][h]).margin (0.4));
}
