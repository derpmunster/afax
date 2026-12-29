#pragma once

// Shared dynamics engines: compressor gain computer/smoother and lookahead limiter.
// Used by PaineKompura, MultiKompro, Shhh!, Nakkimuki, Kuri-Kalle and Maisteri.

#include "DspCore.h"
#include <atomic>
#include <utility>

namespace afax::dsp
{

//==============================================================================
/** Stereo compressor core. Feed it detector samples, get per-channel gains back. */
class Compressor
{
public:
    enum class Character { clean, opto, fet, vca, variMu };

    struct Settings
    {
        float threshold = -18.0f; // dB
        float ratio = 4.0f;
        float knee = 6.0f;        // dB
        float attackMs = 10.0f;
        float releaseMs = 120.0f;
        float rmsBlend = 0.0f;    // 0 = peak, 1 = RMS
        float link = 1.0f;        // 0 = independent, 1 = fully linked
        bool autoRelease = false;
        Character character = Character::clean;
    };

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        rmsCoeff = msToCoeff (10.0f, sr);
        reset();
    }

    void reset() noexcept { rms = fast = slow = grDb = 0.0f; }

    /** Call once per block (computes coefficients). */
    void setSettings (const Settings& s) noexcept
    {
        set = s;
        float att = s.attackMs, rel = s.releaseMs;
        switch (s.character)
        {
            case Character::opto:   att = std::max (att, 5.0f); set.knee = std::max (s.knee, 8.0f); set.rmsBlend = std::max (s.rmsBlend, 0.7f); break;
            case Character::fet:    att *= 0.3f; rel *= 0.7f; break;
            case Character::vca:    set.rmsBlend = std::max (s.rmsBlend, 0.5f); break;
            case Character::variMu: att = std::max (att * 2.0f, 15.0f); rel *= 1.5f; set.knee = std::max (s.knee, 12.0f); break;
            case Character::clean:  break;
        }
        attC = msToCoeff (std::max (att, 0.02f), sr);
        relC = msToCoeff (std::max (rel, 1.0f), sr);
        slowAttC = msToCoeff (std::max (att, 0.02f) * 6.0f, sr);
        slowRelC = msToCoeff (std::max (rel, 1.0f) * 4.0f, sr);
        fastRelC = msToCoeff (std::max (rel, 1.0f) * 0.35f, sr);
    }

    /** The gain for left and right, from what the detector hears on each side: the same twice for a mono sound. */
    Four process (Four detector) noexcept
    {
        const Four power = detector * detector;
        rms = power + rmsCoeff * (rms - power);
        const Four level = (1.0f - set.rmsBlend) * abs (detector) + set.rmsBlend * sqrt (rms) * 1.414f;
        const Four target = targetFor (gainToDb (set.link * max (level, swapped (level)) + (1.0f - set.link) * level));
        Four rc = set.autoRelease ? fastRelC : relC;
        if (set.character == Character::opto) // deeper reduction releases slower
            rc = powerOf (rc, 1.0f / (1.0f + fast / 6.0f));
        fast = target + choose (target > fast, attC, rc) * (fast - target);

        Four gr = fast;
        if (set.autoRelease)
        {
            slow = target + choose (target > slow, slowAttC, slowRelC) * (slow - target);
            gr = max (fast, slow);
        }
        grDb = max (grDb, gr);
        return dbToGain (-gr);
    }

    /** The same for a run. While both sides are fully linked, one gain does for both, and four samples
        go through the curves at once. */
    void process (const Run& detector, Run& gains, int n) noexcept
    {
        int i = 0;
        if (set.link >= 1.0f && bothAlike (fast) && bothAlike (slow))
        {
            float quick = fast.first(), late = slow.first();
            for (; i + 3 < n; i += 4)
            {
                std::array<Four, 4> power;
                for (size_t k = 0; k < 4; ++k)
                {
                    const Four now = detector[(size_t) i + k] * detector[(size_t) i + k];
                    rms = now + rmsCoeff * (rms - now);
                    power[k] = rms;
                }
                const auto level = [&] (size_t k)
                {
                    const Four peak = abs (firstHalves (detector[(size_t) i + k], detector[(size_t) i + k + 1]));
                    return (1.0f - set.rmsBlend) * peak + set.rmsBlend * sqrt (firstHalves (power[k], power[k + 1])) * 1.414f;
                };
                float target[4], reduction[4], gain[4];
                targetFor (gainToDb (pairPeaks (level (0), level (2)))).store (target);
                for (int k = 0; k < 4; ++k)
                {
                    const float to = target[k];
                    float rel = set.autoRelease ? fastRelC : relC;
                    if (set.character == Character::opto && to < quick)
                        rel = powerOf (rel, 1.0f / (1.0f + quick / 6.0f)).first();
                    quick = to + (to > quick ? attC : rel) * (quick - to);
                    if (set.autoRelease)
                        late = to + (to > late ? slowAttC : slowRelC) * (late - to);
                    reduction[k] = set.autoRelease ? std::max (quick, late) : quick;
                }
                const Four gr = Four::load (reduction);
                grDb = max (grDb, largest (gr));
                dbToGain (-gr).store (gain);
                for (int k = 0; k < 4; ++k)
                    gains[(size_t) (i + k)] = gain[k];
            }
            fast = quick;
            slow = late;
        }
        for (; i < n; ++i)
            gains[(size_t) i] = process (detector[(size_t) i]);
    }

