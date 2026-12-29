#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"
#include "dsp/Space.h"

namespace afax
{

/** Portsari: a gate. Loud sounds are let in, hiss and bleed stay outside.

    It listens through a filter that nobody hears, so that the snare opens it and the hi-hat doesn't. Duck turns it
    around, and Expand opens it bit by bit. Soft Tail shuts the highs out before the lows, like a door that falls shut
    on a loud room.

    Find Threshold tries 71 gates at once, one for every dB, and counts how often each one opens. Among the hiss that
    changes with every dB, and between the bleed and the hits it doesn't change at all: there the threshold belongs. */
class Portsari final : public EffectBase
{
public:
    Portsari() : EffectBase (EffectId::portsari) {}

    enum P { mode, threshold, findThreshold, range, hold, releaseTime, softTail, listenFor,
             attack, lookahead, ratio, hysteresis, lowLimit, highLimit, scSource, scListen, numParams };
    enum Mode { gate, duck, expand };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String door ("Door"), timing ("Timing"), ears ("Listens to");
        setVersionHint (8);
        setGroup (door);
        addChoice (g, "mode", "Mode", { "Gate", "Duck", "Expand" }, gate, true);
        addFloat (g, "threshold", "Threshold", lowestDb, 0.0f, -36.0f, Unit::dB, true);
        addBool (g, "find", "Find Threshold", false, true);
        addFloat (g, "range", "Range", 0.0f, 80.0f, 40.0f, Unit::dB, true);
        setGroup (timing);
        addFloat (g, "hold", "Hold", 0.0f, 1000.0f, 40.0f, Unit::ms, true, 100.0f);
        addFloat (g, "release", "Release", 5.0f, 4000.0f, 150.0f, Unit::ms, true, 200.0f);
        setGroup (door);
        addFloat (g, "tail", "Soft Tail", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup (ears);
        addChoice (g, "listenfor", "Listen For", { "Anything", "Kick", "Snare", "Toms", "Hi-Hat", "Vocal", "Guitar" }, 0, true);
        setGroup (timing);
        addFloat (g, "attack", "Attack", 0.05f, 100.0f, 0.3f, Unit::ms, false, 3.0f);
        addFloat (g, "lookahead", "Lookahead", 0.0f, 10.0f, 2.0f, Unit::ms, false);
        setGroup (door);
        addFloat (g, "ratio", "Expand Ratio", 1.2f, 10.0f, 2.0f, Unit::ratio, false, 3.0f);
        addFloat (g, "hysteresis", "Hysteresis", 0.0f, 20.0f, 4.0f, Unit::dB, false);
        setGroup (ears);
        addFloat (g, "low", "Low Limit", 20.0f, 4000.0f, 20.0f, Unit::HzOrOff, false, 250.0f);
        addFloat (g, "high", "High Limit", 100.0f, highest, highest, Unit::Hz, false, 2500.0f);
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        addBool (g, "sclisten", "Sidechain Listen", false, false);
        orderUiGroups ({ door, timing, ears });
    }

    /** What the gate hears, from the lowest to the highest frequency. 20 Hz and 20 kHz leave everything in. */
    static std::pair<float, float> limitsOf (int choice) noexcept
    {
        static constexpr std::pair<float, float> all[] { { 20.0f, highest }, { 30.0f, 110.0f }, { 170.0f, 2200.0f }, { 75.0f, 400.0f },
                                                         { 6000.0f, highest }, { 120.0f, 8000.0f }, { 250.0f, 3500.0f } };
        return all[juce::jlimit (0, (int) std::size (all) - 1, choice)];
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        late.setMaxSamples ((int) std::ceil (0.011 * sr) + dsp::longestRun, 4); // the sound, and what the gate hears
        rangeNow.prepare (sr, 15.0f);
        listenNow.prepare (sr, 10.0f);
        body.setCutoff (sr, 500.0f);
        history.prepare (sr);
        every = std::max (1, juce::roundToInt (sr / 3000.0));
        latency.store (samplesAhead()); // right before the first block
    }

    void release() override { late.release(); }

