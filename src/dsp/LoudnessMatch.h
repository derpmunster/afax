#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** Compares two sounds the way loudness meters do, over a second or two, and says how much louder
    the second would have to be to match the first. It moves slowly, so playing keeps its dynamics.

    It also knows how much of the first sound is in the second, which tells how loud a mix of both gets. */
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
            s.sum = s.power = s.lately = 0.0f;
        }
        product = together = heard = 0.0f;
        gain = 1.0f;
    }

    /** One sample of both sounds: how loud it should be, and how loud it is. */
    void listen (float wantedLeft, float wantedRight, float left, float right) noexcept
    {
        const auto a = weigh (sounds[0], wantedLeft, wantedRight), b = weigh (sounds[1], left, right);
        product += a[0] * b[0] + a[1] * b[1];
    }

    /** After every `n` samples: the gain from here on. While `hold` is on it stays as it is; with
        `same` both sounds should be the same, and it goes back to 1. */
    float update (int n, bool hold, bool same) noexcept
    {
        const float k = 1.0f - std::exp (-(float) n / (slow * sr)), soon = 1.0f - std::exp (-(float) n / (0.4f * sr));
        for (auto& s : sounds)
        {
            if (! hold)
                s.power += k * (s.sum / (float) n - s.power);
            s.lately += soon * (s.sum / (float) n - s.lately);
            s.sum = 0.0f;
        }
        together += soon * (product / (float) n - together);
        product = 0.0f;
        if (sounds[1].lately > 1.0e-8f)
            heard = std::min (1.0f, heard + soon);
        if (same || (! hold && sounds[0].power > 1.0e-8f && sounds[1].power > 1.0e-8f))
        {
            const float wanted = same ? 1.0f : juce::jlimit (0.25f, 4.0f, std::sqrt (sounds[0].power / sounds[1].power));
            const float most = std::exp (1.4f * (float) n / sr); // 12 dB in a second
            gain = juce::jlimit (gain / most, gain * most, wanted);
        }
        return gain;
    }

    /** How much of the first sound the second has in it, wave for wave: 1 for the same sound, 0 for another
        one. It is `guess` at first and takes less than half a second to find out. */
    float getLikeness (float guess) const noexcept
    {
        const float both = std::sqrt (sounds[0].lately * sounds[1].lately);
        const float found = both > 1.0e-10f ? juce::jlimit (0.0f, 1.0f, together / both) : guess;
        return guess + heard * (found - guess);
    }

private:
    struct Sound
    {
        Svf highs, rumble;
        float sum = 0.0f, power = 0.0f, lately = 0.0f;
    };

    static std::array<float, 2> weigh (Sound& s, float left, float right) noexcept
    {
        const std::array<float, 2> heardAs { s.rumble.process (s.highs.process (left, 0), 0), s.rumble.process (s.highs.process (right, 1), 1) };
        s.sum += heardAs[0] * heardAs[0] + heardAs[1] * heardAs[1];
        return heardAs;
    }

    std::array<Sound, 2> sounds {};
    float sr = 48000.0f, slow = 1.0f, gain = 1.0f;
    float product = 0.0f, together = 0.0f, heard = 0.0f;
};

} // namespace afax::dsp
