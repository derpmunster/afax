// Kaivo's Hall 1978 (D130): how it fades, moves, grains and takes turns with the other spaces.
#include "TestRig.h"
#include "effects/Riiverbi.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double sr = 48000.0;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    juce::AudioBuffer<float> hit (double seconds, double rate = sr)
    {
        auto b = silence ((int) (seconds * rate));
        const auto n = noise (rate, 0.02, 0.5f, 5);
        for (int ch = 0; ch < 2; ++ch)
            b.copyFrom (ch, 0, n, ch, 0, n.getNumSamples());
        return b;
    }
    juce::AudioBuffer<float> tone (double seconds, double burst, double hz, float amp)
    {
        auto b = silence ((int) (seconds * sr));
        const int n = (int) (burst * sr);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) (std::min (1.0, std::min (i, n - i) / (0.05 * sr)) * std::sin (twoPi * hz * i / sr)));
        return b;
    }
    double level (const juce::AudioBuffer<float>& b, double from, double to, double rate = sr)
    {
        juce::AudioBuffer<float> part (2, (int) ((to - from) * rate));
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, (int) (from * rate), part.getNumSamples());
        return rmsDb (part, 0);
    }
    /** What is left of a sound between two frequencies. */
    juce::AudioBuffer<float> band (juce::AudioBuffer<float> b, float low, float high)
    {
        dsp::CutFilter up, down;
        up.setup (true, sr, low, 8);
        down.setup (false, sr, high, 8);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, down.process (up.process (b.getSample (ch, i), ch), ch));
        return b;
    }
    /** Seconds to fall by 60 dB, from two moments in the tail. */
    double fadeTime (const juce::AudioBuffer<float>& b, double from, double to)
    {
        return 60.0 * (to - from) / (level (b, from, from + 0.4) - level (b, to, to + 0.4));
    }
    std::unique_ptr<Rig> hall (float decay = 2.0f)
    {
        auto r = std::make_unique<Rig> (EffectId::riiverbi);
        r->set ("riiverbi.mode", (float) Riiverbi::hall1978);
        r->set ("riiverbi.killdry", 1.0f);
        r->set ("riiverbi.level", 100.0f);
        r->set ("riiverbi.predelay", 0.0f);
        r->set ("riiverbi.decay", decay);
        r->run (silence (24000));
        return r;
    }
    /** The spectrum of the tail of a 700 Hz tone: how much is around the tone, further away, and how wide the tone has become. */
    struct Tail { double toneDb, restDb, widthHz; };
    Tail tailOf (Rig& r)
    {
        const auto out = r.run (tone (5.5, 2.0, 700.0, 0.25f));
        constexpr int order = 16, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> d ((size_t) size * 2, 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const double t = twoPi * i / size;
            d[(size_t) i] = out.getSample (0, (int) (3.0 * sr) + i) * (float) (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2.0 * t) - 0.01168 * std::cos (3.0 * t));
        }
        fft.performFrequencyOnlyForwardTransform (d.data());
        double near700 = 0.0, away = 0.0, sum = 0.0, square = 0.0;
        for (int k = 1; k < size / 2; ++k)
        {
            const double hz = k * sr / size, power = (double) d[(size_t) k] * d[(size_t) k];
            if (std::abs (hz - 700.0) > 100.0)
            {
                away += power;
                continue;
            }
            near700 += power;
            sum += power * hz;
            square += power * hz * hz;
        }
        const double centre = sum / near700;
        return { 10.0 * std::log10 (near700), 10.0 * std::log10 (away + 1.0e-20), std::sqrt (square / near700 - centre * centre) };
    }
} // namespace