    void reset() override
    {
        late.clear();
        lowCut.reset();
        highCut.reset();
        body.reset();
        history.reset();
        fresh = true;
        open = false;
        level = 0.0f;
        waves.reset();
        held = 0;
        heardDb.store (-100.0f);
        triedAt = {};
        nobody.store (false);
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;

        // External listens only to the key. With no such input at all, everybody gets in.
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? c.sidechain->getNumChannels() : 0;
        const bool noInput = external && keyCh == 0;
        keyWatch.update (external, c.sidechain, n, sr);

        const auto [lowOf, highOf] = limitsOf (pi (listenFor));
        const float low = std::max (lowOf, p (lowLimit)), high = std::max (std::min (highOf, p (highLimit)), 1.5f * low);
        const bool cutsLows = low > 20.05f, cutsHighs = high < highest - 1.0f;
        if (lowOn.starts (cutsLows))
            lowCut.reset();
        if (highOn.starts (cutsHighs))
            highCut.reset();
        if (cutsLows)
            lowCut.setup (true, sr, low, 4);
        if (cutsHighs)
            highCut.setup (false, sr, dsp::belowNyquist (high, sr), 4);

        // The level holds from one half wave to the next of the lowest note that is heard, and no longer.
        waves.setup (sr, juce::jlimit (2.0f, 26.0f, 520.0f / low));
        const int how = pi (mode);
        const float thresholdDb = p (threshold), openAt = dsp::dbToGain (thresholdDb);
        const float closeAt = how == expand ? openAt : dsp::dbToGain (thresholdDb - p (hysteresis));
        const float slope = p (ratio) - 1.0f, rangeTo = p (range);
        const int holdFor = juce::roundToInt (0.001 * p (hold) * sr);
        const float quick = 1.0f - dsp::msToCoeff (p (attack), sr);
        const float backIn = 1000.0f / (p (releaseTime) * (float) sr); // the share of Range in a sample
        const float highsFaster = how == duck ? 1.0f : 1.0f + 5.0f * p (softTail) / 100.0f;
        const float listenTo = pb (scListen) ? 1.0f : 0.0f;
        const int ahead = samplesAhead();
        latency.store (ahead);

        if (fresh)
        {
            rangeNow.snap (rangeTo);
            listenNow.snap (listenTo);
            lows.snap (how == duck || noInput ? 0.0f : rangeTo);
            highs = lows;
            fresh = false;
        }
        const bool listening = listenNow.active (listenTo), finding = set (findThreshold) > 0.5f;
        if (finding && startOver.exchange (false))
            forgetGates();

        const dsp::LeftRight sound (b, nch);
        const float* key[2] {};
        if (keyCh > 0)
            for (int ch = 0; ch < 2; ++ch)
                key[ch] = c.sidechain->getReadPointer (std::min (ch, std::min (keyCh, nch) - 1));
        dsp::CutFilter::Both cutLows (lowCut), cutHighs (highCut);
        dsp::OnePole::Both bodyOf (body);
        if (std::array<float, 3> at { thresholdDb, low, high }; at != triedAt) // another door: count from the start
        {
            triedAt = at;
            gotIn = false;
            waited = 0;
        }
        float loudest = 0.0f, most = 0.0f;

        dsp::inRuns (n, [&] (int start, int len)
        {
            dsp::Run in, heard;
            sound.get (start, len, in);
            float delayed[4][dsp::longestRun], gainLow[dsp::longestRun], gainHigh[dsp::longestRun];
            for (int i = 0; i < len; ++i)
            {
                Four x = noInput ? Four (0.0f) : external ? Four (key[0][start + i], key[1][start + i]) : in[(size_t) i];
                if (cutsLows)
                    x = cutLows.process (x);
                if (cutsHighs)
                    x = cutHighs.process (x);
                heard[(size_t) i] = x;
                in[(size_t) i].store (delayed[0][i], delayed[1][i]);
                x.store (delayed[2][i], delayed[3][i]);
            }

            for (int i = 0; i < len; ++i)
            {
                level = waves.next (dsp::louder (heard[(size_t) i]));
                loudest = std::max (loudest, level);
                if (finding)
                    tryGates();

                // Who gets in?
                if (level >= openAt)
                    open = true;
                if (open && level >= closeAt)
                    held = holdFor;
                else if (held > 0)
                    --held;
                else
                    open = false;
                gotIn |= open;

                const float full = rangeNow.next (rangeTo);
                float to = 0.0f; // the reduction in dB
                if (how == expand && ! noInput)
                    to = open ? 0.0f : std::min (full, slope * std::max (0.0f, thresholdDb - dsp::gainToDb (level)));
                else if (! noInput)
                    to = open == (how == duck) ? full : 0.0f;

                const float step = full * backIn;
                gainLow[i] = lows.next (to, how == duck, quick, step);
                gainHigh[i] = highs.next (to, how == duck, quick, step * highsFaster);
                history.push (level, gainLow[i]);
                most = std::max (most, lows.db);
            }

            // Without Lookahead the line only listens, so that it holds no old sound when Lookahead starts (D102).
            float* const lines[] { delayed[0], delayed[1], delayed[2], delayed[3] };
            late.delay (lines, 4, len, ahead);
            for (int i = 0; i < len; ++i)
            {
                const Four x (delayed[0][i], delayed[1][i]);
                Four y = gainHigh[i] * x + (gainLow[i] - gainHigh[i]) * bodyOf.lowPass (x);
                if (listening)
                    y += listenNow.next (listenTo) * (Four (delayed[2][i], delayed[3][i]) - y);
                sound.set (start + i, y);
            }
        });

        // For the window: rises at once and falls like a meter.
        const float down = 60.0f * (float) n / (float) sr;
        heardDb.store (std::max (dsp::gainToDb (loudest), heardDb.load() - down));
        grNow.store (most);
        if (loudest > 0.003f && ! gotIn)
            waited = std::min (waited + n, (int) (100.0 * sr));
        nobody.store (how != duck && ! noInput && ! gotIn && waited > (int) (2.0 * sr));
        openNow.store (rangeTo > 0.0f ? juce::jlimit (0.0f, 1.0f, 1.0f - lows.db / rangeTo) : 1.0f);
    }

