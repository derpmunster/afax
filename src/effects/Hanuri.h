#pragma once

#include "EffectBase.h"
#include "dsp/Space.h"
#include "dsp/Splicer.h"

namespace afax
{

/** Hanuri: two voices, one on each side, that are moved in pitch and come a little late. In the mid 1970s a single
    digital box did that for the first time.

    A few cents apart they make a voice or a guitar wide without the wobble of a chorus. A whole step or more, and
    they are a second player. What makes the box special is where the pitch is moved: inside the echo's own loop, so every
    repeat climbs or falls once more. A short delay and a semitone down turn a snare into one that falls down the stairs.

    dsp::Splicer moves the pitch. Age takes it from the clean way of doing that back to the first one, with its clicks,
    its wandering clock and its dull top. */
class Hanuri final : public EffectBase
{
public:
    Hanuri() : EffectBase (EffectId::hanuri) {}

    enum P { detune, pitch, sync, delay, note, feedback, width, age, level,
             fine, follow, climb, offset, splice, lowCut, tone, killDry, numParams };

    static constexpr float longestMs = 2000.0f, autoSpliceMs = 36.0f, mostOffsetMs = 60.0f;

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String pitchRow ("Pitch"), echoRow ("Echo"), outRow ("Output");
        setVersionHint (8); // after v1.3.0
        setGroup (pitchRow);
        addFloat (g, "detune", "Detune", 0.0f, 50.0f, 9.0f, Unit::cents, true, 15.0f);
        addFloat (g, "pitch", "Pitch", -12.0f, 12.0f, 0.0f, Unit::interval, true, 0.0f, 1.0f);
        setGroup (echoRow);
        addBool (g, "sync", "Sync", false, true);
        addFloat (g, "delay", "Delay", 0.0f, 1000.0f, 20.0f, Unit::ms, true, 120.0f);
        addChoice (g, "note", "Note", noteDivisionNames(), 6, true); // 1/8
        addFloat (g, "feedback", "Feedback", 0.0f, 110.0f, 0.0f, Unit::percent, true);
        setGroup (outRow);
        addFloat (g, "width", "Width", 0.0f, 100.0f, 100.0f, Unit::percent, true);
        setGroup (pitchRow);
        addFloat (g, "age", "Age", 0.0f, 100.0f, 10.0f, Unit::percent, true);
        setGroup (outRow);
        addFloat (g, "level", "Voices", 0.0f, 100.0f, 70.0f, Unit::percent, true);
        setGroup (pitchRow);
        addFloat (g, "fine", "Fine", -100.0f, 100.0f, 0.0f, Unit::cents, false);
        addFloat (g, "follow", "Follow Hits", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        setGroup (echoRow);
        addBool (g, "climb", "Climb", true, false);
        addFloat (g, "offset", "Right Later", 0.0f, mostOffsetMs, 0.0f, Unit::ms, false, 15.0f);
        setGroup (pitchRow);
        addFloat (g, "splice", "Splice", 10.0f, dsp::Splicer::longestWindowMs, 10.0f, Unit::msOrAuto, false, 40.0f);
        setGroup (outRow);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 2000.0f, 20.0f, Unit::HzOrOff, false, 200.0f);
        addFloat (g, "tone", "Tone", 1000.0f, 20000.0f, 20000.0f, Unit::Hz, false, 5000.0f);
        addBool (g, "killdry", "Kill Dry", false, false);
        orderUiGroups ({ pitchRow, echoRow, outRow });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        memory.prepare (sr, 0.001 * (longestMs + mostOffsetMs + 2.0f * dsp::Splicer::longestWindowMs) + 0.05);
        for (auto& v : voices)
            v.head.prepare (sr);
        for (auto* glide : { &feedbackNow, &widthNow, &wetNow, &dryNow, &climbNow })
            glide->prepare (sr, 15.0f);
        turn = 1.0f - std::exp (-(float) step / (0.012f * (float) sr));
        lookEvery = std::max (1, juce::roundToInt (0.005 * sr / step));
        letGo = 1.0f - dsp::msToCoeff (150.0f, sr);
        noiseFall = dsp::msToCoeff (8.0f, sr);
        together = 1.0f / (float) (0.010 * sr);
        reset();
    }

