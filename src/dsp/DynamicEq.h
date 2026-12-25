#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** A row of bell filters whose cuts follow what is playing. Shared by Iikuu's Make Room
    (cuts where the key has its energy) and Tame (cuts where one frequency sticks out).
    Cuts glide in dB and the filters are refreshed every 32 samples, so nothing clicks. */
template <int N>
class CutBank
{
public:
    static constexpr int size = N, updateEvery = 32;

    void prepare (double sampleRate, float lowHz, float highHz, float detectorQ, float cutQ, float attackMs, float releaseMs)
    {
        sr = sampleRate;
        q = cutQ;
        attack = msToCoeff (attackMs, sr / updateEvery);
        release = msToCoeff (releaseMs, sr / updateEvery);
        envelope = msToCoeff (12.0f, sr);
        for (int k = 0; k < N; ++k)
        {
            hz[(size_t) k] = lowHz * std::pow (highHz / lowHz, (float) k / (float) (N - 1));
            usable[(size_t) k] = hz[(size_t) k] < 0.42f * (float) sr;
            for (auto& d : detect)
                d[(size_t) k].setup (Svf::Type::bandPass, sr, hz[(size_t) k], detectorQ);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : detect)
            for (auto& f : d)
                f.reset();
        for (auto& f : bell)
            f.reset();
        power = {};
        cutDb = {};
        for (auto& s : shown)
            s.store (0.0f);
        wait = 0;
    }

    /** Follows the level of each band in one of two signals (0: the track, 1: the key). */
    void listen (int which, float x) noexcept
    {
        for (size_t k = 0; k < (size_t) N; ++k)
            if (usable[k])
            {
                const float y = detect[(size_t) which][k].process (x, 0);
                auto& p = power[(size_t) which][k];
                p = y * y + envelope * (p - y * y);
            }
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n) noexcept { wait = countedDown (wait, n, updateEvery); }

    /** True every 32 samples: time to call set() for each band, then refresh(). */
    bool due() noexcept
    {
        if (--wait > 0)
            return false;
        wait = updateEvery;
        return true;
    }

    float levelDb (int which, int k) const noexcept { return 10.0f * std::log10 (power[(size_t) which][(size_t) k] + 1.0e-12f); }

    /** Asks band `k` for a cut of `db` (0 or more). */
    void set (int k, float db) noexcept
    {
        auto& now = cutDb[(size_t) k];
        const float to = usable[(size_t) k] ? std::max (0.0f, db) : 0.0f;
        now = to + (to > now ? attack : release) * (now - to);
        if (now < 0.005f && to <= 0.0f)
            now = 0.0f;
        shown[(size_t) k].store (now, std::memory_order_relaxed);
        if (now > 0.0f)
            bell[(size_t) k].setup (Svf::Type::bell, sr, hz[(size_t) k], q, -now);
        else
            bell[(size_t) k].reset();
    }

    float process (float x, int ch) noexcept
    {
        for (size_t k = 0; k < (size_t) N; ++k)
            if (cutDb[k] > 0.0f)
                x = bell[k].process (x, ch);
        return x;
    }

    float frequency (int k) const noexcept { return hz[(size_t) k]; }
    bool isUsable (int k) const noexcept { return usable[(size_t) k]; }

    /** The deepest cut right now, and the whole curve at `f`: for the editor, any thread. */
    float deepestDb() const noexcept
    {
        float m = 0.0f;
        for (auto& s : shown)
            m = std::max (m, s.load (std::memory_order_relaxed));
        return m;
    }
    float responseDb (float f) const noexcept
    {
        float db = 0.0f;
        for (int k = 0; k < N; ++k)
            if (const float cut = shown[(size_t) k].load (std::memory_order_relaxed); cut > 0.05f)
            {
                Svf s;
                s.setup (Svf::Type::bell, 48000.0, hz[(size_t) k], q, -cut);
                db += gainToDb (s.magnitude (48000.0, f));
            }
        return db;
    }

private:
    double sr = 44100.0;
    float q = 1.0f, attack = 0.0f, release = 0.0f, envelope = 0.0f;
    int wait = 0;
    std::array<float, (size_t) N> hz {}, cutDb {};
    std::array<bool, (size_t) N> usable {};
    std::array<std::array<Svf, (size_t) N>, 2> detect;
    std::array<std::array<float, (size_t) N>, 2> power {};
    std::array<Svf, (size_t) N> bell;
    std::array<std::atomic<float>, (size_t) N> shown {};
};

} // namespace afax::dsp
