#pragma once

// Shared dynamics engines: compressor gain computer/smoother and lookahead limiter.
// Used by PaineKompura, MultiKompro, Shhh!, Nakkimuki, Kuri-Kalle and Maisteri.

#include "DspCore.h"
#include <atomic>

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

    void reset() noexcept
    {
        rms = {};
        fast = {};
        slow = {};
        grDb = 0.0f;
    }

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

    /** d0/d1: detector samples. g0/g1: resulting linear gains. */
    void process (float d0, float d1, float& g0, float& g1, int numChannels) noexcept
    {
        float level[2];
        const float in[2] { d0, d1 };
        for (int ch = 0; ch < numChannels; ++ch)
        {
            rms[(size_t) ch] = in[ch] * in[ch] + rmsCoeff * (rms[(size_t) ch] - in[ch] * in[ch]);
            level[ch] = (1.0f - set.rmsBlend) * std::abs (in[ch]) + set.rmsBlend * std::sqrt (rms[(size_t) ch]) * 1.414f;
        }
        if (numChannels == 1)
            level[1] = level[0];

        const float linked = std::max (level[0], level[1]);
        // Fully linked, both sides go down together: one of them says it all.
        const bool alike = set.link >= 1.0f && juce::exactlyEqual (fast[0], fast[1]) && juce::exactlyEqual (slow[0], slow[1]);
        const int sides = alike ? 1 : numChannels;
        float gains[2];
        for (int ch = 0; ch < sides; ++ch)
        {
            const float lv = set.link * linked + (1.0f - set.link) * level[ch];
            const float db = gainToDb (lv);
            float ratio = set.ratio;
            if (set.character == Character::variMu)
                ratio = 1.0f + (set.ratio - 1.0f) * juce::jlimit (0.3f, 1.0f, (db - set.threshold) / 12.0f + 0.3f);
            const float target = -compressorGainDb (db, set.threshold, ratio, set.knee); // ≥ 0 dB of reduction

            auto& f = fast[(size_t) ch];
            float rc = set.autoRelease ? fastRelC : relC;
            if (set.character == Character::opto && target < f)
                rc = std::pow (rc, 1.0f / (1.0f + f / 6.0f)); // deeper reduction releases slower
            f = target + (target > f ? attC : rc) * (f - target);

            float gr = f;
            if (set.autoRelease)
            {
                auto& s = slow[(size_t) ch];
                s = target + (target > s ? slowAttC : slowRelC) * (s - target);
                gr = std::max (f, s);
            }
            gains[ch] = dbToGain (-gr);
            grDb = std::max (grDb, gr);
        }
        if (alike)
        {
            fast[1] = fast[0];
            slow[1] = slow[0];
        }
        g0 = gains[0];
        g1 = sides > 1 ? gains[1] : gains[0];
    }

    /** Peak gain reduction since the last call (dB, positive). */
    float takeGainReduction() noexcept
    {
        const float g = grDb;
        grDb = 0.0f;
        return g;
    }

    /** Rough makeup gain that brings typical material back to its input level. */
    static float autoMakeupDb (const Settings& s) noexcept
    {
        return -0.5f * compressorGainDb (-6.0f, s.threshold, s.ratio, s.knee);
    }

private:
    Settings set;
    double sr = 44100.0;
    float rmsCoeff = 0, attC = 0, relC = 0, slowAttC = 0, slowRelC = 0, fastRelC = 0;
    std::array<float, 2> rms {}, fast {}, slow {};
    float grDb = 0.0f;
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
        const int size = maxLookahead + 2;
        for (auto& d : delay)
            d.assign ((size_t) size, 0.0f);
        for (auto& p : paths)
            p.prepare (size);
        lookahead = -1;
        setLookahead (2.0f);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : delay)
            std::fill (d.begin(), d.end(), 0.0f);
        for (auto& p : paths)
            p.reset (lookahead);
        dPos = 0;
        apart = false;
        tp[0].reset();
        tp[1].reset();
        grDb = 0.0f;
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
        const int size = (int) delay[0].size();
        const int window = lookahead + 1 + (truePeak ? TruePeakDetector::latency : 0);
        const int audioDelay = getLatency();
        float* const* data = buffer.getArrayOfWritePointers();
        const int nch = std::min (numChannels, buffer.getNumChannels());
        const bool linked = link >= 1.0f || nch < 2;
        if (! linked && ! apart)
        {
            paths[1] = paths[0]; // same size, so nothing is allocated
            apart = true;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            // 1. Required gain for the incoming sample, for each side and for both.
            std::array<float, 2> req { 1.0f, 1.0f };
            for (int ch = 0; ch < nch; ++ch)
            {
                const float x = data[ch][i];
                const float peak = truePeak ? tp[(size_t) ch].process (x, ch) : std::abs (x);
                if (peak > ceiling)
                    req[(size_t) ch] = ceiling / peak;
            }
            const float both = std::min (req[0], req[1]);
            for (auto& r : req)
                r = linked || r <= both ? both : r * std::pow (both / r, link);

            // 2. The gain that gets there in time.
            std::array<float, 2> g;
            g[0] = paths[0].next (req[0], window, lookahead, relC);
            g[1] = apart ? paths[1].next (req[1], window, lookahead, relC) : g[0];

            // 3. Delay the audio and apply.
            for (int ch = 0; ch < nch; ++ch)
            {
                auto& d = delay[(size_t) ch];
                d[(size_t) dPos] = data[ch][i];
                const float y = d[(size_t) ((dPos - audioDelay + size) % size)] * g[(size_t) ch];
                data[ch][i] = juce::jlimit (-ceiling, ceiling, y);
            }
            dPos = (dPos + 1) % size;
            grDb = std::max (grDb, -gainToDb (std::min (g[0], g[1])));

            // Linked again: one path is enough once both have said the same for as long as they remember.
            if (apart)
            {
                together = linked && paths[0].agreesWith (paths[1]) ? together + 1 : 0;
                apart = together <= size;
            }
        }
        for (int ch = nch; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    float takeGainReduction() noexcept
    {
        const float g = grDb;
        grDb = 0.0f;
        return g;
    }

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
            const int size = (int) box.size();
            while (head != tail && holdVal[(size_t) ((tail - 1 + size) % size)] >= required)
                tail = (tail - 1 + size) % size;
            holdVal[(size_t) tail] = required;
            holdIdx[(size_t) tail] = sampleIndex;
            tail = (tail + 1) % size;
            while (holdIdx[(size_t) head] <= sampleIndex - window)
                head = (head + 1) % size;
            const float held = holdVal[(size_t) head];
            ++sampleIndex;

            // Instant attack, smooth release.
            released = held < released ? held : held + release * (released - held);

            // Moving average over the lookahead.
            boxSum += released - box[(size_t) boxPos];
            box[(size_t) boxPos] = released;
            boxPos = (boxPos + 1) % lookahead;
            return (float) (boxSum / lookahead);
        }

        /** Within -120 dB. */
        bool agreesWith (const GainPath& other) const noexcept { return std::abs (released - other.released) < 1.0e-6f; }

    private:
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

    std::array<std::vector<float>, 2> delay;
    int dPos = 0;
    std::array<GainPath, 2> paths;
    bool apart = false; // each side has its own gain path
    int together = 0;
    std::array<TruePeakDetector, 2> tp;
    float grDb = 0.0f;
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
