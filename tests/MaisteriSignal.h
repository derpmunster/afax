#pragma once
// A deterministic, music-like stereo test signal for Maisteri: a kick every half second,
// a bass line, a chord with some stereo spread and a little hiss on top.
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace afax::test
{
inline juce::AudioBuffer<float> makeMasterTestSignal (double sr, double seconds)
{
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    juce::Random rng (1234);
    const double twoPi = juce::MathConstants<double>::twoPi;
    float hissL = 0.0f, hissR = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double beat = std::fmod (t, 0.5);
        const double kick = 0.55 * std::exp (-beat * 18.0) * std::sin (twoPi * (48.0 + 90.0 * std::exp (-beat * 30.0)) * beat);
        const double bassF = (std::fmod (t, 4.0) < 2.0) ? 55.0 : 49.0;
        const double bass = 0.18 * std::sin (twoPi * bassF * t);
        const double chordL = 0.06 * (std::sin (twoPi * 220.0 * t) + std::sin (twoPi * 277.18 * t) + std::sin (twoPi * 329.63 * t));
        const double chordR = 0.06 * (std::sin (twoPi * 220.6 * t) + std::sin (twoPi * 277.9 * t) + std::sin (twoPi * 330.2 * t));
        const double snareEnv = std::fmod (t + 0.5, 1.0) < 0.5 ? 0.0 : std::exp (-std::fmod (t + 0.5, 1.0) * 0.0);
        juce::ignoreUnused (snareEnv);
        const double sbeat = std::fmod (t + 0.5, 1.0);
        const float snare = (float) (0.25 * std::exp (-sbeat * 25.0)) * (rng.nextFloat() * 2.0f - 1.0f);
        hissL = 0.7f * hissL + 0.3f * (rng.nextFloat() * 2.0f - 1.0f);
        hissR = 0.7f * hissR + 0.3f * (rng.nextFloat() * 2.0f - 1.0f);
        b.setSample (0, i, (float) (kick + bass + chordL) + snare + 0.02f * hissL);
        b.setSample (1, i, (float) (kick + bass + chordR) + snare + 0.02f * hissR);
    }
    return b;
}
} // namespace afax::test
