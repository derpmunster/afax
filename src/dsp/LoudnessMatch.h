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
    /** What stays as it is while the second sound is held and has nothing to do with what the first one does now. */
    enum class Held { nothing, gain, loudness };

    void prepare (double sampleRate, float seconds) noexcept
    {
        sr = (float) sampleRate;
        slow = seconds;
        highs.setup (Svf::Type::highShelf, sampleRate, 1500.0f, 0.707f, 4.0f);
        rumble.setup (Svf::Type::highPass, sampleRate, 60.0f, 0.5f);
        reset();
    }

    void reset() noexcept
    {
        states = {};
        sounds = {};
        product = together = heard = 0.0f;
        gain = 1.0f;
        past.fill (0.0f);
        updates = 0;
        moment = heldPower = stretch = 0.0f;
    }

    /** `n` samples of both sounds: how loud it should be, and how loud it is. */
    void listen (const float* wantedLeft, const float* wantedRight, const float* left, const float* right, int n) noexcept
    {
        const Svf::Wide shelf (highs), cut (rumble);
        auto [a, b, c, d] = states;
        Four sums (sounds[0].sum, product, 0.0f, sounds[1].sum);
        for (int i = 0; i < n; ++i)
        {
            const Four x = cut.process (shelf.process ({ wantedLeft[i], wantedRight[i], left[i], right[i] }, a, b), c, d);
            sums += pairSums (firstHalves (x, x) * x, lastHalves (x, x) * x);
        }
        states = { a, b, c, d };
        float all[4];
        sums.store (all);
        sounds[0].sum = all[0];
        product = all[1];
        sounds[1].sum = all[3];
    }

    /** The second sound is a held moment from here on: the first one between `oldest` and `newest`, counted
        back in updates. */
    void hold (double oldest, double newest) noexcept
    {
        const int last = juce::jlimit (0, (int) past.size() - 1, (int) newest), first = juce::jlimit (last, (int) past.size() - 1, (int) oldest);
        moment = 0.0f;
        for (int k = last; k <= first; ++k)
            moment += past[(updates - 1u - (unsigned) k) & (past.size() - 1)] / (float) (first - last + 1);
        heldPower = moment / (gain * gain); // as if it were right already, until it has been heard for a while
        stretch = (float) (first - last + 1);
    }

    /** After every `n` samples: the gain from here on. With `same` both sounds should be the same, and it goes back to 1. */
    float update (int n, Held held, bool same) noexcept
    {
        const auto part = [this, n] (float seconds) { return 1.0f - std::exp (-(float) n / (seconds * sr)); };
        const float soon = part (0.4f), now = sounds[1].sum / (float) n;
        past[updates++ & (past.size() - 1)] = sounds[0].sum / (float) n;
        if (held == Held::nothing && stretch > 0.0f) // go on from the gain that the held sound ended with
        {
            sounds[1].power = sounds[0].power / (gain * gain);
            stretch = 0.0f;
        }
        for (auto& s : sounds)
        {
            if (held == Held::nothing)
                s.power += part (slow) * (s.sum / (float) n - s.power);
            s.lately += soon * (s.sum / (float) n - s.lately);
            s.sum = 0.0f;
        }
        together += soon * (product / (float) n - together);
        product = 0.0f;
        if (sounds[1].lately > 1.0e-8f)
            heard = std::min (1.0f, heard + soon);

        float wanted = same ? 1.0f : gain, speed = 1.4f; // 12 dB in a second
        if (! same && held == Held::nothing)
            wanted = toMatch (sounds[0].power, sounds[1].power);
        if (! same && held == Held::loudness)
        {
            // It has no dynamics to keep, so this goes faster; but it should hear the whole stretch a few times.
            heldPower += part (std::max (0.15f, 3.0f * stretch * (float) n / sr)) * (now - heldPower);
            wanted = toMatch (moment, heldPower);
            speed = 3.5f;
        }
        const float most = std::exp (speed * (float) n / sr);
        gain = juce::jlimit (gain / most, gain * most, wanted);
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
    struct Sound { float sum = 0.0f, power = 0.0f, lately = 0.0f; };

    /** The gain that makes the second power the first one. */
    float toMatch (float first, float second) const noexcept
    {
        return first > 1.0e-8f && second > 1.0e-8f ? juce::jlimit (0.25f, 4.0f, std::sqrt (first / second)) : gain;
    }

    Svf highs, rumble; // how ears weigh a sound; `states` are those of both sounds, left and right, in each of the two
    std::array<Four, 4> states {};
    std::array<Sound, 2> sounds {};
    std::array<float, 4096> past {}; // how loud the first sound was, update by update
    unsigned updates = 0;
    float moment = 0.0f, heldPower = 0.0f; // how loud the held sound should be, and is
    float stretch = 0.0f;                  // how long the held stretch is, in updates; 0 while nothing is held
    float sr = 48000.0f, slow = 1.0f, gain = 1.0f;
    float product = 0.0f, together = 0.0f, heard = 0.0f;
};

} // namespace afax::dsp