    /** Peak gain reduction since the last call (dB, positive). */
    float takeGainReduction() noexcept
    {
        const float g = louder (grDb);
        grDb = 0.0f;
        return g;
    }

    /** The reduction right now, in dB, and how to go on from that of another compressor. */
    Four getReduction() const noexcept { return set.autoRelease ? max (fast, slow) : fast; }
    void startFrom (Four reductionDb) noexcept
    {
        reset();
        fast = slow = reductionDb;
    }

    /** The gain is back where it is without a sound, to -140 dB. */
    bool hasLetGo() const noexcept { return largest (set.autoRelease ? max (fast, slow) : fast) < 1.0e-6f; }

    /** Rough makeup gain that brings typical material back to its input level. */
    static float autoMakeupDb (const Settings& s) noexcept
    {
        return -0.5f * compressorGainDb (-6.0f, s.threshold, s.ratio, s.knee);
    }

private:
    static bool bothAlike (Four x) noexcept { return juce::exactlyEqual (x.first(), swapped (x).first()); }

    /** The reduction that a level asks for, in dB: 0 or more. */
    Four targetFor (Four db) const noexcept
    {
        Four ratio = set.ratio;
        if (set.character == Character::variMu)
            ratio = 1.0f + (set.ratio - 1.0f) * min (max ((db - set.threshold) / 12.0f + 0.3f, 0.3f), 1.0f);
        return -compressorGainDb (db, set.threshold, ratio, set.knee);
    }

    Settings set;
    double sr = 44100.0;
    float rmsCoeff = 0, attC = 0, relC = 0, slowAttC = 0, slowRelC = 0, fastRelC = 0;
    Four rms, fast, slow, grDb;
};

//==============================================================================
/** More or less attack on each hit, whatever its level: compares a quick envelope with a
    slower copy of itself, so steady sound gives no difference and isn't touched. */
class Punch
{
public:
    void prepare (double sampleRate) noexcept
    {
        fastAtt = msToCoeff (0.2f, sampleRate);
        fall = msToCoeff (70.0f, sampleRate);
        slowAtt = msToCoeff (35.0f, sampleRate);
        glide = msToCoeff (0.25f, sampleRate);
        reset();
    }
    void reset() noexcept { fast = slow = floorLevel; gainDb = 0.0f; }

    /** `level`: the louder channel, rectified. `amount`: -1 (softer hits) to 1 (harder). */
    float process (float level, float amount) noexcept
    {
        const float x = level + floorLevel; // so that hiss has no hits
        fast = x + (x > fast ? fastAtt : fall) * (fast - x);
        slow = fast + (fast > slow ? slowAtt : fall) * (slow - fast);
        const float hit = juce::jlimit (0.0f, 14.0f, gainToDb (fast / slow) - 1.0f);
        const float to = amount * hit * (amount > 0.0f ? 0.6f : 0.85f);
        gainDb = to + glide * (gainDb - to);
        return dbToGain (gainDb);
    }

private:
    static constexpr float floorLevel = 0.002f;
    float fastAtt = 0, fall = 0, slowAtt = 0, glide = 0;
    float fast = floorLevel, slow = floorLevel, gainDb = 0.0f;
};

/** The last seconds of a compressor's work, written by the audio thread and drawn by the
    editor. A reader can at worst see one moment twice, which nobody can tell from a graph. */
class GainHistory
{
public:
    static constexpr int size = 1024, perSecond = 100;

    void prepare (double sampleRate) noexcept { step = std::max (1, (int) (sampleRate / perSecond)); }
    void reset() noexcept { count = 0; level = 0.0f; gain = 1.0f; }

    void push (float levelNow, float gainNow) noexcept
    {
        level = std::max (level, levelNow);
        gain = std::min (gain, gainNow);
        if (++count < step)
            return;
        const auto n = written.load (std::memory_order_relaxed);
        auto& m = moments[(size_t) (n % size)];
        m.level.store (gainToDb (level), std::memory_order_relaxed);
        m.reduction.store (-gainToDb (gain), std::memory_order_relaxed);
        written.store (n + 1, std::memory_order_release);
        reset();
    }