    bool canRest() const noexcept override { return ! open && held == 0 && lows.isStill() && highs.isStill(); }

    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return 0.1; }
    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    bool hasGainHistory() const override { return true; }
    bool isGate() const override { return true; }
    unsigned readGainHistory (GainMoment* dest, int num) const override
    {
        return history.read (num, [dest] (int k, float levelDb, float reductionDb) { dest[k] = { levelDb, reductionDb }; });
    }

    /** How far the door is open right now, 0 to 1. Any thread. */
    float getOpening() const noexcept { return openNow.load(); }
    /** What the gate hears, in dB below full scale. Any thread. */
    float getHeardDb() const noexcept { return heardDb.load(); }

    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        if (set (findThreshold) < 0.5f)
        {
            wasFinding = false;
            return;
        }
        if (! wasFinding) // forget what was played before it was switched on
        {
            wasFinding = true;
            startOver.store (true);
            return;
        }
        const float seconds = getSecondsHeard();
        if (startOver.load() || seconds < 3.0f)
            return;
        std::array<int, gates> counts;
        for (size_t k = 0; k < counts.size(); ++k)
            counts[k] = openings[k].load();
        const auto best = bestGate (counts);
        if ((best.times < 3 || ! best.sure) && seconds < 10.0f) // too few hits so far
            return;
        if (best.times > 0)
            setParam (state, "threshold", best.db);
        setParam (state, "find", 0.0f);
        wasFinding = false;
    }

    static constexpr float lowestDb = -70.0f;
    static constexpr int gates = 71; // one for every dB from there to 0
    struct BestGate { float db = -36.0f; int times = 0; bool sure = false; };

    /** The highest stretch of at least five dB in which it makes no difference where the threshold is. */
    static BestGate bestGate (const std::array<int, gates>& counts) noexcept
    {
        int bestFrom = 0, bestTo = -1;
        for (int top = gates - 1; top >= 0; --top)
        {
            const int times = counts[(size_t) top];
            if (times == 0)
                continue;
            int from = top;
            while (from > 0 && std::abs (counts[(size_t) from - 1] - times) <= times / 8)
                --from;
            if (top - from > bestTo - bestFrom)
            {
                bestFrom = from;
                bestTo = top;
            }
            if (bestTo - bestFrom >= 5)
                break;
        }
        if (bestTo < bestFrom)
            return {};
        // A little below the middle, so that softer hits get in too, but near them when nothing else plays.
        const float at = std::max ((float) bestFrom + 0.4f * (float) (bestTo - bestFrom), (float) bestTo - 12.0f);
        return { lowestDb + at, counts[(size_t) juce::roundToInt (at)], bestTo - bestFrom >= 5 };
    }

    /** Seconds of sound that Find Threshold has heard. */
    float getSecondsHeard() const noexcept { return startOver.load() ? 0.0f : (float) listened.load() * (float) every / (float) sr; }

    juce::String getStatusText() const override
    {
        if (pb (findThreshold))
            return getSecondsHeard() < 0.1f ? juce::String ("Find Threshold: play the track") : "Counting who comes in, " + fixed (getSecondsHeard(), 0) + " s heard";
        if (keyWatch.isMissing())
            return "No key: route a sidechain in";
        if (nobody.load())
            return "Nobody gets in: try Find Threshold";
        if (pb (scListen))
            return "Listening to what the gate hears";
        const float down = grNow.load();
        if (pi (mode) == duck)
            return down < 0.05f ? juce::String ("Nothing to duck for") : "Ducking, " + format (-down, Unit::dB);
        return getOpening() > 0.99f ? juce::String ("Open") : (getOpening() < 0.01f ? "Closed, " : "Closing, ") + format (-down, Unit::dB);
    }
    bool isWarning() const override { return keyWatch.isMissing() || (nobody.load() && ! pb (findThreshold)); }

