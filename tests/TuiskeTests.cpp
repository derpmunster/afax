// Tuiske: what is quiet is lifted, what is loud isn't, an S is told from a breath, and hiss stays down.
#include "TestRig.h"
#include "effects/Tuiske.h"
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
            sum += (double) b.getSample (0, start + i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / sr);
        return 20.0 * std::log10 (2.0 * std::abs (sum) / n + 1.0e-10);
    }

    double rmsOf (const Buffer& b, double from, double to)
    {
        double s = 0.0;
        for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
            s += juce::square ((double) b.getSample (0, i));
        return 10.0 * std::log10 (s / ((to - from) * rate) + 1.0e-20);
    }

    /** Noise above 5 kHz: a breath when it is quiet, an S when it is loud. */
    void addHiss (Buffer& b, double from, double to, float amp)
    {
        juce::Random rng (5);
        juce::dsp::IIR::Filter<float> f[2];
        for (auto& x : f)
            x.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 5000.0f);
        for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
        {
            const float v = amp * f[1].processSample (f[0].processSample (rng.nextFloat() * 2.0f - 1.0f));
            for (int ch = 0; ch < 2; ++ch)
                b.addSample (ch, i, v);
        }
    }

    /** Settings by name; everything else is off, and quiet means quiet: no Follow Level. */
    struct Fell : Rig
    {
        explicit Fell (std::initializer_list<std::pair<const char*, float>> settings, double sampleRate = rate) : Rig (EffectId::tuiske, sampleRate)
        {
            for (auto* off : { "air", "presence", "body", "lows", "crush", "guard", "follow" })
                set (juce::String ("tuiske.") + off, 0.0f);
            for (const auto& [name, value] : settings)
                set (juce::String ("tuiske.") + name, value);
            fx().reset();
        }
        Tuiske& fx() { return static_cast<Tuiske&> (p.getEffectHost().get ((int) EffectId::tuiske)); }
    };
} // namespace

TEST_CASE ("Tuiske with everything at zero changes nothing", "[tuiske]")
{
    Fell r ({});
    const auto in = noise (rate, 1.0, 0.3f, 4), out = r.run (in);
    float most = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
        most = std::max (most, std::abs (out.getSample (0, i) - in.getSample (0, i)));
    CHECK (most < 1.0e-6f);
}

TEST_CASE ("Tuiske lifts quiet sounds by what the window says and leaves loud ones", "[tuiske]")
{
    for (auto [knob, hz] : { std::pair { "air", 14000.0 }, { "presence", 6000.0 }, { "body", 700.0 }, { "lows", 50.0 } })
        for (float amount : { 50.0f, 100.0f })
        {
            INFO (knob << " at " << amount);
            Fell r ({ { knob, amount }, { "reach", -20.0f }, { "floor", -100.0f } });
            const double quiet = toneDb (r.run (sine (1.5, hz, 0.001f)), hz) + 60.0;
            CHECK (quiet == Approx (r.fx().liftAt ((float) hz, false)).margin (0.4));
            CHECK (quiet == Approx (r.fx().liftAt ((float) hz, true)).margin (0.8));
            CHECK (quiet > 0.8 * (amount / 100.0f) * (juce::String (knob) == "air" ? 15.0 : 12.0));
            CHECK (toneDb (r.run (sine (1.5, hz, 0.9f)), hz) + 0.915 < 0.3 * quiet);
        }
}

TEST_CASE ("Tuiske takes nothing away anywhere, however much is added", "[tuiske]")
{
    for (double hz = 40.0; hz < 18000.0; hz *= 1.5)
    {
        INFO (hz << " Hz");
        for (auto* knob : { "air", "presence", "body", "lows" })
        {
            Fell r ({ { knob, 100.0f }, { "reach", 0.0f }, { "floor", -100.0f } });
            CHECK (toneDb (r.run (sine (1.0, hz, 0.001f)), hz) + 60.0 > -0.6);
        }
    }
}

TEST_CASE ("Tuiske adds hardly any overtones to a loud sound", "[tuiske]")
{
    Fell r ({ { "air", 100.0f }, { "presence", 100.0f }, { "body", 100.0f } });
    const auto out = r.run (sine (2.0, 220.0, 0.5f));
    for (int h : { 2, 3, 4, 5 })
        CHECK (toneDb (out, 220.0 * h) < toneDb (out, 220.0) - 50.0);
}

TEST_CASE ("Tuiske S Guard holds back an S and not a breath", "[tuiske]")
{
    auto lifted = [] (float loud, float guard)
    {
        Buffer in (2, (int) (3.0 * rate));
        in.clear();
        addHiss (in, 2.0, 2.3, loud);
        Fell r ({ { "air", 80.0f }, { "presence", 40.0f }, { "guard", guard } });
        const auto out = r.run (in);
        return rmsOf (out, 2.05, 2.28) - rmsOf (in, 2.05, 2.28);
    };
    const double breath = lifted (0.012f, 0.0f), s = lifted (0.35f, 0.0f);
    CHECK (breath > 10.0);
    CHECK (s > 1.5);
    CHECK (lifted (0.012f, 100.0f) > breath - 1.5);
    CHECK (lifted (0.35f, 100.0f) < 0.4 * s);
}