    /** Calls `fn (index, levelDb, reductionDb)` for the newest `num` moments, oldest first. */
    template <typename Fn>
    unsigned read (int num, Fn&& fn) const
    {
        const auto n = written.load (std::memory_order_acquire);
        for (int k = 0; k < num; ++k)
        {
            const auto back = (unsigned) (num - k);
            if (back > n || back > (unsigned) size)
                fn (k, -100.0f, 0.0f);
            else
            {
                const auto& m = moments[(size_t) ((n - back) % size)];
                fn (k, m.level.load (std::memory_order_relaxed), m.reduction.load (std::memory_order_relaxed));
            }
        }
        return n;
    }

private:
    struct Moment { std::atomic<float> level { -100.0f }, reduction { 0.0f }; };
    std::array<Moment, size> moments;
    std::atomic<unsigned> written { 0 };
    int step = 480, count = 0;
    float level = 0.0f, gain = 1.0f;
};

//==============================================================================
/** Lookahead brick-wall limiter with optional true-peak detection.
    Gain path: required gain -> sliding minimum (lookahead + 1) -> release smoothing
    -> moving average (lookahead). Every averaged value is ≤ the requirement of the
    sample being played, so the ceiling is never exceeded; a final safety clip catches
    rounding. Latency = lookahead samples.

    Both sides share one gain path while they are fully linked. */
class Limiter
{
public:
    void prepare (double sampleRate, float maxLookaheadMs, int numChannelsIn)
    {
        sr = sampleRate;
        numChannels = juce::jlimit (1, 2, numChannelsIn);
        maxLookahead = std::max (8, (int) std::ceil (maxLookaheadMs * 0.001 * sr)) + TruePeakDetector::latency;
        delay.setMaxSamples (maxLookahead + longestRun, numChannels);
        for (auto& p : paths)
            p.prepare (maxLookahead + 2);
        lookahead = -1;
        setLookahead (2.0f);
        reset();
    }

    void reset() noexcept
    {
        delay.clear();
        for (auto& p : paths)
            p.reset (lookahead);
        apart = false;
        tp[0].reset();
        tp[1].reset();
        lowest = 1.0f;
    }

    void setLookahead (float ms) noexcept
    {
        const int l = juce::jlimit (1, maxLookahead - TruePeakDetector::latency, (int) std::round (ms * 0.001 * sr));
        if (l != lookahead)
        {
            lookahead = l;
            reset();
            publishLatency();
        }
    }

    void setParams (float ceilingDb, float releaseMs, bool truePeakOn) noexcept
    {
        ceiling = dbToGain (ceilingDb);
        relC = msToCoeff (std::max (releaseMs, 1.0f), sr);
        if (truePeak != truePeakOn)
        {
            truePeak = truePeakOn;
            publishLatency();
        }
    }

    /** How much a peak on one side turns the other side down as well: 1 = just as much, 0 = not at all. */
    void setLink (float amount) noexcept { link = amount; }

    /** The audio is delayed by the lookahead plus, with true peak on, the detector's own
        delay, so the gain is fully down when the peak it found is played. Any thread may ask. */
    int getLatency() const noexcept { return latency.load (std::memory_order_relaxed); }

    void process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        const int window = lookahead + 1 + (truePeak ? TruePeakDetector::latency : 0);
        const int nch = std::min (numChannels, buffer.getNumChannels());
        const bool linked = link >= 1.0f || nch < 2;
        if (! linked && ! apart)
        {
            paths[1] = paths[0]; // same size, so nothing is allocated
            apart = true;
        }