private:
    using Four = dsp::Four;
    static constexpr float highest = 20000.0f;

    int samplesAhead() const noexcept { return juce::roundToInt (set (lookahead) * 0.001 * sr); }

    /** The highest peak of the last few milliseconds. A steady note, however low, gives a steady level, so the door
        doesn't flutter in time with its waves. */
    struct Waves
    {
        void setup (double sampleRate, float ms) noexcept
        {
            length = std::max (1, juce::roundToInt (0.001 * ms * sampleRate / (double) (peaks.size() - 1)));
            fall = dsp::msToCoeff (1.5f, sampleRate);
        }
        void reset() noexcept
        {
            peaks.fill (0.0f);
            now = 0;
            count = 0;
            before = level = 0.0f;
        }
        float next (float x) noexcept
        {
            if (std::max (x, level) < 1.0e-6f) // after a pause the windows start with the sound, so a rest makes no difference
            {
                reset();
                return 0.0f;
            }
            if (++count >= length)
            {
                count = 0;
                now = (now + 1) % peaks.size();
                peaks[now] = 0.0f;
                before = *std::max_element (peaks.begin(), peaks.end());
            }
            peaks[now] = std::max (peaks[now], x);
            return level = std::max ({ before, peaks[now], fall * level });
        }

    private:
        std::array<float, 5> peaks {};
        size_t now = 0;
        int length = 1, count = 0;
        float fall = 0.0f, before = 0.0f, level = 0.0f;
    } waves;

    /** How far a part of the sound is turned down. Quick where something happens (a hit gets in, or a kick makes room),
        then back in an even slope of dB. */
    struct Leaf
    {
        void snap (float reduction) noexcept
        {
            db = reduction;
            gain = gainOf (reduction);
        }
        float next (float to, bool quickDown, float quick, float step) noexcept
        {
            moves = std::abs (to - db) > 0.0f;
            if (! moves)
                return gain;
            if ((to > db) == quickDown)
            {
                const float goal = gainOf (to);
                gain += quick * (goal - gain);
                if (std::abs (goal - gain) < 1.0e-5f)
                    snap (to);
                else
                    db = std::min (-dsp::gainToDb (gain), 80.0f);
            }
            else
                snap (to > db ? std::min (to, db + step) : std::max (to, db - step));
            return gain;
        }
        bool isStill() const noexcept { return ! moves; }

        float db = 0.0f, gain = 1.0f;

    private:
        static float gainOf (float reduction) noexcept { return reduction >= 80.0f ? 0.0f : dsp::dbToGain (-reduction); }
        bool moves = false;
    };

    void forgetGates() noexcept
    {
        for (auto& times : openings)
            times.store (0);
        doorOpen.fill (false);
        listened.store (0);
        wait = 0;
        loudestSince = 0.0f;
    }

    void tryGates() noexcept
    {
        loudestSince = std::max (loudestSince, level);
        if (++wait < every)
            return;
        wait = 0;
        const float at = dsp::gainToDb (std::exchange (loudestSince, 0.0f)) - lowestDb;
        for (int k = 0; k < gates; ++k)
        {
            auto& isOpen = doorOpen[(size_t) k];
            if (! isOpen && at >= (float) k)
            {
                isOpen = true;
                openings[(size_t) k].fetch_add (1, std::memory_order_relaxed);
            }
            else if (isOpen && at < (float) k - 4.0f)
                isOpen = false;
        }
        if (at > 0.0f)
            listened.fetch_add (1);
    }

    double sr = 48000.0;
    std::array<float, 3> triedAt {};
    bool gotIn = false; // since the threshold or the filters moved
    int waited = 0;     // samples of sound while the door stayed shut
    std::atomic<bool> nobody { false };
    dsp::CutFilter lowCut, highCut;
    dsp::Switch lowOn, highOn;
    dsp::OnePole body;
    dsp::DelayLine late;
    dsp::KeyWatch keyWatch;
    dsp::GainHistory history;
    dsp::Glide rangeNow, listenNow;
    Leaf lows, highs;
    float level = 0.0f;
    int held = 0;
    bool open = false, fresh = true;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f }, openNow { 1.0f }, heardDb { -100.0f };

    // Find Threshold
    std::array<bool, gates> doorOpen {};
    std::array<std::atomic<int>, gates> openings {};
    std::atomic<int> listened { 0 };
    std::atomic<bool> startOver { true };
    int every = 16, wait = 0;
    float loudestSince = 0.0f;
    bool wasFinding = false; // message thread
};

} // namespace afax
