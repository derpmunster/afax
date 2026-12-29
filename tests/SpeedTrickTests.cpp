// Murskaaja's 45 to 33 (D135): sampled at the wrong speed and tuned back down.
#include "TestRig.h"
#include <algorithm>
#include <juce_dsp/juce_dsp.h>
#include <set>

using namespace afax;
using namespace afax::test;

namespace
{
    constexpr double faster = 1.35; // 45 against 33 1/3 rpm

    juce::AudioBuffer<float> through (const juce::AudioBuffer<float>& in, double sr, bool trick, float model, float rate, float bits = 16.0f)
    {
        Rig r (EffectId::bittikrassari, sr);
        r.set ("bittikrassari.model", model);
        r.set ("bittikrassari.bits", bits);
        r.set ("bittikrassari.rate", rate);
        r.set ("bittikrassari.trick", trick ? 1.0f : 0.0f);
        r.run (silence ((int) (0.1 * sr)));
        return r.run (in);
    }

    juce::AudioBuffer<float> tone (double hz, double sr, double seconds = 1.5)
    {
        auto b = silence ((int) (seconds * sr));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    struct Heard { double tone = 0.0, rest = 0.0; }; // dB: the tone itself, and everything else from 40 Hz to 16 kHz
    Heard listen (const juce::AudioBuffer<float>& b, double hz, double sr)
    {
        constexpr int order = 15, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> x ((size_t) size * 2, 0.0f);
        std::copy_n (b.getReadPointer (0) + b.getNumSamples() - size, size, x.begin());
        juce::dsp::WindowingFunction<float> ((size_t) size, juce::dsp::WindowingFunction<float>::blackmanHarris).multiplyWithWindowingTable (x.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (x.data(), true);
        double t = 1.0e-12, rest = 1.0e-12;
        for (int k = 1; k < size / 2; ++k)
        {
            const double f = k * sr / size, e = (double) x[(size_t) k] * x[(size_t) k];
            if (std::abs (f - hz) < 40.0)
                t += e;
            else if (f > 40.0 && f < 16000.0)
                rest += e;
        }
        return { 10.0 * std::log10 (t), 10.0 * std::log10 (rest) };
    }
} // namespace

TEST_CASE ("45 to 33 stores fewer samples and plays some of them twice, in time", "[dsp][bittikrassari][speedtrick]")
{
    const double sr = 48000.0;
    auto ramp = silence ((int) sr);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < ramp.getNumSamples(); ++i)
            ramp.setSample (ch, i, -0.8f + 1.6f * (float) i / (float) ramp.getNumSamples());

    for (const bool trick : { false, true })
    {
        const auto out = through (ramp, sr, trick, 0.0f, 12000.0f); // a new value every 4 samples
        int steps = 0, held = 0;
        std::set<int> lengths;
        float furthest = 0.0f;
        for (int i = 100; i < out.getNumSamples(); ++i)
        {
            furthest = std::max (furthest, ramp.getSample (0, i) - out.getSample (0, i));
            ++held;
            if (out.getSample (0, i) == out.getSample (0, i - 1))
                continue;
            if (steps++ > 0)
                lengths.insert (held);
            held = 0;
        }
        INFO ((trick ? "on" : "off") << ": " << steps << " values in a second");
        CHECK (std::abs (steps - 12000.0 / (trick ? faster : 1.0)) < 30.0);
        CHECK (lengths == (trick ? std::set<int> { 4, 8 } : std::set<int> { 4 }));
        CHECK (furthest * sr / 1.6 < 12.0); // never more than three values late, also at the end: the song keeps its tempo
    }
}

TEST_CASE ("45 to 33 is darker and rougher at the same pitch, alike at every sample rate", "[dsp][rates][bittikrassari][speedtrick]")
{
    // The sampler at 26.04 kHz.
    std::vector<double> rough;
    for (const double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const double seconds = sr > 100000.0 ? 1.0 : 1.5;
        const auto in = tone (1000.0, sr, seconds), high = tone (11000.0, sr, seconds);
        const auto off = listen (through (in, sr, false, 1.0f, 26040.0f), 1000.0, sr), on = listen (through (in, sr, true, 1.0f, 26040.0f), 1000.0, sr);
        const auto highOff = listen (through (high, sr, false, 1.0f, 26040.0f), 11000.0, sr), highOn = listen (through (high, sr, true, 1.0f, 26040.0f), 11000.0, sr);
        INFO (sr << " Hz: grit " << off.rest - off.tone << " dB, with the trick " << on.rest - on.tone << " dB; 11 kHz falls by " << highOff.tone - highOn.tone << " dB");
        CHECK (std::abs (on.tone - off.tone) < 0.3);
        CHECK (on.rest - on.tone > off.rest - off.tone + 5.0);
        CHECK (highOff.tone - highOn.tone > 3.0);
        rough.push_back (on.rest - on.tone);
    }
    const auto [least, most] = std::minmax_element (rough.begin(), rough.end());
    INFO ("grit from " << *least << " to " << *most << " dB");
    CHECK (*most - *least < 2.0);
}

TEST_CASE ("45 to 33 starts and stops without an old sound", "[dsp][bittikrassari][speedtrick]")
{
    for (const float model : { 0.0f, 1.0f, 2.0f, 3.0f })
    {
        Rig r (EffectId::bittikrassari);
        r.set ("bittikrassari.model", model);
        r.set ("bittikrassari.glitch", 100.0f);
        r.set ("bittikrassari.trick", 1.0f);
        r.run (tone (220.0, 48000.0, 0.3));
        r.set ("bittikrassari.trick", 0.0f);
        r.run (silence (24000));
        r.set ("bittikrassari.trick", 1.0f);
        const auto out = r.run (silence (24000));
        INFO ("model " << model);
        CHECK (out.getMagnitude (0, out.getNumSamples()) < 1.0e-4f);
    }
}