    void release() override
    {
        memory.release();
        for (auto& v : voices)
            v.head.release();
    }

    void reset() override
    {
        memory.clear();
        std::uint32_t seed = 0x2f6e2b1u;
        for (auto& v : voices)
        {
            v.head.reset (seed *= 0x9e3779b1u);
            v.apart = 0.0f;
            v.cents.store (0.0f);
        }
        hiss.state = 0x51ed270bu;
        bottom.reset();
        top.reset();
        playing.reset();
        guard = 1.0f;
        loud = peak = hissLevel = 0.0f;
        within = 0;
        looks = 0;
        fresh = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;
        const auto s = settings (c.bpm);
        const float backTo = p (feedback) / 100.0f, widthTo = p (width) / 100.0f, climbTo = pb (climb) ? 1.0f : 0.0f;
        const float lvl = p (level) / 100.0f, wetTo = pb (killDry) ? lvl : lvl / std::sqrt (1.0f + lvl * lvl);
        const float dryTo = pb (killDry) ? 0.0f : 1.0f / std::sqrt (1.0f + lvl * lvl); // as loud at any level
        const float low = p (lowCut), high = std::min (p (tone), 20000.0f * std::exp2 (-1.1f * s.age)); // an old one ends at 9 kHz or so
        const bool cutsLows = low > 20.05f, cutsHighs = high < 19900.0f;
        if (lowOn.starts (cutsLows))
            bottom.reset();
        if (highOn.starts (cutsHighs))
            top.reset();
        if (cutsLows)
            bottom.setup (true, sr, low, 2);
        if (cutsHighs)
            top.setup (false, sr, dsp::belowNyquist (high, sr), 2);
        if (fresh)
        {
            feedbackNow.snap (backTo); widthNow.snap (widthTo); wetNow.snap (wetTo); dryNow.snap (dryTo); climbNow.snap (climbTo);
        }

        const float grit = 0.012f * s.age * s.age;
        const dsp::LeftRight sound (b, nch);
        dsp::CutFilter::Both cutLows (bottom), cutHighs (top);
        for (int start = 0; start < n;)
        {
            if (within == 0)
                plan (s);
            const int k = std::min (n - start, step - within);
            for (int i = start; i < start + k; ++i, ++within)
            {
                const Four in = sound[i];
                const Four wet = play (leftVoice);
                const float up = climbNow.next (climbTo), back = feedbackNow.next (backTo);
                Four again = wet;
                if (up < 1.0f && plainPlays)
                {
                    const Four plain = play (leftPlain);
                    again = plain + up * (wet - plain);
                }
                again *= back;
                // The loop may sing, but it can't get out of hand.
                const float most = dsp::louder (again);
                if (most * guard > ceiling)
                    guard = ceiling / most;
                else
                    guard += letGo * (1.0f - guard);
                Four send = in + guard * again;
                if (cutsLows)
                    send = cutLows.process (send);
                if (cutsHighs)
                    send = cutHighs.process (send);
                const float now = dsp::louder (in);
                peak = std::max (peak, now);
                const float going = dsp::louder (send);
                hissLevel = std::max (going, noiseFall * hissLevel);
                const float grain = hiss.next();
                if (grit > 0.0f)
                    send += grit * hissLevel * grain;
                float l, r;
                send.store (l, r);
                memory.push (l, r);

                wet.store (l, r);
                const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * widthNow.next (widthTo);
                sound.set (i, dryNow.next (dryTo) * in + wetNow.next (wetTo) * Four (mid + side, mid - side));
            }
            start += k;
            if (within == step)
                goOn();
        }
    }