TEST_CASE ("Hall 1978 fades as fast as Decay says, and the lows by Bass Decay below Bass Below", "[oldhall][riiverbi]")
{
    for (float decay : { 1.0f, 3.0f, 8.0f })
    {
        auto r = hall (decay);
        const auto out = r->run (hit (std::min (6.0, decay * 0.9 + 0.5)));
        const double to = std::min (4.5, decay * 0.7);
        const double fade = fadeTime (band (out, 600.0f, 1600.0f), 0.2 * decay, to);
        INFO ("asked for " << decay << " s, fades in " << fade);
        CHECK (fade == Approx (decay).epsilon (0.15));
    }
    auto low = [] (float below)
    {
        auto r = hall (2.0f);
        r->set ("riiverbi.bassmult", 2.0f);
        r->set ("riiverbi.bassbelow", below);
        return fadeTime (band (r->run (hit (3.0)), 400.0f, 600.0f), 0.4, 1.8);
    };
    const double narrow = low (100.0f), wide = low (2000.0f);
    INFO ("500 Hz fades in " << narrow << " s with Bass Below at 100 Hz, in " << wide << " s at 2 kHz");
    CHECK (narrow < 2.6);
    CHECK (wide > 3.2);
}

TEST_CASE ("Hall 1978 keeps its highs longer than Hall", "[oldhall][riiverbi]")
{
    auto highs = [] (float mode)
    {
        auto r = hall (6.0f);
        r->set ("riiverbi.mode", mode);
        r->run (silence (48000));
        return fadeTime (band (r->run (hit (3.0)), 3000.0f, 6000.0f), 0.5, 2.0);
    };
    const double modern = highs (1.0f), old = highs (5.0f);
    INFO (modern << " s and " << old << " s");
    CHECK (old > 1.3 * modern);
}

TEST_CASE ("Hall 1978: Modulation widens every note, and Grain adds a halo that follows it", "[oldhall][riiverbi]")
{
    auto r = hall (6.0f);
    r->set ("riiverbi.grain", 0.0f);
    r->set ("riiverbi.moddepth", 0.0f);
    r->run (silence (96000));
    const auto still = tailOf (*r);
    r->set ("riiverbi.moddepth", 60.0f);
    r->run (silence (48000 * 12));
    const auto clean = tailOf (*r);
    r->set ("riiverbi.grain", 50.0f);
    r->run (silence (48000 * 12));
    const auto half = tailOf (*r);
    r->set ("riiverbi.grain", 100.0f);
    r->run (silence (48000 * 12));
    const auto full = tailOf (*r);
    INFO ("width " << still.widthHz << " -> " << clean.widthHz << " Hz; halo " << clean.restDb - clean.toneDb << ", " << half.restDb - half.toneDb << ", " << full.restDb - full.toneDb << " dB");
    CHECK (clean.widthHz > 2.0 * still.widthHz);
    CHECK (clean.restDb < clean.toneDb - 42.0);
    CHECK (half.restDb > clean.restDb + 5.0);
    CHECK (half.restDb < half.toneDb - 25.0);
    CHECK (full.restDb > half.restDb + 5.0);

    // It is made of the sound: without one there is nothing at all.
    r->run (silence (48000 * 30));
    const auto quiet = r->run (silence (48000));
    CHECK (quiet.getMagnitude (0, quiet.getNumSamples()) < 1.0e-6f);
}

TEST_CASE ("Hall 1978 holds with Freeze, and nothing makes it run away", "[oldhall][riiverbi]")
{
    auto r = hall (10.0f);
    r->run (noise (sr, 1.0, 0.2f, 3));
    r->set ("riiverbi.freeze", 1.0f);
    r->run (silence (48000));
    const auto held = r->run (silence (48000 * 30));
    INFO ("held " << level (held, 0.0, 1.0) << " -> " << level (held, 29.0, 30.0));
    CHECK (level (held, 29.0, 30.0) == Approx (level (held, 0.0, 1.0)).margin (3.0));

    auto w = hall (20.0f);
    for (auto [name, value] : { std::pair { "long", 1.0f }, { "moddepth", 100.0f }, { "grain", 100.0f }, { "diffusion", 100.0f }, { "size", 0.0f }, { "damping", 20000.0f }, { "shimmer", 100.0f }, { "bassmult", 2.0f } })
        w->set (juce::String ("riiverbi.") + name, value);
    const auto fed = w->run (noise (sr, 20.0, 0.5f, 4)), after = w->run (silence (48000 * 20));
    INFO ("fed " << level (fed, 9.0, 10.0) << " and " << level (fed, 19.0, 20.0) << ", then " << level (after, 19.0, 20.0));
    CHECK (level (fed, 19.0, 20.0) < level (fed, 9.0, 10.0) + 2.0);
    CHECK (level (after, 19.0, 20.0) < level (fed, 19.0, 20.0) - 6.0);
}

