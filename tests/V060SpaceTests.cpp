// v0.6.0: Kaivo's and Kaikuu's long, soft and strange spaces.
#include "TestRig.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double sr = 48000.0;

    juce::AudioBuffer<float> tone (double seconds, double burst, double hz, float amp)
    {
        auto b = silence ((int) (seconds * sr));
        for (int i = 0; i < (int) (burst * sr); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    /** A 20 ms noise hit at the start of silence. */
    juce::AudioBuffer<float> hit (double seconds, float amp = 0.5f)
    {
        auto b = silence ((int) (seconds * sr));
        const auto n = noise (sr, 0.02, amp, 5);
        for (int ch = 0; ch < 2; ++ch)
            b.copyFrom (ch, 0, n, ch, 0, n.getNumSamples());
        return b;
    }

    /** Level between two times, in dB. */
    double level (const juce::AudioBuffer<float>& b, double from, double to)
    {
        juce::AudioBuffer<float> part (2, (int) ((to - from) * sr));
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, (int) (from * sr), part.getNumSamples());
        return rmsDb (part, 0);
    }

    /** Level within 6 % of `hz`, from `from` seconds on: 2^16 samples, windowed. */
    double bandDb (const juce::AudioBuffer<float>& b, double from, double hz, double widthRatio = 0.06)
    {
        constexpr int order = 15, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> d ((size_t) size * 2, 0.0f);
        for (int i = 0; i < size; ++i)
            d[(size_t) i] = b.getSample (0, (int) (from * sr) + i) * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size));
        fft.performFrequencyOnlyForwardTransform (d.data());
        double s = 0.0;
        for (int k = 1; k < size / 2; ++k)
            if (std::abs (k * sr / size / hz - 1.0) < widthRatio)
                s += (double) d[(size_t) k] * d[(size_t) k];
        return 10.0 * std::log10 (s + 1.0e-20);
    }

    void wetOnly (Rig& r)
    {
        r.set ("riiverbi.killdry", 1.0f);
        r.set ("riiverbi.level", 100.0f);
        r.set ("riiverbi.predelay", 0.0f);
    }

    /** Time by which half of the energy has arrived, in seconds. */
    double centreTime (const juce::AudioBuffer<float>& b)
    {
        double total = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
            total += (double) b.getSample (0, i) * b.getSample (0, i);
        double sum = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            sum += (double) b.getSample (0, i) * b.getSample (0, i);
            if (sum > 0.5 * total)
                return i / sr;
        }
        return 0.0;
    }

    double loudestSlice (const juce::AudioBuffer<float>& b, double slice)
    {
        double best = -300.0, at = 0.0;
        for (double t = 0.0; t + slice < b.getNumSamples() / sr; t += slice)
            if (const double l = level (b, t, t + slice); l > best)
            {
                best = l;
                at = t;
            }
        return at;
    }
} // namespace

TEST_CASE ("Kaivo Bloom swells instead of hitting, at the same loudness", "[v060][space][riiverbi]")
{
    auto r = std::make_unique<Rig> (EffectId::riiverbi);
    wetOnly (*r);
    const auto in = hit (6.0);
    const auto plain = r->run (in);
    r->set ("riiverbi.bloom", 100.0f);
    r->run (silence (48000 * 4));
    const auto bloomed = r->run (in);
    INFO ("loudest 50 ms at " << loudestSlice (plain, 0.05) << " s, then " << loudestSlice (bloomed, 0.05) << " s; energy "
          << level (plain, 0.0, 6.0) << " and " << level (bloomed, 0.0, 6.0));
    CHECK (loudestSlice (plain, 0.05) < 0.11);
    CHECK (loudestSlice (bloomed, 0.05) > 0.3);
    CHECK (level (bloomed, 0.0, 0.1) < level (plain, 0.0, 0.1) - 15.0);
    CHECK (level (bloomed, 0.0, 6.0) == Approx (level (plain, 0.0, 6.0)).margin (2.5));
}