        inRuns (numSamples, [&] (int start, int n)
        {
            float* const data[2] { buffer.getWritePointer (0) + start, buffer.getWritePointer (nch > 1 ? 1 : 0) + start };

            // 1. Required gain for each incoming sample, for each side and for both.
            float required[2][longestRun];
            for (int ch = 0; ch < nch; ++ch)
            {
                float peaks[longestRun] {};
                if (truePeak)
                    tp[(size_t) ch].process (data[ch], n, ceiling, peaks);
                else
                    juce::FloatVectorOperations::abs (peaks, data[ch], n);
                for (int i = 0; i < n; i += 4)
                {
                    const Four peak = Four::load (peaks + i);
                    choose (peak > ceiling, ceiling / peak, 1.0f).store (required[ch] + i);
                }
            }
            if (nch < 2)
                std::copy_n (required[0], n, required[1]);
            for (int i = 0; i < n; ++i)
            {
                const float both = std::min (required[0][i], required[1][i]);
                for (auto& side : required)
                    side[i] = linked || side[i] <= both ? both : side[i] * std::pow (both / side[i], link);
            }

            // 2. The gain that gets there in time.
            float gains[2][longestRun];
            for (int i = 0; i < n; ++i)
            {
                gains[0][i] = paths[0].next (required[0][i], window, lookahead, relC);
                gains[1][i] = apart ? paths[1].next (required[1][i], window, lookahead, relC) : gains[0][i];
                lowest = std::min ({ lowest, gains[0][i], gains[1][i] });

                // Linked again: one path is enough once both have said the same for as long as they remember.
                if (apart)
                {
                    together = linked && paths[0].agreesWith (paths[1]) ? together + 1 : 0;
                    apart = together <= maxLookahead + 2;
                }
            }

            // 3. Delay the audio and apply.
            delay.delay (data, nch, n, getLatency());
            for (int ch = 0; ch < nch; ++ch)
                for (int i = 0; i < n; ++i)
                    data[ch][i] = juce::jlimit (-ceiling, ceiling, data[ch][i] * gains[ch][i]);
        });
        for (int ch = nch; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    float takeGainReduction() noexcept { return std::max (0.0f, -gainToDb (std::exchange (lowest, 1.0f))); }
    /** The gain is back as far as it goes. */
    bool hasLetGo() const noexcept { return paths[0].hasLetGo (relC) && (! apart || paths[1].hasLetGo (relC)); }

private:
    void publishLatency() noexcept { latency.store (lookahead + (truePeak ? TruePeakDetector::latency : 0), std::memory_order_relaxed); }

    class GainPath
    {
    public:
        void prepare (int maxWindow)
        {
            holdVal.assign ((size_t) maxWindow, 1.0f);
            holdIdx.assign ((size_t) maxWindow, 0);
            box.assign ((size_t) maxWindow, 1.0f);
        }

        void reset (int lookahead) noexcept
        {
            std::fill (box.begin(), box.end(), 1.0f);
            boxPos = 0;
            boxSum = (double) lookahead;
            head = tail = 0;
            sampleIndex = 0;
            released = 1.0f;
        }

        float next (float required, int window, int lookahead, float release) noexcept
        {
            // Sliding minimum over the window (monotonic deque in a ring).
            const int last = (int) box.size() - 1;
            const auto before = [last] (int i) { return i > 0 ? i - 1 : last; };
            const auto after = [last] (int i) { return i < last ? i + 1 : 0; };
            while (head != tail && holdVal[(size_t) before (tail)] >= required)
                tail = before (tail);
            holdVal[(size_t) tail] = required;
            holdIdx[(size_t) tail] = sampleIndex;
            tail = after (tail);
            while (holdIdx[(size_t) head] <= sampleIndex - window)
                head = after (head);
            const float held = holdVal[(size_t) head];
            ++sampleIndex;

            // Instant attack, smooth release.
            released = held < released ? held : towards (held, release);

            // Moving average over the lookahead.
            boxSum += released - box[(size_t) boxPos];
            box[(size_t) boxPos] = released;
            boxPos = boxPos + 1 < lookahead ? boxPos + 1 : 0;
            return (float) (boxSum / lookahead);
        }

        /** A slow release stops a little below 1 (0.004 dB at 300 ms), where a step is too small for the last digit. */
        bool hasLetGo (float release) const noexcept { return towards (1.0f, release) <= released; }
        /** Within -120 dB. */
        bool agreesWith (const GainPath& other) const noexcept { return std::abs (released - other.released) < 1.0e-6f; }

    private:
        float towards (float held, float release) const noexcept { return held + release * (released - held); }

        std::vector<float> holdVal, box;
        std::vector<long long> holdIdx;
        int head = 0, tail = 0, boxPos = 0;
        long long sampleIndex = 0;
        float released = 1.0f;
        double boxSum = 1.0;
    };

    double sr = 44100.0;
    int numChannels = 2;
    int maxLookahead = 8, lookahead = 1;
    std::atomic<int> latency { 1 }; // for the thread that tells the host
    float ceiling = 1.0f, relC = 0.99f, link = 1.0f;
    bool truePeak = true;

    DelayLine delay;
    std::array<GainPath, 2> paths;
    bool apart = false; // each side has its own gain path
    int together = 0;
    std::array<TruePeakDetector, 2> tp;
    float lowest = 1.0f; // gain since the last reading
};

/** Thread-safe "peak since last read" value for meters. */
struct AtomicMax
{
    std::atomic<float> value { 0.0f };
    void store (float v) noexcept
    {
        float cur = value.load (std::memory_order_relaxed);
        while (v > cur && ! value.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }
    float take() noexcept { return value.exchange (0.0f); }
    float peek() const noexcept { return value.load (std::memory_order_relaxed); }
};

} // namespace afax::dsp