TEST_CASE ("Hall 1978 is as loud as Hall, wide, and no quieter than the others in mono", "[oldhall][riiverbi]")
{
    auto r = hall (2.2f);
    const auto in = noise (sr, 4.0, 0.2f, 6);
    const auto old = r->run (in);
    r->set ("riiverbi.mode", 1.0f);
    r->run (silence (48000 * 4));
    const auto modern = r->run (in);
    INFO (level (old, 1.0, 4.0) << " and " << level (modern, 1.0, 4.0));
    CHECK (level (old, 1.0, 4.0) == Approx (level (modern, 1.0, 4.0)).margin (3.0));

    double left = 0.0, right = 0.0, both = 0.0;
    for (int i = 48000; i < old.getNumSamples(); ++i)
    {
        const double a = old.getSample (0, i), b = old.getSample (1, i);
        left += a * a;
        right += b * b;
        both += a * b;
    }
    CHECK (std::abs (both / std::sqrt (left * right)) < 0.4);
}

TEST_CASE ("Hall 1978 and the other spaces take over from each other without a click", "[oldhall][riiverbi]")
{
    auto r = hall (4.0f);
    const auto in = tone (1.0, 1.0, 220.0, 0.25f);
    /** The largest bend from one sample to the next: a click has one far above that of the tone. */
    auto bend = [] (const juce::AudioBuffer<float>& b)
    {
        float most = 0.0f;
        for (int i = 2; i < b.getNumSamples(); ++i)
            most = std::max (most, std::abs (b.getSample (0, i) - 2.0f * b.getSample (0, i - 1) + b.getSample (0, i - 2)));
        return most;
    };
    r->set ("riiverbi.grain", 0.0f);
    r->run (in);
    const float usual = bend (r->run (in));
    for (float mode : { 1.0f, 5.0f, 0.0f, 5.0f, 4.0f, 5.0f })
    {
        r->set ("riiverbi.mode", mode);
        const float now = bend (r->run (in));
        INFO ("to " << mode << ": " << now << " against " << usual);
        CHECK (now < 4.0f * usual + 0.0005f);
    }
    for (auto [name, value] : { std::pair { "size", 90.0f }, { "size", 10.0f }, { "moddepth", 100.0f }, { "moddepth", 0.0f }, { "bassbelow", 1500.0f }, { "diffusion", 20.0f }, { "grain", 100.0f }, { "grain", 0.0f } })
    {
        r->set (juce::String ("riiverbi.") + name, value);
        const float now = bend (r->run (in));
        INFO (name << " " << value << ": " << now << " against " << usual);
        CHECK (now < (juce::String (name) == "grain" ? 0.003f : 4.0f * usual + 0.0005f)); // all the grain is rough by itself
    }
}

TEST_CASE ("Old automation of Kaivo's Space stays where it was, and Grain shows only where it works", "[oldhall][riiverbi]")
{
    Rig r (EffectId::riiverbi);
    auto* space = dynamic_cast<juce::AudioParameterChoice*> (r.p.getState().getParameter ("riiverbi.mode"));
    REQUIRE (space != nullptr);
    CHECK (space->choices[Riiverbi::hall1978] == "Hall 1978");
    for (int k = 0; k < 5; ++k)
        CHECK (juce::roundToInt (space->convertFrom0to1 ((float) k / 4.0f)) == k);
    auto& effect = r.p.getEffectHost().get ((int) EffectId::riiverbi);
    CHECK_FALSE (effect.usesControl (Riiverbi::oldGrain));
    CHECK (effect.usesControl (Riiverbi::bassBelow));
    r.set ("riiverbi.mode", 5.0f);
    CHECK (effect.usesControl (Riiverbi::oldGrain));
}