TEST_CASE ("Kaivo Shimmer sings an octave or a fifth above, and never runs away", "[v060][space][riiverbi]")
{
    const auto in = tone (6.0, 1.0, 440.0, 0.3f);
    for (int pitch = 0; pitch < 3; ++pitch)
    {
        const double ratio = std::array { 2.0, 1.4983, 0.5 }[(size_t) pitch];
        Rig r (EffectId::riiverbi);
        wetOnly (r);
        r.set ("riiverbi.decay", 6.0f);
        const auto plain = r.run (in);
        r.run (silence (48000 * 10));
        r.set ("riiverbi.shimmer", 100.0f);
        r.set ("riiverbi.shimmerpitch", (float) pitch);
        const auto shimmer = r.run (in);
        INFO ("pitch " << pitch << ": voice " << bandDb (shimmer, 1.5, 440.0 * ratio) << ", without " << bandDb (plain, 1.5, 440.0 * ratio)
              << ", note " << bandDb (shimmer, 1.5, 440.0) << "; level " << level (plain, 1.2, 4.0) << " -> " << level (shimmer, 1.2, 4.0));
        CHECK (bandDb (shimmer, 1.5, 440.0 * ratio) > bandDb (plain, 1.5, 440.0 * ratio) + 30.0);
        CHECK (bandDb (shimmer, 1.5, 440.0 * ratio) > bandDb (shimmer, 1.5, 440.0) - 8.0);
        CHECK (level (shimmer, 1.2, 4.0) < level (plain, 1.2, 4.0) + 2.0);
    }

    // The longest tail there is, fed for ten seconds: still under full scale, and it dies away.
    Rig r (EffectId::riiverbi);
    wetOnly (r);
    r.set ("riiverbi.level", 50.0f);
    r.set ("riiverbi.decay", 20.0f);
    r.set ("riiverbi.long", 1.0f);
    r.set ("riiverbi.shimmer", 100.0f);
    r.set ("riiverbi.bloom", 100.0f);
    const auto out = r.run (tone (20.0, 10.0, 330.0, 0.2f));
    INFO (level (out, 9.0, 10.0) << " then " << level (out, 19.0, 20.0));
    CHECK (level (out, 19.0, 20.0) < level (out, 9.0, 10.0) - 3.0);
    CHECK (out.getMagnitude (0, out.getNumSamples()) < 4.0f);
}

TEST_CASE ("Kaivo Long lasts four times as long", "[v060][space][riiverbi]")
{
    auto decayRate = [] (bool on) // dB per second, late in the tail
    {
        Rig r (EffectId::riiverbi);
        wetOnly (r);
        r.set ("riiverbi.decay", 2.0f);
        r.set ("riiverbi.bassmult", 1.0f);
        r.set ("riiverbi.damping", 20000.0f);
        r.set ("riiverbi.long", on ? 1.0f : 0.0f);
        const auto out = r.run (hit (3.0));
        return level (out, 0.5, 1.0) - level (out, 1.5, 2.0);
    };
    CHECK (decayRate (false) == Approx (30.0).margin (4.0));
    CHECK (decayRate (true) == Approx (7.5).margin (2.0));
}

TEST_CASE ("Kaivo Gated and Reverse tails keep their shape for quiet and loud hits", "[v060][space][riiverbi]")
{
    for (float amp : { 0.02f, 0.5f })
    {
        Rig r (EffectId::riiverbi);
        wetOnly (r);
        const auto natural = r.run (hit (3.0, amp));
        r.set ("riiverbi.taillength", 500.0f);
        r.set ("riiverbi.tail", 1.0f);
        r.run (silence (48000 * 6));
        const auto gated = r.run (hit (3.0, amp));
        r.set ("riiverbi.tail", 2.0f);
        r.run (silence (48000 * 3));
        const auto reversed = r.run (hit (3.0, amp));
        INFO ("natural " << level (natural, 0.0, 3.0) << " gated " << level (gated, 0.0, 3.0) << " reverse " << level (reversed, 0.0, 3.0));
        INFO ("gate: " << level (gated, 0.05, 0.25) << " " << level (gated, 0.3, 0.5) << " " << level (gated, 0.7, 0.9));
        INFO ("reverse: " << level (reversed, 0.05, 0.15) << " " << level (reversed, 0.4, 0.5) << " " << level (reversed, 0.7, 0.9));
        CHECK (level (gated, 0.3, 0.5) == Approx (level (gated, 0.05, 0.25)).margin (4.0));
        CHECK (level (gated, 0.7, 0.9) < level (gated, 0.3, 0.5) - 30.0);
        CHECK (level (reversed, 0.4, 0.5) > level (reversed, 0.05, 0.15) + 15.0);
        CHECK (level (reversed, 0.7, 0.9) < level (reversed, 0.4, 0.5) - 30.0);
        CHECK (level (gated, 0.0, 3.0) == Approx (level (natural, 0.0, 3.0)).margin (2.5));
        CHECK (level (reversed, 0.0, 3.0) == Approx (level (natural, 0.0, 3.0)).margin (2.5));
    }
}

