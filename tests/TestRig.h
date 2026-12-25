#pragma once

// A processor with one effect loaded, plus signals and measurements shared by the tests.
#include "PluginProcessor.h"
#include "dsp/DspCore.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>

namespace afax::test
{
inline constexpr int block = 256;

inline juce::AudioBuffer<float> silence (int samples)
{
    juce::AudioBuffer<float> b (2, samples);
    b.clear(); // juce::AudioBuffer does not zero new memory
    return b;
}

/** The part of a parameter ID before the dot. */
inline juce::String key (EffectId id)
{
    const auto k = getEffectInfo (id).key;
    return juce::String (k.data(), k.size());
}

/** A song position that jumps, stops and changes its tempo. */
struct Song final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (beats);
        p.setIsPlaying (playing);
        return p;
    }
    double bpm = 120.0, beats = 0.0;
    bool playing = true;
};

/** For a longer search than the one that runs with all tests. */
inline int fromEnvironment (const char* name, int otherwise)
{
    const auto v = juce::SystemStats::getEnvironmentVariable (name, {});
    return v.isEmpty() ? otherwise : v.getIntValue();
}

struct Rig
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    juce::MidiBuffer midi;
    double sr;
    bool withKey;

    explicit Rig (EffectId id, double rate = 48000.0, bool key = false) : sr (rate), withKey (key)
    {
        if (withKey)
        {
            auto layout = p.getBusesLayout();
            layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
            REQUIRE (p.setBusesLayout (layout));
            p.setRateAndBufferSizeDetails (sr, block); // as a host does; the song's position needs it
        }
        else
        {
            p.setPlayConfigDetails (2, 2, sr, block);
        }
        p.prepareToPlay (sr, block);
        set (ParamIDs::effect, (float) id);
        set (ParamIDs::gainMatch, 0.0f);
        run (silence ((int) (0.1 * sr)));
        REQUIRE (p.getActiveEffect() == id);
    }

    void set (const juce::String& id, float plain)
    {
        auto* prm = p.getState().getParameter (id);
        INFO ("parameter " << id);
        REQUIRE (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
        p.serviceEffects();
    }

    float get (const juce::String& id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }

    /** Runs `in` (and `key` on the sidechain, when given) and returns the output. */
    juce::AudioBuffer<float> run (const juce::AudioBuffer<float>& in, const juce::AudioBuffer<float>* key = nullptr)
    {
        juce::AudioBuffer<float> out (2, in.getNumSamples());
        out.clear();
        juce::AudioBuffer<float> buf (withKey ? 4 : 2, block);
        for (int pos = 0; pos < in.getNumSamples(); pos += block)
        {
            const int len = std::min (block, in.getNumSamples() - pos);
            juce::AudioBuffer<float> chunk (buf.getArrayOfWritePointers(), buf.getNumChannels(), len);
            chunk.clear();
            for (int ch = 0; ch < 2; ++ch)
                chunk.copyFrom (ch, 0, in, std::min (ch, in.getNumChannels() - 1), pos, len);
            if (withKey && key != nullptr)
                for (int ch = 0; ch < 2; ++ch)
                    chunk.copyFrom (2 + ch, 0, *key, std::min (ch, key->getNumChannels() - 1), pos, len);
            p.processBlock (chunk, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, chunk, ch, 0, len);
            if ((pos / block) % 8 == 0)
                p.serviceEffects();
        }
        return out;
    }
};

inline double rmsDb (const juce::AudioBuffer<float>& b, int start)
{
    double s = 0.0;
    const int len = b.getNumSamples() - start;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = start; i < b.getNumSamples(); ++i)
            s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return 10.0 * std::log10 (s / (b.getNumChannels() * (double) len) + 1.0e-30);
}

/** As loud as people hear it, in LUFS. */
inline float loudness (const juce::AudioBuffer<float>& b, double sr)
{
    dsp::LoudnessMeter m;
    m.prepare (sr);
    m.process (b, b.getNumSamples());
    return m.integrated;
}

inline juce::AudioBuffer<float> noise (double sr, double seconds, float amp, int seed)
{
    juce::Random rng (seed);
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amp * (rng.nextFloat() * 2.0f - 1.0f));
    return b;
}

/** What is left above 6 kHz: clicks, when the input is a low tone. */
inline double loudestClickDb (const juce::AudioBuffer<float>& b, int start, double sr = 48000.0)
{
    const auto hp = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 6000.0f);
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

/** Energy that is not a harmonic of `f`, relative to the harmonics (dB): aliasing. */
inline double aliasDb (const juce::AudioBuffer<float>& out, double sr, double f)
{
    constexpr int order = 14, size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) size * 2, 0.0f);
    const int start = out.getNumSamples() - size;
    for (int i = 0; i < size; ++i)
    {
        const double x = juce::MathConstants<double>::twoPi * i / (size - 1);
        const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
        d[(size_t) i] = (float) (out.getSample (0, start + i) * w);
    }
    fft.performFrequencyOnlyForwardTransform (d.data());
    const double binHz = sr / size;
    double harm = 0.0, other = 0.0;
    for (int k = 4; k < size / 2; ++k)
    {
        const double hz = k * binHz, pw = (double) d[(size_t) k] * d[(size_t) k];
        bool isHarmonic = false;
        for (int h = 1; h * f < sr / 2; ++h)
            isHarmonic = isHarmonic || std::abs (hz - h * f) < 6 * binHz;
        (isHarmonic ? harm : other) += pw;
    }
    return 10.0 * std::log10 (other / (harm + 1.0e-30) + 1.0e-30);
}
} // namespace afax::test
