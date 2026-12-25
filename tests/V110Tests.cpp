// What changes after v1.0.0, apart from the sound at other sample rates (EveryRateTests.cpp).
#include "TestRig.h"
#include <catch2/catch_test_macros.hpp>

using namespace afax;
using namespace afax::test;

TEST_CASE ("Suodatin's Auto Gain goes by the ear, not by the power of a kick", "[v110][suodatin]")
{
    // A big kick twice a second, and quiet hats between.
    constexpr double sr = 48000.0;
    juce::Random random (3);
    juce::AudioBuffer<float> loop (2, (int) (12.0 * sr));
    double phase = 0.0;
    for (int i = 0; i < loop.getNumSamples(); ++i)
    {
        const double t = std::fmod (i / sr, 0.5), h = std::fmod (i / sr, 0.125);
        phase = t < 1.0 / sr ? 0.0 : phase + 2.0 * juce::MathConstants<double>::pi * (45.0 + 60.0 * std::exp (-t / 0.02)) / sr;
        const float kick = 0.7f * (float) (std::exp (-t / 0.15) * std::sin (phase)), hat = 0.2f * (float) std::exp (-h / 0.015) * (random.nextFloat() * 2.0f - 1.0f);
        for (int ch = 0; ch < 2; ++ch)
            loop.setSample (ch, i, kick + hat);
    }

    using Sound = Effect::Sound;
    struct Change { float ear; double power; };
    auto change = [&] (int type, float cutoff, Sound sound) // in the last six seconds
    {
        Rig r (EffectId::suodatin, sr);
        r.p.getEffectHost().get ((int) EffectId::suodatin).setSound (sound);
        r.set ("suodatin.type", (float) type);
        r.set ("suodatin.cutoff", cutoff);
        const auto out = r.run (loop);
        const int from = loop.getNumSamples() / 2, length = loop.getNumSamples() - from;
        auto last = [&] (const juce::AudioBuffer<float>& b)
        {
            juce::AudioBuffer<float> part (2, length);
            for (int ch = 0; ch < 2; ++ch)
                part.copyFrom (ch, 0, b, ch, from, length);
            return part;
        };
        return Change { loudness (last (out), sr) - loudness (last (loop), sr), rmsDb (out, from) - rmsDb (loop, from) };
    };
    constexpr int bandPass = 9, highPass = 11, lowPass = 4;
    for (auto [type, cutoff] : { std::pair { bandPass, 3000.0f }, { highPass, 2000.0f }, { lowPass, 200.0f } })
    {
        const auto now = change (type, cutoff, Sound::latest), then = change (type, cutoff, Sound::v1);
        INFO ("type " << type << ": " << now.ear << " LU and " << now.power << " dB, in v1.0.0 " << then.ear << " LU and " << then.power << " dB");
        CHECK (now.ear < 0.5f);
        CHECK (now.power < 0.5);
        CHECK (now.ear > -3.5f);
        if (type == highPass)
            CHECK (then.ear > 5.0f);
        if (type == lowPass) // has nothing but power, and stays as it was
            CHECK (std::abs (now.ear - then.ear) < 0.01f);
    }
}
