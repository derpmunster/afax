#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>

namespace afax::dsp
{

/** Which key a tune is in, from how long each pitch was held.

    Every key expects some notes more than others (the shares are Albrecht and Shanahan's, counted in 982 pieces of music), and a
    singer is a little off each of them. The key that makes what was sung the likeliest is the one. */
struct KeyGuess
{
    static constexpr int perNote = 4, numPitches = 12 * perNote; // C is 0
    using Pitches = std::array<float, (size_t) numPitches>;      // seconds

    int root = 0;
    bool minor = false;
    float lead = 0.0f; // how much likelier it is than the best key with other notes: 0 is a coin toss, 0.15 is sure

    static KeyGuess from (const Pitches& sung) noexcept
    {
        KeyGuess g;
        std::array<float, 24> fits {};
        for (int key = 0; key < 24; ++key)
            fits[(size_t) key] = fit (sung, key % 12, key >= 12);
        const int best = (int) (std::max_element (fits.begin(), fits.end()) - fits.begin());
        g.root = best % 12;
        g.minor = best >= 12;
        const int sameNotes = g.minor ? (g.root + 3) % 12 : 12 + (g.root + 9) % 12; // A minor and C major tune alike
        g.lead = 100.0f;
        for (int key = 0; key < 24; ++key)
            if (key != best && key != sameNotes)
                g.lead = std::min (g.lead, fits[(size_t) best] - fits[(size_t) key]);
        return g;
    }

    /** How likely these pitches are in a key: the mean of the logarithm. */
    static float fit (const Pitches& sung, int root, bool minor) noexcept
    {
        const auto& likely = chances()[minor ? 1 : 0];
        float sum = 0.0f, all = 1.0e-9f;
        for (int i = 0; i < numPitches; ++i)
        {
            sum += sung[(size_t) i] * likely[(size_t) ((i - perNote * root + numPitches) % numPitches)];
            all += sung[(size_t) i];
        }
        return sum / all;
    }

private:
    static const std::array<Pitches, 2>& chances() noexcept
    {
        static const auto table = []
        {
            constexpr std::array<std::array<float, 12>, 2> shares { { { 0.238f, 0.006f, 0.111f, 0.006f, 0.137f, 0.094f, 0.016f, 0.214f, 0.009f, 0.080f, 0.008f, 0.081f },
                                                                      { 0.220f, 0.006f, 0.104f, 0.123f, 0.019f, 0.103f, 0.012f, 0.214f, 0.062f, 0.022f, 0.061f, 0.052f } } };
            constexpr float wide = 0.25f; // semitones that a singer is off
            std::array<Pitches, 2> t {};
            for (size_t mode = 0; mode < 2; ++mode)
                for (int i = 0; i < numPitches; ++i)
                {
                    float chance = 0.01f; // of anything at all
                    for (int k = 0; k < 12; ++k)
                    {
                        float off = std::abs ((float) i / (float) perNote - (float) k);
                        off = std::min (off, 12.0f - off) / wide;
                        chance += shares[mode][(size_t) k] * std::exp (-0.5f * off * off) / (wide * 2.5066f);
                    }
                    t[mode][(size_t) i] = std::log (chance);
                }
            return t;
        }();
        return table;
    }
};

/** Listens to a tune for its key. Only notes that are held count: on the way from one to the next a voice passes them all.
    The audio thread listens and any thread may ask. */
class KeyFinder
{
public:
    void forget() noexcept
    {
        for (auto& s : sung)
            s.store (0.0f);
        heard.store (0.0f);
        lately.fill (-1.0f);
        wait = 0.0f;
    }

    /** The pitch in MIDI notes over the next `seconds`, or less than 0 if there is none. */
    void listen (float midi, float seconds) noexcept
    {
        wait += seconds;
        if (wait < step)
            return;
        wait -= step;
        std::rotate (lately.begin(), lately.begin() + 1, lately.end());
        lately.back() = midi;
        if (*std::min_element (lately.begin(), lately.end()) < 0.0f || std::abs (lately.back() - lately.front()) > 0.5f)
            return;
        if (heard.load() > longEnough) // what was sung a while ago counts less
        {
            for (auto& s : sung)
                s.store (0.5f * s.load());
            heard.store (0.5f * heard.load());
        }
        auto& s = sung[(size_t) (((int) std::lround ((float) KeyGuess::perNote * lately[lately.size() / 2])) % KeyGuess::numPitches)];
        s.store (s.load() + step);
        heard.store (heard.load() + step);
    }

    /** Seconds of notes that were held. */
    float getSeconds() const noexcept { return heard.load(); }

    KeyGuess::Pitches getPitches() const noexcept
    {
        KeyGuess::Pitches p;
        for (size_t k = 0; k < p.size(); ++k)
            p[k] = sung[k].load();
        return p;
    }

    KeyGuess guess() const noexcept { return KeyGuess::from (getPitches()); }

    /** Enough to go by? The longer it has listened, the less one key has to stand out. */
    static bool isSure (const KeyGuess& g, float seconds) noexcept
    {
        return seconds >= 4.0f && g.lead > (seconds < 8.0f ? 0.15f : seconds < 15.0f ? 0.1f : seconds < 30.0f ? 0.07f : 0.04f);
    }

private:
    static constexpr float step = 0.008f, longEnough = 60.0f;
    std::array<std::atomic<float>, (size_t) KeyGuess::numPitches> sung {};
    std::atomic<float> heard { 0.0f };
    std::array<float, 6> lately { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    float wait = 0.0f;
};

} // namespace afax::dsp