    /** The heads go on moving and jumping, as they would in silence. */
    void rest (const ProcessContext& c) noexcept override
    {
        const auto s = settings (c.bpm);
        for (int left = c.main.getNumSamples(); left > 0;)
        {
            if (within == 0)
                plan (s);
            const int k = std::min (left, step - within);
            memory.rest (k);
            for (int i = 0; i < k; ++i)
            {
                hiss.next();
                guard += letGo * (1.0f - guard);
                hissLevel *= noiseFall;
            }
            within += k;
            left -= k;
            if (within == step)
                goOn();
        }
    }

    double getTailSeconds() const override { return p (feedback) > 0.0f ? 10.0 : 2.5; }
    /** At Voices 0 % nobody hears whether something still goes round. */
    bool canRest() const noexcept override { return p (level) > 0.0f; }

    bool usesControl (int control) const noexcept override
    {
        return control == delay ? ! pb (sync) : control == note ? pb (sync) : true;
    }

    /** How far each voice is moved right now, in cents. Any thread. */
    float getCents (int side) const noexcept { return voices[(size_t) side].cents.load (std::memory_order_relaxed); }
    /** The time between two echoes, in ms. Any thread. */
    float getEchoMs() const noexcept { return echoMs.load (std::memory_order_relaxed); }
    /** For the tests: how often a voice has jumped. */
    int getJumps (int side) const noexcept { return voices[(size_t) side].head.getJumps(); }

    juce::String getStatusText() const override
    {
        const float move = 100.0f * p (pitch) + p (fine), apart = p (detune);
        juce::String text;
        if (std::abs (move) >= 0.5f)
        {
            const float st = std::abs (move) / 100.0f;
            const auto size = std::abs (st - 12.0f) < 0.005f ? juce::String ("an octave") : std::abs (st - 1.0f) < 0.005f ? juce::String ("a semitone")
                            : st < 1.0f ? fixed (std::abs (move), 0) + " cents" : fixed (st, std::abs (st - std::round (st)) < 0.005f ? 0 : 2) + " semitones";
            text = (move > 0.0f ? "Up " : "Down ") + size;
            if (p (feedback) >= 1.0f && pb (climb))
                text += " with every echo";
        }
        else if (apart >= 0.05f)
            text = "Left +" + fixed (apart, 1) + ", right -" + fixed (apart, 1) + " cents";
        else
            text = "In tune";
        return text + ", " + juce::String (juce::roundToInt (getEchoMs())) + " ms";
    }

private:
    using Four = dsp::Four;
    static constexpr int step = dsp::Splicer::step;
    static constexpr float ceiling = 0.7f;
    enum Which { leftVoice, rightVoice, leftPlain, rightPlain, numVoices };

    struct Settings
    {
        float semitones, detune, age, follow;
        double delay, offset, window;
    };

    Settings settings (double bpm) noexcept
    {
        double ms = p (delay);
        if (pb (sync))
        {
            ms = noteDivisionBeats (pi (note)) * 60000.0 / std::max (20.0, bpm);
            while (ms > longestMs)
                ms *= 0.5; // still on the beat
        }
        echoMs.store ((float) ms, std::memory_order_relaxed);
        const float w = p (splice);
        return { p (pitch) + 0.01f * p (fine), 0.01f * p (detune), p (age) / 100.0f, p (follow) / 100.0f,
                 0.001 * ms * sr, 0.001 * p (offset) * sr, 0.001 * (w > autoMs ? w : autoSpliceMs) * sr };
    }

    /** One head, or on the right side a share of the left one's: with both at the same pitch and the same time, both sides
        have to jump together, or a stereo sound would lose its middle. */
    struct Voice
    {
        dsp::Splicer head;
        float apart = 0.0f; // right only: 0 it is the left head, 1 it goes its own way
        bool parting = false;
        std::atomic<float> cents { 0.0f };
    };