TEST_CASE ("Kaivo Echo In repeats in time and rings on in the reverb", "[v060][space][riiverbi]")
{
    Rig r (EffectId::riiverbi); // no host tempo: 120 BPM, so a quarter note is 500 ms
    wetOnly (r);
    r.set ("riiverbi.decay", 0.3f);
    r.set ("riiverbi.echoin", 100.0f);
    r.set ("riiverbi.echonote", 6.0f); // 1/4
    r.set ("riiverbi.echorepeats", 50.0f);
    CHECK (r.p.getState().getParameter ("riiverbi.echonote")->getCurrentValueAsText() == "1/4");
    const auto out = r.run (hit (3.0));
    for (int k = 1; k <= 3; ++k)
    {
        INFO ("repeat " << k << ": " << level (out, 0.5 * k - 0.06, 0.5 * k - 0.01) << " -> " << level (out, 0.5 * k, 0.5 * k + 0.05));
        CHECK (level (out, 0.5 * k, 0.5 * k + 0.05) > level (out, 0.5 * k - 0.06, 0.5 * k - 0.01) + 10.0);
    }
    CHECK (level (out, 1.0, 1.05) == Approx (level (out, 0.5, 0.55) - 6.0).margin (2.5));
}

TEST_CASE ("Kaivo's new controls move without clicks", "[v060][space][smoothing][riiverbi]")
{
    // A low sine only: anything above 4 kHz is a click.
    const auto in = tone (3.0, 3.0, 220.0, 0.3f);
    auto clicks = [&in] (const juce::String& id, float a, float b, std::vector<std::pair<const char*, float>> setup)
    {
        Rig r (EffectId::riiverbi);
        r.set ("riiverbi.level", 100.0f);
        for (auto& [n, v] : setup)
            r.set (juce::String ("riiverbi.") + n, v);
        auto* prm = r.p.getState().getParameter ("riiverbi." + id);
        juce::AudioBuffer<float> out (2, in.getNumSamples()), buf (2, block);
        for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
        {
            prm->setValueNotifyingHost (prm->convertTo0to1 ((pos / block / 60) % 2 == 0 ? a : b));
            for (int ch = 0; ch < 2; ++ch)
                buf.copyFrom (ch, 0, in, ch, pos, block);
            r.p.processBlock (buf, r.midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, block);
        }
        juce::dsp::IIR::Filter<float> f1, f2;
        f1.coefficients = f2.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 4000.0f);
        double sum = 0.0;
        int count = 0;
        for (int i = 0; i < 2 * 48000; ++i)
        {
            const float v = f2.processSample (f1.processSample (out.getSample (0, i)));
            if (i > 9600)
            {
                sum += (double) v * v;
                ++count;
            }
        }
        return 10.0 * std::log10 (sum / count + 1.0e-20);
    };
    CHECK (clicks ("bloom", 0.0f, 100.0f, {}) < -70.0);
    CHECK (clicks ("shimmer", 0.0f, 100.0f, {}) < -65.0); // the climbing voice itself is up here
    CHECK (clicks ("shimmerpitch", 0.0f, 1.0f, { { "shimmer", 60.0f } }) < -60.0);
    CHECK (clicks ("tail", 0.0f, 1.0f, {}) < -65.0);
    CHECK (clicks ("tail", 1.0f, 2.0f, {}) < -65.0);
    CHECK (clicks ("taillength", 100.0f, 900.0f, { { "tail", 1.0f } }) < -65.0);
    CHECK (clicks ("echoin", 0.0f, 100.0f, {}) < -70.0);
    CHECK (clicks ("echonote", 3.0f, 6.0f, { { "echoin", 100.0f } }) < -70.0);
    CHECK (clicks ("long", 0.0f, 1.0f, {}) < -70.0);
}