TEST_CASE ("Tuiske Hiss Floor leaves the noise of the room where it is", "[tuiske]")
{
    auto lifted = [] (float floor)
    {
        Fell r ({ { "air", 100.0f }, { "presence", 50.0f }, { "floor", floor } });
        const auto in = noise (rate, 1.5, 0.0003f, 9); // -75 dB
        return rmsOf (r.run (in), 1.0, 1.5) - rmsOf (in, 1.0, 1.5);
    };
    CHECK (lifted (-100.0f) > 10.0);
    CHECK (lifted (-50.0f) < 1.0);
}

TEST_CASE ("Tuiske Follow Level does the same to a quiet recording as to a loud one", "[tuiske]")
{
    // Words and breaths, once as they are and once 18 dB lower.
    auto in = sine (6.0, 300.0, 0.2f);
    for (int i = 0; i < in.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            if ((i / 24000) % 2 == 1)
                in.setSample (ch, i, 0.0f);
    for (int k = 0; k < 6; ++k)
        addHiss (in, k + 0.6, k + 0.9, 0.05f);
    auto lower = in;
    lower.applyGain (0.126f);
    for (bool follow : { true, false })
    {
        double lift[2];
        int k = 0;
        for (const auto* sound : { &in, &lower })
        {
            Fell r ({ { "air", 80.0f }, { "presence", 40.0f }, { "crush", 40.0f }, { "follow", follow ? 1.0f : 0.0f } });
            const auto out = r.run (*sound);
            lift[k++] = rmsOf (out, 5.65, 5.9) - rmsOf (*sound, 5.65, 5.9);
        }
        INFO ((follow ? "on: " : "off: ") << lift[0] << " and " << lift[1] << " dB");
        CHECK ((std::abs (lift[0] - lift[1]) < 0.3) == follow);
    }
}

TEST_CASE ("Tuiske Crush brings loud and quiet together", "[tuiske]")
{
    auto spread = [] (float crush)
    {
        Fell r ({ { "crush", crush } });
        auto in = sine (4.0, 500.0, 0.5f);
        in.applyGain (0, 96000, 1.0f);
        in.applyGain (96000, 96000, 0.03f); // 30 dB lower
        const auto out = r.run (in);
        return rmsOf (out, 1.0, 1.9) - rmsOf (out, 3.0, 3.9);
    };
    CHECK (spread (0.0f) == Approx (30.5).margin (0.1));
    CHECK (spread (50.0f) == Approx (18.0).margin (3.0));
    CHECK (spread (100.0f) < 9.0);
}

TEST_CASE ("Tuiske sounds the same at every sample rate and buffer size", "[tuiske]")
{
    double levels[3][3];
    int k = 0;
    for (double sr : { 44100.0, 96000.0, 192000.0 })
    {
        Fell r ({ { "air", 70.0f }, { "presence", 40.0f }, { "body", 40.0f }, { "guard", 60.0f }, { "follow", 1.0f } }, sr);
        int h = 0;
        for (double hz : { 400.0, 4000.0, 12000.0 })
            levels[k][h++] = toneDb (r.run (sine (3.0, hz, 0.05f, sr)), hz, sr);
        ++k;
    }
    for (int h = 0; h < 3; ++h)
        for (int other : { 1, 2 })
            CHECK (levels[0][h] == Approx (levels[other][h]).margin (0.5));
}

TEST_CASE ("Tuiske knobs and switches don't click", "[tuiske]")
{
    Fell r ({ { "air", 50.0f }, { "presence", 30.0f }, { "body", 50.0f }, { "crush", 30.0f }, { "guard", 50.0f }, { "follow", 1.0f } });
    const auto in = sine (1.0, 200.0, 0.3f);
    r.run (in);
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
    const double still = around ([] {});
    for (auto [name, low, high] : { std::tuple { "air", 0.0f, 100.0f }, { "presence", 0.0f, 100.0f }, { "body", 0.0f, 100.0f }, { "crush", 0.0f, 100.0f },
                                    { "guard", 0.0f, 100.0f }, { "reach", -60.0f, 0.0f }, { "follow", 0.0f, 1.0f }, { "floor", -100.0f, -40.0f }, { "airfreq", 5000.0f, 14000.0f },
                                    { "presencefreq", 1500.0f, 5000.0f }, { "lows", 0.0f, 100.0f } })
        for (float v : { low, high, low })
        {
            INFO (name << " to " << v << ", still " << still);
            CHECK (around ([&, id = juce::String ("tuiske.") + name] { r.set (id, v); }) < std::max (still + 6.0, -60.0));
        }
}

TEST_CASE ("Tuiske's window shows wind only while something is lifted", "[tuiske]")
{
    Fell r ({ { "air", 100.0f }, { "presence", 50.0f } });
    CHECK (r.fx().getWind() == Approx (0.0f).margin (1.0e-4));
    r.run (sine (0.5, 9000.0, 0.005f));
    CHECK (r.fx().getWind() > 0.5f);
    const float gone = r.fx().getTravelled();
    CHECK (gone > 0.1f);
    r.run (silence (96000));
    const float then = r.fx().getTravelled();
    r.run (silence (96000));
    CHECK (r.fx().getTravelled() == Approx (then).margin (1.0e-3));
    CHECK (r.fx().getWind() < 0.01f);
}