    void plan (const Settings& s) noexcept
    {
        const float hits = playing.update (peak, step, 120.0f, sr);
        loud = std::max (peak, loud * std::exp (-(float) step / (2.0f * (float) sr)));
        peak = 0.0f;
        const float bend = s.semitones * (1.0f - s.follow + s.follow * hits);
        const float ease = fresh ? 1.0f : turn;
        auto glide = [ease] (float& now, float to)
        {
            now += ease * (to - now);
            if (std::abs (to - now) < 1.0e-4f)
                now = to;
        };
        glide (bendNow, bend);
        glide (detuneNow, s.detune);
        glide (ageNow, s.age);
        fresh = false;

        const bool look = looks == 0;
        looks = (looks + 1) % lookEvery;
        const bool sameTime = s.offset < 0.5, sameNote = sameTime && s.detune < 0.0005f && detuneNow < 0.0005f;
        const double seconds = (double) memory.now() / sr;
        const float wander = 0.1f * ageNow * ageNow; // semitones
        for (int k = 0; k < numVoices; ++k)
        {
            auto& v = voices[(size_t) k];
            const bool right = (k & 1) != 0, plain = k >= leftPlain, same = plain ? sameTime : sameNote;
            if (right)
            {
                if (! same && ! v.parting && v.apart <= 0.0f)
                    v.head.takeOver (voices[(size_t) k - 1].head); // from here on it goes its own way
                v.parting = ! same;
                if (v.parting)
                    v.apart = 1.0f;
                if (v.apart <= 0.0f)
                {
                    v.cents.store (voices[(size_t) k - 1].cents.load (std::memory_order_relaxed), std::memory_order_relaxed);
                    continue;
                }
            }
            dsp::Splicer::Wish w;
            w.delay = s.delay + (right ? s.offset : 0.0);
            w.window = s.window;
            w.side = same ? 2 : right ? 1 : 0;
            w.quiet = std::max (1.0e-5f, 0.01f * loud);
            if (! plain)
            {
                float semitones = bendNow + (right ? -detuneNow : detuneNow);
                if (wander > 0.0f)
                    semitones += wander * dsp::driftAt (0.8 * seconds + (right && ! same ? 7001.3 : 0.0));
                w.speed = std::exp2 ((double) semitones / 12.0);
                w.age = ageNow;
                v.cents.store (100.0f * semitones, std::memory_order_relaxed);
            }
            v.head.plan (memory, w, look);
        }
        // The plain heads are only read while Climb is off, or on its way.
        plainPlays = ! pb (climb) || climbNow.now < 1.0f;
        planned = memory.now();
    }

    /** What the left and the right one of a pair play now. */
    Four play (int left) noexcept
    {
        const auto& a = voices[(size_t) left];
        auto& b = voices[(size_t) left + 1];
        const Four x = a.head.read (memory, planned, within);
        if (b.apart <= 0.0f)
            return x;
        const Four y = b.head.read (memory, planned, within);
        float xl, xr, yl, yr;
        x.store (xl, xr);
        y.store (yl, yr);
        if (! b.parting)
            b.apart = std::max (0.0f, b.apart - together);
        return { xl, xr + b.apart * (yr - xr) };
    }

    void goOn() noexcept
    {
        within = 0;
        for (auto& v : voices)
            v.head.advance (step);
    }

    double sr = 48000.0;
    dsp::SoundMemory memory;
    std::array<Voice, numVoices> voices;
    dsp::CutFilter bottom, top;
    dsp::Switch lowOn, highOn;
    dsp::Glide feedbackNow, widthNow, wetNow, dryNow, climbNow;
    dsp::PlayingLevel playing;
    dsp::Noise hiss;
    std::int64_t planned = 0;
    float bendNow = 0.0f, detuneNow = 0.0f, ageNow = 0.0f, turn = 1.0f, letGo = 0.0f, noiseFall = 0.0f, together = 0.0f;
    float guard = 1.0f, peak = 0.0f, loud = 0.0f, hissLevel = 0.0f;
    int within = 0, looks = 0, lookEvery = 15;
    bool fresh = true, plainPlays = false;
    std::atomic<float> echoMs { 20.0f };
};

} // namespace afax
