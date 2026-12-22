#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** Compares two sounds the way loudness meters do, over a second or two, and says how much louder
    the second would have to be to match the first. It moves slowly, so playing keeps its dynamics. */
class LoudnessMatch
{
public:
    void prepare (double sampleRate, float seconds) noexcept
    {
        sr = (float) sampleRate;
        slow = seconds;
        for (auto& s : sounds)
        {
            s.highs.setup (Svf::Type::highShelf, sampleRate, 1500.0f, 0.707f, 4.0f);
            s.rumble.setup (Svf::Type::highPass, sampleRate, 60.0f, 0.5f);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : sounds)
        {
            s.highs.reset();
            s.rumble.reset();
            s.sum = s.power = 0.0f;
        }
        gain = 1.0f;
    }

    /** One sample of a sound: 0 is how loud it should be, 1 how loud it is. */
    void listen (size_t which, float left, float right) noexcept
    {
        auto& s = sounds[which];
        const float l = s.rumble.process (s.highs.process (left, 0), 0), r = s.rumble.process (s.highs.process (right, 1), 1);
        s.sum += l * l + r * r;
    }

    /** After every `n` samples: the gain from here on. While `hold` is on it stays as it is; with
        `same` both sounds should be the same, and it goes back to 1. */
    float update (int n, bool hold, bool same) noexcept
    {
        const float k = 1.0f - std::exp (-(float) n / (slow * sr));
        for (auto& s : sounds)
        {
            if (! hold)
                s.power += k * (s.sum / (float) n - s.power);
            s.sum = 0.0f;
        }
        if (same || (! hold && sounds[0].power > 1.0e-8f && sounds[1].power > 1.0e-8f))
        {
            const float wanted = same ? 1.0f : juce::jlimit (0.25f, 4.0f, std::sqrt (sounds[0].power / sounds[1].power));
            const float most = std::exp (1.4f * (float) n / sr); // 12 dB in a second
            gain = juce::jlimit (gain / most, gain * most, wanted);
        }
        return gain;
    }

private:
    struct Sound
    {
        Svf highs, rumble;
        float sum = 0.0f, power = 0.0f;
    };
    std::array<Sound, 2> sounds {};
    float sr = 48000.0f, slow = 1.0f, gain = 1.0f;
};

} // namespace afax::dsp
