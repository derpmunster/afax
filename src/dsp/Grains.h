#pragma once

#include "ColourMover.h"
#include "HitFinder.h"
#include "LoudnessMatch.h"
#include "WaveMarks.h"

namespace afax::dsp
{

/** Takes a sound apart into grains, short pieces with soft edges, and puts them back together at
    another pitch. There are three ways to cut:

    Voice    one grain for each wave of the note. Closer together they make a higher note, played
             faster a smaller singer, so the two can go separate ways. Breath and S sounds have no
             note and stay where they are.
    Drums    pieces that start right at each hit, so every attack stays whole and in time.
    Texture  long grains that overlap by half, each picked where it fits the one before it best.

    In Voice and Texture the sound keeps its colour when the pitch moves. Drums that go up get smaller
    too, like drums do.

    With nothing turned up the sound comes out untouched, `getLatencySamples()` later. Spread adds a
    second voice, a little later and out of tune, to one side as it is and to the other upside down:
    in mono it is gone and nothing else has changed. The result is as loud as what went in. */
class GrainShifter
{
public:
    enum class Mode { voice, drums, texture };
    enum class Melody { own, nearest, one };

    struct Settings
    {
        Mode mode = Mode::voice;
        float pitch = 0.0f;   // semitones
        float size = 0.0f;    // semitones the resonances go up: 12 is a singer, a drum or a guitar half as big
        float grainMs = 0.0f; // 0: as long as suits the sound
        float scatter = 0.0f; // 0..1, how far back a grain may come from
        bool keepsBeat = false; // drums: Scatter leaves the kicks and snares that carry the beat where they are
        float spread = 0.0f;  // 0..1, how much of the second voice is on the sides
        bool freeze = false;  // holds the sound, or the first one that comes if it is quiet; drums repeat the last hit in time
        Melody melody = Melody::own; // Voice only, like the next two
        float note = 60.0f;          // the note Melody::one sings
        float glideMs = 0.0f;        // how slowly it gets to a note that isn't its own
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        late = juce::roundToInt (0.040 * sampleRate);
        lead = 0.002 * sampleRate;
        rise = (float) std::pow (10.0, 0.05 * 800.0 * chunk / sampleRate); // 800 dB in a second
        live.prepare (sampleRate, 2.5);
        kept.prepare (sampleRate, 2.0);
        marks.prepare (sampleRate);
        hits.prepare (sampleRate);
        colour.prepare (sampleRate, 1.5);
        match.prepare (sampleRate, 1.5f);
        coarseStep = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        coarseDue.set (coarseStep);
        soften.setup (false, sampleRate, 1800.0f, 4);
        edges.setup (true, sampleRate, 160.0f, 2); // lows stay in the middle
        coarse.assign ((size_t) (coarseSize + coarseMargin), 0.0f);
        pieces.assign ((size_t) (2 * finest + 2 * coarseStep + 32), 0.0f);
        levels.assign ((size_t) (levelSize), 0.0f);
        levelFall = 1.0f - std::exp (-(float) chunk / (0.006f * (float) sampleRate));
        peaks.assign ((size_t) juce::roundToInt (0.013 * sampleRate / chunk), 0.0f);
        reset();
    }

    void release()
    {
        live.release();
        kept.release();
        colour.release();
        marks.release();
        coarse = {};
        pieces = {};
        levels = {};
        peaks = {};
    }

    void reset() noexcept
    {
        live.clear();
        kept.clear();
        marks.reset();
        hits.reset();
        judged = {};
        numJudged = 0;
        colour.reset();
        match.reset();
        gain = gainTo = 1.0f;
        soften.reset();
        coarseDue.reset();
        edges.reset();
        std::fill (coarse.begin(), coarse.end(), 0.0f);
        std::fill (levels.begin(), levels.end(), 0.0f);
        std::fill (peaks.begin(), peaks.end(), 0.0f);
        level = peak = 0.0f;
        sounding = waited = 0;
        noteIn = noteOut = 0.0f;
        numLogged.store (0);
        clock.store (0.0);
        for (auto& s : streams)
            s = {};
        streams[1].rng.state = 0x51ed270bu;
        streams[0].behind = late;
        streams[1].behind = late + 0.014 * sr;
        doubled = false;
        sides = sidesTo = 0.0f;
        frozen = false;
        keptUntil = 0.0;
        first = true;
    }

    int getLatencySamples() const noexcept { return late; }

    /** The host's tempo, and its song position in quarter notes where the next sample is. */
    void setBeat (double bpm, double beats) noexcept
    {
        pulse = 60.0 * sr / juce::jlimit (20.0, 999.0, bpm);
        firstBeat = (double) live.now() - beats * pulse;
        while (pulse > sr * 60.0 / 90.0) // in a slow song people nod twice as often as the host counts
            pulse *= 0.5;
    }

    void process (float* left, float* right, int n, const Settings& settings) noexcept
    {
        int done = 0;
        while (done < n)
        {
            const int within = (int) (live.now() % chunk);
            if (within == 0)
                plan (settings);
            const int k = std::min (n - done, chunk - within);
            const std::int64_t start = live.now();
            for (int i = 0; i < k; ++i)
                listen (left[done + i], right[done + i], start + i);
            std::fill (left + done, left + done + k, 0.0f);
            std::fill (right + done, right + done + k, 0.0f);
            for (auto& g : streams[0].grains)
                if (g.on)
                    play (g, left + done, right + done, k, start);
            if (doubled)
                addSides (left + done, right + done, k, start);
            const float is = now.mode == Mode::voice ? 0.0f : now.pitch, wanted = now.mode == Mode::voice ? 0.0f : now.mode == Mode::drums ? now.pitch + now.size : now.size;
            colour.process (left + done, right + done, k, placeHeard ((double) start), is, wanted);
            even (left + done, right + done, k, start);
            done += k;
        }
        clock.store ((double) live.now() / sr, std::memory_order_relaxed);
    }

    /** `n` samples of silence that the effect rested through, once everything in here is silent. The pieces are cut as ever,
        because where one starts depends on those before it, but nobody plays them. */
    void rest (int n, const Settings& settings) noexcept
    {
        for (int k = 0; n > 0; n -= k)
        {
            const std::int64_t start = live.now();
            const int within = (int) (start % chunk);
            if (within == 0)
                plan (settings);
            k = std::min (n, chunk - within);
            if (now.mode == Mode::voice)
                marks.rest (start, k);
            else
                hits.rest (start, k);
            colour.rest (k);
            live.rest (k);
            for (auto& s : streams)
                for (auto& g : s.grains)
                    g.on = g.on && ! g.isOver (live.now());
        }
        clock.store ((double) live.now() / sr, std::memory_order_relaxed);
    }

    /** The note that comes in and the note that goes out right now, in Hz. 0: there is none. */
    float getNoteIn() const noexcept { return noteIn; }
    float getNoteOut() const noexcept { return noteOut; }
    bool isFrozen() const noexcept { return frozen; }

    /** How much of the sound that came in still is in the one that goes out: 1 at rest, 0 for another note. */
    float getLikeness() const noexcept
    {
        return resting() ? 1.0f : match.getLikeness (juce::exactlyEqual (now.pitch, 0.0f) && now.melody == Melody::own && ! frozen ? 0.7f : 0.0f);
    }

    /** One piece in Drums and Texture, for a picture of them: when it began, on the clock below, and how
        much further back it was taken from than usual. Both in seconds. */
    struct Piece
    {
        double start = 0.0;
        float back = 0.0f;
        bool onHit = false;
    };

    /** Copies the newest pieces, oldest first, and returns how many there were. Any thread. */
    int readPieces (Piece* dest, int wanted) const noexcept
    {
        const auto end = numLogged.load (std::memory_order_acquire);
        const auto n = std::min ({ end, (unsigned) wanted, (unsigned) log.size() - 8u }); // the oldest may be written over right now
        for (unsigned k = 0; k < n; ++k)
        {
            const auto& e = log[(end - n + k) % log.size()];
            dest[k] = { e.start.load (std::memory_order_relaxed), e.back.load (std::memory_order_relaxed), e.onHit.load (std::memory_order_relaxed) };
        }
        return (int) n;
    }
    /** How much sound has been played, in seconds. Any thread. */
    double getClock() const noexcept { return clock.load (std::memory_order_relaxed); }

    // for the tests
    const WaveMarks& getMarks() const noexcept { return marks; }
    const HitFinder& getHits() const noexcept { return hits; }

private:
    static constexpr int chunk = 32;
    static constexpr double openEnd = 1.0e15;

    struct Grain
    {
        bool on = false, fromKept = false;
        double start = 0.0, end = 0.0;    // when it sounds
        double origin = 0.0, place = 0.0; // at the time `origin` it plays what is at `place`
        double speed = 1.0;
        float fadeIn = 1.0f, fadeOut = 1.0f;
        float likeIn = 1.0f, likeOut = 1.0f; // how alike the grains are that fade into each other: 0 not at all, 1 the same
        double stop = openEnd;               // it is taken away before its time, whatever else it does
        float stopFade = 1.0f;
        float gain = 1.0f, gainTo = 1.0f; // over the next chunk
        int filter = 0;

        double placeAt (double time) const noexcept { return place + (time - origin) * speed; }
        bool isOver (std::int64_t time) const noexcept { return (double) time >= std::min (end, stop); }
    };

    /** One voice: the sound itself, or its double on the sides. */
    struct Stream
    {
        std::array<Grain, 24> grains {};
        double behind = 0.0;     // how much later than what comes in it plays
        int latest = -1;         // the newest grain
        double next = 0.0;       // when the next one starts; in Voice when its middle sounds
        std::int64_t mark = 0;   // Voice: the wave in the newest grain
        bool following = true;   // Voice: every wave stays where it is
        double held = 0.0, holdUntil = -1.0;
        WaveMarks::Mark choice;  // Voice: what the next grain plays if that isn't the wave itself
        bool chosen = false;
        std::int64_t waves = 0;
        float bend = 0.0f;       // Voice: semitones between the singer's own note and what comes out
        int lastPick = -1;
        std::int64_t hit = 0;    // Drums: the next hit to start on
        double shift = 0.0;      // Drums: how much earlier the hit that plays instead lies
        float swap = 1.0f;       // Drums: how loud it plays
        Noise rng;
    };

    /** Brings the level back to that of the sound that came in. */
    void even (float* left, float* right, int n, std::int64_t start) noexcept
    {
        match.listen (live.run (0, start - late), live.run (1, start - late), left, right, n);
        for (int i = 0; i < n; ++i)
        {
            const float g = gain + (gainTo - gain) * ((float) (start % chunk) + (float) i + 1.0f) / (float) chunk;
            left[i] *= g;
            right[i] *= g;
        }
    }

    /** Which place of the sound that came in is to be heard at a time. */
    double placeHeard (double time) const noexcept
    {
        if (! frozen)
            return time - late;
        if (now.mode != Mode::drums)
            return keptPlace;
        const double length = rollStep(), along = time - late - rollPlace;
        return rollPlace + along - length * std::floor (along / length);
    }

    double rollStep() const noexcept { return now.grainMs > 0.0f ? std::max (0.015, now.grainMs * 0.001) * sr : rollLength; }

    void listen (float l, float r, std::int64_t place) noexcept
    {
        live.push (l, r);
        if (frozen && place < keptUntil)
            kept.push (l, r);
        const float mono = 0.5f * (l + r);
        if (now.mode == Mode::voice)
            marks.listen (mono, place);
        else
        {
            hits.listen (mono, place);
            colour.listen (mono, place, ! frozen || place < keptUntil);
        }
        const float low = soften.process (mono, 0);
        if (coarseDue (place))
        {
            const auto k = (place / coarseStep) & (coarseSize - 1);
            coarse[(size_t) k] = low;
            if (k < coarseMargin)
                coarse[(size_t) (k + coarseSize)] = low;
        }
        peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
        if ((place + 1) % chunk == 0)
            keepLevel (place / chunk);
    }

    /** How loud it is, chunk by chunk: the highest peak of the last 13 ms, which even the slow waves of
        a kick hold steady, falling softly. */
    void keepLevel (std::int64_t number) noexcept
    {
        peaks[(size_t) (number % (std::int64_t) peaks.size())] = peak;
        peak = 0.0f;
        const float loud = *std::max_element (peaks.begin(), peaks.end());
        level = loud > level ? loud : level + (loud - level) * levelFall;
        levels[(size_t) (number & (levelSize - 1))] = level;
        sounding = juce::jlimit (0, juce::roundToInt (0.4 * sr / chunk), sounding + (level > 0.001f ? 1 : -1));
    }

    //==============================================================================
    /** Decides what starts within the next chunk. */
    void plan (const Settings& s) noexcept
    {
        const auto before = now;
        now = s;
        const float ease = first ? 1.0f : 1.0f - std::exp (-(float) chunk / (0.012f * (float) sr));
        now.pitch = before.pitch + ease * (s.pitch - before.pitch);
        now.size = before.size + ease * (s.size - before.size);
        if (std::abs (now.pitch - s.pitch) < 0.002f)
            now.pitch = s.pitch;
        if (std::abs (now.size - s.size) < 0.002f)
            now.size = s.size;

        hits.setJump (now.mode == Mode::drums ? 6.0f : 9.0f);
        if (now.mode != Mode::voice)
            noteIn = noteOut = 0.0f;

        const double from = (double) live.now(), end = from + chunk;
        for (; numJudged < hits.numHits() && hits.get (numJudged).place + HitFinder::heard * sr + chunk < from; ++numJudged)
            judge (numJudged);
        if (first)
        {
            for (auto& stream : streams)
                stream.next = now.mode == Mode::voice ? (double) late : from;
            first = false;
        }
        if (now.freeze == frozen)
            waited = 0;
        else if (frozen || (somethingToHold (from - late) && ! stillOpening (from - late)))
            setFrozen (now.freeze, from);
        else
            waited = sounding > 0 ? waited + 1 : 1;
        if (now.mode != before.mode)
        {
            takeOver (from);
            if (frozen) // hold on to the same moment
                keep (keptPlace);
        }

        gain = gainTo;
        using Held = LoudnessMatch::Held;
        gainTo = match.update (chunk, ! frozen ? Held::nothing : now.mode == Mode::drums ? Held::gain : Held::loudness, resting());
        sides = sidesTo;
        sidesTo += ease * (0.9f * s.spread - sidesTo);
        if (s.spread < 0.001f && sidesTo < 0.001f)
            sidesTo = 0.0f;
        const bool before2 = doubled;
        doubled = sides + sidesTo > 0.0f;
        if (doubled && ! before2)
        {
            auto& second = streams[1];
            for (auto& g : second.grains)
                g.on = false;
            begin (second, from);
            if (now.mode == Mode::voice)
                second.next = from + 0.010 * sr;
            edges.reset();
        }

        for (auto& stream : streams)
        {
            if (&stream == &streams[1] && ! doubled)
                break;
            if (now.mode == Mode::voice)
                planVoice (stream, end);
            else if (frozen && now.mode == Mode::drums)
                planRoll (stream, end);
            else
                planPieces (stream, from, end);
            follow (stream, from);
        }
    }

    bool isDouble (const Stream& s) const noexcept { return &s == &streams[1]; }

    void begin (Stream& s, double time) noexcept
    {
        s.latest = -1;
        s.next = time;
        s.following = false;
        s.hit = hits.numHits();
        s.shift = 0.0;
        s.swap = 1.0f;
        s.holdUntil = -1.0;
        s.chosen = false;
    }

    /** Nothing is turned up. */
    bool resting() const noexcept
    {
        return juce::exactlyEqual (now.pitch, 0.0f) && juce::exactlyEqual (now.size, 0.0f) && now.scatter < 0.001f && ! frozen && sides + sidesTo < 0.001f
            && (now.mode != Mode::voice || (now.grainMs < 0.01f && now.melody == Melody::own));
    }

    /** Everything that plays fades out, and the streams start afresh. */
    void takeOver (double time) noexcept
    {
        const double fade = 0.010 * sr;
        for (auto& s : streams)
        {
            for (auto& g : s.grains)
                stop (g, time, fade);
            begin (s, time);
        }
        colour.forget();
        if (now.mode == Mode::voice && ! marksRunning())
            marks.reset();
    }

    bool marksRunning() const noexcept { return marks.newest().place > (double) live.now() - 0.5 * sr; }

    /** The double is up to 14 cents sharp, more and less over time. */
    double detune (const Stream& s) const noexcept
    {
        return isDouble (s) ? now.spread * (0.08 + 0.06 * driftAt ((double) live.now() / sr * 0.6)) : 0.0;
    }
    static double ratio (double semitones) noexcept { return std::exp2 (semitones / 12.0); }

    void start (Stream& s, const Grain& g) noexcept
    {
        size_t k = 0;
        for (size_t j = 0; j < s.grains.size() && s.grains[k].on; ++j) // a free one, or else the one that ends first
            if (! s.grains[j].on || std::min (s.grains[j].end, s.grains[j].stop) < std::min (s.grains[k].end, s.grains[k].stop))
                k = j;
        s.grains[k] = g;
        s.grains[k].on = true;
        s.latest = (int) k;
    }

    void note (const Stream& s, const Grain& g, bool onHit) noexcept
    {
        if (isDouble (s))
            return;
        const auto n = numLogged.load (std::memory_order_relaxed);
        auto& e = log[n % log.size()];
        e.start.store (g.start / sr, std::memory_order_relaxed);
        e.back.store ((float) (std::max (0.0, (g.fromKept ? keptPlace : g.start - late) - g.place) / sr), std::memory_order_relaxed);
        e.onHit.store (onHit, std::memory_order_relaxed);
        numLogged.store (n + 1, std::memory_order_release);
    }

    Grain* latestOf (Stream& s) noexcept { return s.latest >= 0 && s.grains[(size_t) s.latest].on ? &s.grains[(size_t) s.latest] : nullptr; }

    //==============================================================================
    void planVoice (Stream& s, double end) noexcept
    {
        const float hold = now.grainMs * 0.001f * (float) sr;
        const bool plain = ! frozen && now.scatter < 0.001f && hold < 1.0f;
        for (int guard = 0; guard < 64; ++guard)
        {
            WaveMarks::Mark tune;  // sets the rhythm of the waves
            WaveMarks::Mark sound; // is what they sound like
            double before;
            std::int64_t number = s.mark;
            if (s.following && plain)
            {
                // Every wave stays where it lay, so the sound comes out untouched.
                marks.reach (live, marks.get (s.mark).place + 1.0);
                if (s.mark + 1 >= marks.numMarks())
                    return;
                number = s.mark + 1;
                sound = tune = marks.get (number);
                before = sound.place - marks.get (std::max (marks.oldest(), number - 1)).place;
                s.next = sound.place + s.behind;
            }
            else
            {
                stopFollowing (s);
                const double aim = s.next - s.behind;
                marks.reach (live, aim + 0.001 * sr);
                tune = frozen ? heldNote (s, aim) : waveNear (aim, number);
                // As late as possible, when the wave is known, but before the longest one would have to start.
                if (plain && s.next - 2.0 * std::max (tune.period, 0.002f * (float) sr) > end)
                    return;
                if (! plain && ! s.chosen)
                {
                    if (s.next - 1.1 * sr / WaveMarks::lowestHz / std::min (1.0, ratio (now.size)) > end)
                        return;
                    s.choice = pick (s, aim, tune, hold);
                    s.chosen = true;
                }
                sound = plain ? tune : s.choice;
                before = sound.period;
            }
            const double size = ratio (sound.note ? now.size : 0.5f * now.size); // an S moves half as far
            before = std::max (8.0, before) / size;
            if (s.next - before > end)
                return;
            s.chosen = false;
            ++s.waves;

            const double step = tune.note ? stepFor (s, tune) : (double) tune.period;
            if (s.latest < 0 && s.next - before < end - chunk) // too late for this one
            {
                s.mark = number;
                s.following = false;
                s.next += step;
                continue;
            }
            Grain g;
            g.fromKept = frozen;
            g.origin = s.next;
            g.place = sound.place;
            g.speed = size;
            g.filter = SoundMemory::filterFor (size);
            // After a change of note a long wave may be due before there was time for it: then it comes in quicker.
            g.start = std::max (s.next - before, end - chunk);
            g.fadeIn = (float) std::max (s.next - g.start, std::min (before, 0.001 * sr));
            g.fadeOut = (float) (sound.period / size);
            g.end = s.next + g.fadeOut;
            g.gain = tune.note || ! plain ? std::min (1.5f, std::sqrt ((float) (step * size / sound.period)))
                                          : std::sqrt ((float) size) * (1.0f + 0.155f * std::min (1.0f, 0.5f * (float) std::abs (now.size)));
            if (! plain && ! frozen) // a held wave is as loud as the voice is now; far back is far back
                g.gain *= juce::jlimit (0.1f, 3.0f, std::pow ((tune.level + 1.0e-5f) / (sound.level + 1.0e-5f), 1.0f - now.scatter));
            g.gainTo = g.gain;
            if (s.following && plain)
                if (auto* last = latestOf (s); last != nullptr && last->end - last->fadeOut >= end - chunk - 1.0)
                {
                    const auto length = (float) ((sound.place - marks.get (s.mark).place) / last->speed);
                    last->fadeOut = length;
                    last->end = last->origin + length;
                }
            start (s, g);
            if (! isDouble (s))
            {
                noteIn = tune.note ? (float) sr / tune.period : 0.0f;
                noteOut = tune.note ? (float) (sr / step) : 0.0f;
            }

            s.mark = number;
            const bool still = plain && std::abs (step - tune.period) < 0.0003 * tune.period;
            if (plain && (! tune.note || (still && s.following)))
            {
                s.following = true;
                continue;
            }
            s.following = false;
            s.next += step;
            if (still) // slide back to where the waves lay
            {
                marks.reach (live, s.next - s.behind + 0.001 * sr);
                std::int64_t to = 0;
                const double off = waveNear (s.next - s.behind, to).place + s.behind - s.next;
                s.following = std::abs (off) < 0.02 * step && to < marks.numMarks();
                if (s.following)
                    s.mark = to - 1;
                else
                    s.next += juce::jlimit (-0.02 * step, 0.02 * step, off);
            }
        }
    }

    /** From here on the waves come when they are due, not where they lay. */
    void stopFollowing (Stream& s) noexcept
    {
        if (s.following)
            s.next += marks.get (s.mark).period; // the wave at `next` plays already
        s.following = false;
    }

    /** The wave at a place, or what it will most likely be if it hasn't come in completely. */
    WaveMarks::Mark waveNear (double place, std::int64_t& number) const noexcept
    {
        number = marks.nearest (place);
        if (number < marks.numMarks() - 1)
            return marks.get (number);
        const auto steps = std::max<std::int64_t> (0, std::llround ((place - marks.newest().place) / std::max (1.0f, marks.newest().period)));
        number += steps;
        return marks.expected (steps);
    }

    /** How long after this wave the next one comes. */
    double stepFor (Stream& s, const WaveMarks::Mark& tune) noexcept
    {
        double semitones = now.pitch + detune (s);
        if (now.melody != Melody::own)
        {
            const float sung = 69.0f + 12.0f * std::log2 ((float) sr / (tune.period * 440.0f));
            const float wanted = (now.melody == Melody::one ? now.note : std::round (sung)) - sung;
            const float pace = now.glideMs < 1.0f ? 1.0f : 1.0f - std::exp (-1000.0f * tune.period / (now.glideMs * (float) sr));
            s.bend += pace * (wanted - s.bend);
            semitones += s.bend;
        }
        return tune.period / juce::jlimit (0.125, 8.0, ratio (semitones));
    }

    /** What a frozen voice sings. A note that never moves sounds like a machine. */
    WaveMarks::Mark heldNote (const Stream& s, double time) const noexcept
    {
        auto tune = keptMarks[0];
        tune.period *= 1.0f + (tune.note ? 0.0025f * driftAt (time / sr * 3.1 + (isDouble (s) ? 50.0 : 0.0)) : 0.3f * randomAt (s.waves));
        return tune;
    }

    /** Another wave to play instead: one that is held, scattered or frozen. */
    WaveMarks::Mark pick (Stream& s, double aim, const WaveMarks::Mark& tune, float hold) noexcept
    {
        if (frozen)
        {
            int k = (int) (0.5f * (s.rng.next() + 1.0f) * (float) numKept) % numKept;
            if (k == s.lastPick)
                k = (k + 1) % numKept;
            s.lastPick = k;
            return keptMarks[(size_t) k];
        }
        const auto& last = marks.get (marks.nearest (s.held)); // no word may start with the silence before it
        if (aim >= s.holdUntil || aim < s.holdUntil - 2.0 * hold - 1.0 || last.note != tune.note || tune.level > 2.5f * last.level + 1.0e-5f)
        {
            const float share = 0.5f * (s.rng.next() + 1.0f);
            s.held = aim - now.scatter * now.scatter * share * 0.8 * sr;
            s.holdUntil = aim + hold;
        }
        std::int64_t k = marks.nearest (std::max (s.held, marks.get (marks.oldest()).place));
        if (! marks.get (k).note) // the same bit of noise over and over would hum
        {
            const auto other = juce::jlimit (marks.oldest(), marks.numMarks() - 1, k + (std::int64_t) (4.0f * s.rng.next()));
            if (! marks.get (other).note)
                k = other;
        }
        return marks.get (k);
    }

    //==============================================================================
    /** One endless piece that is exactly `late` behind: nothing to do. */
    bool plainNow (const Stream& s) const noexcept
    {
        return ! frozen && std::abs (now.pitch + detune (s)) < 0.004 && now.scatter < 0.001f;
    }

    void playPlain (Stream& s, double from, double fade) noexcept
    {
        auto* last = latestOf (s);
        if (last != nullptr && last->end >= openEnd && juce::exactlyEqual (last->speed, 1.0) && std::abs (last->placeAt (from) - (from - s.behind)) < 1.0e-6)
            return;
        Grain g;
        g.origin = g.start = std::max (from, s.next);
        g.place = g.origin - s.behind;
        g.fadeIn = (float) fade;
        g.end = openEnd;
        leave (s, g.origin, fade);
        start (s, g);
        note (s, g, false);
        s.next = g.origin;
    }

    /** What plays now ends with a fade that starts at `time`. */
    void leave (Stream& s, double time, double fade, float like = 1.0f) noexcept
    {
        for (auto& g : s.grains)
            if (g.on && g.end >= openEnd)
            {
                g.end = time + fade;
                g.fadeOut = (float) fade;
                g.likeOut = like;
            }
            else
                stop (g, time, fade);
    }

    static void stop (Grain& g, double time, double fade) noexcept
    {
        if (g.on && std::min (g.end, g.stop) > time + fade)
        {
            g.stop = time + fade;
            g.stopFade = (float) fade;
        }
    }

    /** Drums and Texture: one piece after the other, `hop` apart, each fading in over the end of the
        one before it. A hit always starts a new piece, right on time and with its attack whole. */
    void planPieces (Stream& s, double from, double end) noexcept
    {
        const bool soft = now.mode != Mode::drums || frozen;
        if (plainNow (s))
        {
            s.hit = hits.numHits();
            s.shift = 0.0;
            s.swap = 1.0f;
            playPlain (s, from, (soft ? 0.015 : 0.008) * sr);
            return;
        }
        const double speed = ratio (now.pitch + detune (s));
        // Nobody can play faster than the sound comes in, so high grains are short or a little late.
        const double most = 2.0 * (late - margin) / std::max (0.001, speed - 1.0);
        double length = now.grainMs > 0.0f ? now.grainMs * 0.001 * sr : soft ? juce::jlimit (0.040 * sr, 0.070 * sr, most) : 0.060 * sr;
        length = juce::jlimit (0.008 * sr, sr / std::max (1.0, speed), length);
        const double fade = soft ? 0.5 * length : std::min (0.5 * length, 0.007 * sr), hop = soft ? fade : length;
        for (int guard = 0; guard < 16; ++guard)
        {
            if (startOnHit (s, from, end, speed))
                continue;
            const auto* last = latestOf (s);
            // The next hit has come in but its time hasn't: what plays until then has to stop short of it.
            const bool hitAhead = usesHits() && s.shift < 1.0 && s.hit < hits.numHits();
            const double wall = hitAhead ? hits.get (s.hit).place - lead : 1.0e15, due = wall + s.behind;
            const double time = std::max (from, s.next);
            const double quick = std::min (fade, 0.004 * sr);
            const double until = std::min (end + quick, due + lead);
            const bool runsOut = last != nullptr && last->start < from && ! last->fromKept
                                 && last->placeAt (until) > std::min (until - margin, wall) + 1.0;
            if (last != nullptr && time >= end && ! runsOut)
                return;

            Grain g;
            g.speed = speed;
            g.filter = SoundMemory::filterFor (speed);
            g.origin = g.start = runsOut ? from : time;
            g.end = openEnd;
            g.fromKept = frozen;
            const double over = runsOut ? quick : fade, lasts = std::min (hop + fade, due + lead - g.start);
            const float back = 0.5f * (s.rng.next() + 1.0f);
            double place, newest;
            if (frozen)
            {
                newest = keptPlace + late - margin - speed * lasts;
                place = keptPlace - 0.5 * speed * lasts - back * (0.06 + 0.8 * now.scatter) * sr;
            }
            else
            {
                newest = std::min (g.start + lasts * (1.0 - speed) - margin, hitAhead ? wall - speed * lasts : 1.0e15);
                place = g.start - s.behind - s.shift - 0.5 * (speed - 1.0) * (hop + fade);
                if (soft)
                    place -= now.scatter * now.scatter * back * 0.8 * sr;
            }
            const double range = (soft ? 0.025 : 0.0125) * sr;
            place = std::min (place, soft && speed > 1.0 ? newest - 0.5 * range : newest);
            // Not the attack of the last hit once more.
            const double lastHit = usesHits() && s.hit > 0 ? hits.get (s.hit - 1).place - s.shift + 0.005 * sr : -1.0e15;
            place = std::max (place, lastHit);
            if (last != nullptr && last->fromKept == g.fromKept)
            {
                const auto found = fit (last->placeAt (g.start), place, range, std::max (place, newest), std::min (0.035 * sr, speed * std::max (over, 0.010 * sr)), g.fromKept);
                place = std::max (lastHit, found.place);
                g.likeIn = found.like;
            }
            g.place = place;
            g.gain = g.gainTo = gainFor (s, g, g.start);
            g.fadeIn = (float) over;
            leave (s, g.start, over, g.likeIn);
            start (s, g);
            note (s, g, false);
            s.next = g.start + hop;
        }
    }

    bool usesHits() const noexcept { return ! frozen && (now.mode == Mode::drums || now.scatter < 0.001f); }

    /** Starts a piece on the next hit if its time has come. */
    bool startOnHit (Stream& s, double from, double end, double speed) noexcept
    {
        if (! usesHits())
        {
            s.hit = hits.numHits();
            return false;
        }
        s.hit = std::max (s.hit, hits.numHits() - HitFinder::kept + 2);
        if (s.hit >= hits.numHits() || hits.get (s.hit).place - lead + s.behind >= end)
            return false;
        const auto number = s.hit++;
        const auto& h = hits.get (number);
        s.shift = 0.0;
        s.swap = 1.0f;
        if (now.mode == Mode::drums && 0.5f * (s.rng.next() + 1.0f) < now.scatter && ! (now.keepsBeat && judgedOf (number).carriesBeat)) // another hit takes its place
        {
            const auto oldest = std::max<std::int64_t> (0, number - 10);
            const auto other = oldest + (std::int64_t) (0.5f * (s.rng.next() + 1.0f) * (float) (number - oldest));
            if (other < number && hits.get (other).place > from - 2.0 * sr)
            {
                s.shift = h.place - hits.get (other).place;
                // A loud hit in place of a soft one comes down halfway.
                const auto loud = [this] (std::int64_t k) { return now.keepsBeat ? judgedOf (k).loud : levelAt (hits.get (k).place + 0.010 * sr) + 1.0e-4f; };
                s.swap = juce::jlimit (0.2f, 1.0f, std::sqrt (loud (number) / loud (other)));
            }
        }
        Grain g;
        g.speed = speed;
        g.filter = SoundMemory::filterFor (speed);
        g.origin = g.start = std::max (from, h.place - lead + s.behind);
        g.place = g.origin - s.behind - s.shift;
        g.gain = g.gainTo = s.swap;
        g.end = openEnd;
        g.fadeIn = (float) lead;
        leave (s, g.start, lead);
        start (s, g);
        note (s, g, true);
        // It plays on until it runs out of sound.
        const double lasts = speed > 1.0 ? (late - margin) / (speed - 1.0) : 1.0e15;
        const bool soft = now.mode != Mode::drums;
        const double length = now.grainMs > 0.0f ? now.grainMs * 0.001 * sr : (soft ? 0.070 : 0.060) * sr;
        s.next = g.start + std::max (lead, std::min (length, lasts) * (soft ? 0.5 : 1.0) - (soft ? 0.0 : 0.007 * sr));
        return true;
    }

    /** What a hit was like. */
    struct Judged
    {
        float loud = 0.0f;
        bool strong = false, carriesBeat = false;
    };
    Judged& judgedOf (std::int64_t number) noexcept { return judged[(size_t) (number % (std::int64_t) judged.size())]; }

    /** Tells the kicks and snares that people nod to from the hits in between. */
    void judge (std::int64_t number) noexcept
    {
        const auto& h = hits.get (number);
        auto& is = judgedOf (number);
        is.loud = levelAt (h.place + 0.010 * sr) + 1.0e-4f;
        // A kick, a snare or a tom has a body below 1.8 kHz. A hi-hat has next to none.
        float body = 0.0f;
        for (auto k = (std::int64_t) h.place / coarseStep, stop = (std::int64_t) (h.place + 0.015 * sr) / coarseStep; k < stop; ++k)
            body = std::max (body, std::abs (coarse[(size_t) (k & (coarseSize - 1))]));

        // Within a bar the strong ones are about the loudest, or for a kick, the deepest.
        float loudest = is.loud, lowest = h.lows;
        int all = 0, strong = 0;
        for (auto k = number - 1; k >= 0 && k > number - HitFinder::kept && h.place - hits.get (k).place < 4.25 * pulse; --k)
        {
            loudest = std::max (loudest, judgedOf (k).loud);
            lowest = std::max (lowest, hits.get (k).lows);
            ++all;
            strong += judgedOf (k).strong ? 1 : 0;
        }
        const bool deep = h.lows > lowest - 5.0f;
        is.strong = body > 0.25f * is.loud && is.loud > (deep ? 0.32f : 0.56f) * loudest; // 10 and 5 dB

        // Where nearly every hit is a strong one, as on bongos, the beat is what falls on the beats of the host. A drummer
        // drifts away from those by a tenth of a beat, and the next sixteenth is a quarter of one away.
        const double along = (h.place - firstBeat) / pulse;
        is.carriesBeat = is.strong && (all < 6 || 4 * strong <= 3 * all || std::abs (along - std::round (along)) < 0.17);
    }

    /** Drums while frozen: the last hit again and again, as far apart as the last two hits were or as
        long as Grain says. */
    void planRoll (Stream& s, double end) noexcept
    {
        const double length = rollStep(), speed = ratio (now.pitch + detune (s));
        const double origin = rollPlace + s.behind; // it comes round in time with this
        for (double time = origin + length * std::ceil ((end - chunk - origin) / length); time < end; time += length)
        {
            Grain g;
            g.fromKept = true;
            g.speed = speed;
            g.filter = SoundMemory::filterFor (speed);
            g.origin = g.start = time;
            g.place = rollPlace;
            g.fadeIn = (float) lead;
            // It stops before it runs into sound that came after the hit was caught.
            const double lasts = std::min (length + lead, (std::max (keptPlace + late, keptUntil) - margin - rollPlace) / speed);
            g.end = g.start + lasts;
            g.fadeOut = (float) std::min (lead, 0.5 * lasts);
            leave (s, g.start, lead);
            start (s, g);
            note (s, g, true);
            s.next = time + length;
        }
    }

    struct Fit { double place; float like; };

    /** The place near `to`, but not after `newestPlace`, where the sound fits best to what follows after `from`. */
    Fit fit (double from, double to, double range, double newestPlace, double window, bool inKept) noexcept
    {
        const auto& memory = inKept ? kept : live;
        const auto step = (double) coarseStep;
        const auto a = (std::int64_t) std::llround (from / step), b = (std::int64_t) std::llround (to / step);
        const int w = std::max (8, (int) (window / step)), r = (int) (range / step);
        const std::int64_t newest = (memory.now() - 1) / coarseStep, oldest = newest - coarseSize + 1;
        if (a < oldest || b - r < oldest)
            return { to, 0.0f };
        const int usable = (int) std::min<std::int64_t> (w, newest - a);
        if (usable < 8)
            return { to, 0.0f };
        auto piece = [this] (std::int64_t k) { return coarse.data() + (k & (coarseSize - 1)); }; // before the start there is silence
        const float *here = piece (a), *there = piece (b - r);
        float best = -1.0e9f, energy = 1.0e-9f;
        int off = 0, last = r;
        for (int i = 0; i < usable; ++i)
            energy += here[i] * here[i];
        while (last >= -r && (b + last + usable > newest || (double) (b + last) * step > newestPlace))
            --last;
        const bool silent = energy <= 1.0e-9f; // then it fits as well everywhere, and stays as close as it can
        if (silent && last >= -r)
            off = std::min (0, last);
        for (int d0 = -r; d0 <= last && ! silent; d0 += Slide::steps)
        {
            const Slide slide (here, there + r + d0, usable);
            for (int d = d0; d <= std::min (d0 + Slide::steps - 1, last); ++d)
            {
                const auto k = (size_t) (d - d0);
                const float score = slide.cross[k] / std::sqrt (energy * slide.own[k]) - 0.04f * std::abs ((float) d / (float) std::max (1, r));
                if (score > best)
                {
                    best = score;
                    off = d;
                }
            }
        }
        // To the sample, with the highs.
        const auto fineA = (std::int64_t) std::llround (from), fineB = (std::int64_t) std::llround (to) + off * coarseStep;
        const int side = coarseStep + 1, span = (int) juce::jlimit<std::int64_t> (0, std::min ((int) window, finest), memory.now() - fineA);
        float *one = pieces.data(), *two = one + finest;
        memory.mono (fineA, span, one);
        memory.mono (fineB - side, span + 2 * side, two);
        // The latest places may reach beyond the sound that has come in. There less of it is compared.
        std::array<float, Slide::steps> own;
        const auto compared = [&] (int d) { return (int) juce::jlimit<std::int64_t> (0, span, memory.now() - fineB - d); };
        std::array<float, 3> around {};
        float top = -2.0f, before = -2.0f;
        int at2 = 0;
        for (int d0 = -side; d0 <= side; d0 += Slide::steps)
        {
            const Slide slide (one, two + side + d0, span);
            const int end = std::min (d0 + Slide::steps - 1, side);
            float sum = 1.0e-9f;
            for (int d = end, i = 0; d >= d0; --d)
            {
                for (const int until = compared (d); i < until; ++i)
                    sum += one[i] * one[i];
                own[(size_t) (d - d0)] = sum;
            }
            for (int d = d0; d <= end; ++d)
            {
                const auto k = (size_t) (d - d0);
                const float m = 2.0f * slide.cross[k] / (own[k] + slide.own[k]);
                if (m > top)
                {
                    top = m;
                    at2 = d;
                    around = { before, m, m };
                }
                else if (d == at2 + 1)
                    around[2] = m;
                before = m;
            }
        }
        return { (double) (fineB + at2) + peakBetween (around[0], around[1], around[2]) + (from - (double) fineA), juce::jlimit (0.0f, 1.0f, top) };
    }

    //==============================================================================
    /** There is a hit to roll, or a sound that has been there for a moment. In Voice a word may start
        with an S: then it is worth waiting for the vowel. */
    bool somethingToHold (double heard) const noexcept
    {
        if (now.mode == Mode::drums && lastHit (heard) >= 0)
            return true;
        bool note = now.mode != Mode::voice;
        for (auto k = marks.nearest (heard); ! note && k > marks.oldest() && marks.get (k).place > heard - 0.4 * sr; --k)
            note = marks.get (k).note && marks.get (k).level > 0.001f;
        return sounding * chunk > (note ? 0.16 : 0.36) * sr;
    }

    /** Freeze was on before the sound began: a pad may open up first, for a second and a half at most. */
    bool stillOpening (double heard) const noexcept
    {
        if (waited == 0 || now.mode == Mode::drums || waited * chunk > 1.5 * sr)
            return false;
        const auto loudness = [this] (double from, double to)
        {
            float sum = 0.0f;
            for (double place = from; place < to; place += chunk)
                sum += levelAt (place);
            return sum;
        };
        return loudness (heard - 0.10 * sr, heard) > 1.12f * loudness (heard - 0.25 * sr, heard - 0.15 * sr); // 1 dB
    }

    /** The newest hit that has been heard, or -1 if there was none within a second. */
    std::int64_t lastHit (double heard) const noexcept
    {
        const auto oldest = std::max<std::int64_t> (0, hits.numHits() - HitFinder::kept);
        for (auto k = hits.numHits() - 1; k >= oldest && hits.get (k).place > heard - 1.0 * sr; --k)
            if (hits.get (k).place <= heard + lead)
                return k;
        return -1;
    }

    void setFrozen (bool on, double from) noexcept
    {
        frozen = on;
        keptUntil = 0.0;
        if (on)
        {
            keptPlace = from - late;
            kept.copy (live, live.now() - (std::int64_t) (1.1 * sr));
            keep (keptPlace);
            const bool waves = now.mode == Mode::voice;
            match.hold ((waves ? keptPlace - keptMarks[(size_t) numKept - 1].place : (0.1 + 0.8 * now.scatter) * sr) / chunk,
                        waves ? (keptPlace - keptMarks[0].place) / chunk : 0.0);
            if (now.mode == Mode::drums) // the hit rings out before it comes round for the first time
                keptUntil = rollPlace + std::max (rollLength, now.grainMs * 0.001 * sr) + margin;
        }
        for (auto& s : streams)
        {
            stopFollowing (s);
            s.chosen = false;
            s.holdUntil = -1.0;
            s.hit = hits.numHits();
            s.shift = 0.0;
            s.swap = 1.0f;
        }
    }

    /** What Freeze holds on to: `heard` is the place that played when it was switched on. */
    void keep (double heard) noexcept
    {
        if (now.mode == Mode::voice)
            keepWaves (heard);
        if (now.mode == Mode::drums)
            keepHit (heard);
    }

    /** The hit that Freeze rolls on, or the last eighth of a second if there was none. */
    void keepHit (double heard) noexcept
    {
        rollLength = 0.125 * sr;
        rollPlace = heard - rollLength;
        if (const auto k = lastHit (heard); k >= 0)
        {
            rollPlace = hits.get (k).place - lead;
            if (k > std::max<std::int64_t> (0, hits.numHits() - HitFinder::kept))
                rollLength = juce::jlimit (0.060 * sr, 0.500 * sr, hits.get (k).place - hits.get (k - 1).place);
        }
    }

    /** The waves that Freeze sings on: the newest few of a note that is still loud. */
    void keepWaves (double heard) noexcept
    {
        numKept = 0;
        auto last = marks.nearest (heard + 0.5 * late);
        while (last > marks.oldest() && marks.get (last).place + 1.1 * marks.get (last).period > (double) kept.now() - SoundMemory::reach)
            --last; // it has to be there completely
        float loudest = 0.0f;
        for (auto k = last; k > marks.oldest() && marks.get (k).place > heard - 0.4 * sr; --k)
            loudest = std::max (loudest, marks.get (k).note ? marks.get (k).level : 0.0f);
        for (auto k = last; k > marks.oldest() + 3 && marks.get (k).place > heard - 0.4 * sr && numKept == 0; --k)
        {
            const auto& m = marks.get (k);
            if (! (m.note && m.level > 0.5f * loudest && loudest > 1.0e-4f))
                continue;
            for (auto j = k; j > marks.oldest() && numKept < (int) keptMarks.size() && marks.get (j).note
                             && std::abs (marks.get (j).period / m.period - 1.0f) < 0.04f; --j)
                keptMarks[(size_t) numKept++] = marks.get (j);
            if (numKept < 3)
                numKept = 0;
        }
        for (auto k = last; numKept == 0 && k > marks.oldest(); --k) // only noise: a bit of that then
            if (marks.get (k).place <= heard)
            {
                for (auto j = k; j > marks.oldest() && numKept < (int) keptMarks.size(); --j)
                    keptMarks[(size_t) numKept++] = marks.get (j);
                break;
            }
        for (; numKept < 3; ++numKept) // nobody listened for waves until now
            keptMarks[(size_t) numKept] = { heard - 0.007 * sr * (numKept + 1), 0.005f * (float) sr, false, 0.0f };
    }

    //==============================================================================
    /** Pieces that play already follow Pitch too, and drums keep the shape of the hit. */
    void follow (Stream& s, double from) noexcept
    {
        const bool voice = now.mode == Mode::voice;
        const double speed = ratio (now.pitch + detune (s));
        for (auto& g : s.grains)
        {
            if (! g.on || g.start > from || voice)
                continue;
            const bool straight = g.end >= openEnd && juce::exactlyEqual (g.speed, 1.0) && plainNow (s);
            if (! straight && std::abs (g.speed - speed) > 1.0e-6 && ! juce::exactlyEqual (g.speed, 1.0))
            {
                g.place = g.placeAt (from);
                g.origin = from;
                g.speed = speed;
                g.filter = SoundMemory::filterFor (speed);
            }
            g.gain = g.gainTo;
            if (! g.fromKept)
                g.gainTo = std::min (gainFor (s, g, from + chunk), std::max (s.swap, g.gain * rise));
        }
    }

    /** Drums ring as long as the hit did, whatever their pitch: high pieces fade out too early and are turned up,
        low ones are turned down. But never at an attack, which a low piece gets to a little late. */
    float gainFor (const Stream& s, const Grain& g, double time) const noexcept
    {
        if (now.mode != Mode::drums || frozen)
            return 1.0f;
        const double place = g.placeAt (time), was = time - s.behind - s.shift;
        if (std::abs (place - was) < 1.0)
            return s.swap;
        const float wanted = levelAt (was) + 1.0e-4f, is = levelAt (place) + 1.0e-4f;
        const float soon = levelAt (std::min (place + lead, (double) (live.now() - chunk))) + 1.0e-4f;
        return s.swap * (wanted > is ? juce::jlimit (1.0f, 3.0f, wanted / std::max (is, soon)) : std::max (0.25f, wanted / is));
    }

    float levelAt (double place) const noexcept
    {
        const double x = place / chunk - 1.0;
        const auto k = (std::int64_t) std::floor (x);
        const auto part = (float) (x - (double) k);
        const float a = levels[(size_t) (k & (levelSize - 1))], b = levels[(size_t) ((k + 1) & (levelSize - 1))];
        return a + part * (b - a);
    }

    void play (Grain& g, float* left, float* right, int n, std::int64_t begin) const noexcept
    {
        const int from = std::max (0, (int) std::ceil (std::max (g.start - (double) begin, -1.0)));
        const int to = std::min (n, (int) std::ceil (std::min (std::min (g.end, g.stop) - (double) begin, (double) n)));
        const double coming = 1.0 / g.fadeIn, going = 1.0 / g.fadeOut, away = 1.0 / g.stopFade;
        const auto& memory = g.fromKept ? kept : live;
        const auto keptEnd = (double) (kept.now() - SoundMemory::reach);
        const float slope = (g.gainTo - g.gain) / (float) chunk;
        const auto within = (float) (begin % chunk);
        float* const both[] { left, right };
        const LeftRight out (both, 2);
        for (int i = from; i < to; ++i)
        {
            const double t = (double) (begin + i);
            const float fade = (g.gain + slope * (within + (float) i)) * share ((t - g.start) * coming, g.likeIn) * share ((g.end - t) * going, g.likeOut)
                             * share ((g.stop - t) * away, 1.0f);
            out.set (i, out[i] + fade * memory.read (std::min (g.placeAt (t), g.fromKept ? keptEnd : t - SoundMemory::reach), g.filter));
        }
        g.on = ! g.isOver (begin + n);
    }

    /** How loud a grain is `x` of the way through a fade. Two grains that have nothing in common would be
        3 dB too quiet halfway, so they get more. */
    static float share (double x, float like) noexcept
    {
        if (x >= 1.0)
            return 1.0f;
        const auto a = (float) x, y = a * a * (3.0f - 2.0f * a);
        return like < 1.0f ? y / std::sqrt (1.0f - 2.0f * (1.0f - like) * y * (1.0f - y)) : y;
    }

    /** The double: added on the left, taken away on the right. */
    void addSides (float* left, float* right, int n, std::int64_t start) noexcept
    {
        std::array<float, chunk> a {}, b {};
        for (auto& g : streams[1].grains)
            if (g.on)
                play (g, a.data(), b.data(), n, start);
        float* const both[] { left, right };
        const LeftRight out (both, 2);
        CutFilter::Both cut (edges);
        for (int i = 0; i < n; ++i)
        {
            const float much = sides + (sidesTo - sides) * ((float) (start % chunk) + (float) i) / (float) chunk;
            const float all = 1.0f / std::sqrt (1.0f + much * much);
            out.set (i, all * (out[i] + Four (much, -much) * cut.process ({ a[(size_t) i], b[(size_t) i] })));
        }
    }

    static constexpr double margin = SoundMemory::reach + 2 * chunk;
    static constexpr std::int64_t coarseSize = 32768, levelSize = 4096; // powers of two
    static constexpr std::int64_t coarseMargin = 1200; // the start again behind the end, so that every piece of up to 0.1 s lies in a row
    static constexpr int finest = 1024;                // samples to compare at the full sample rate

    double sr = 48000.0, lead = 96.0; // the fade before a hit
    float rise = 1.06f;               // how much more a piece may be turned up in the next chunk
    int late = 1920, coarseStep = 6;
    Every coarseDue;
    SoundMemory live, kept; // `kept` stands still while the sound is frozen
    WaveMarks marks;
    HitFinder hits;
    std::array<Judged, HitFinder::kept> judged {};
    std::int64_t numJudged = 0;
    double pulse = 24000.0, firstBeat = 0.0; // the beat in samples, and where the host's first one lies
    ColourMover colour;
    LoudnessMatch match;
    float gain = 1.0f, gainTo = 1.0f;
    CutFilter soften, edges;
    std::vector<float> coarse, pieces, levels, peaks;
    float level = 0.0f, peak = 0.0f, levelFall = 0.1f;
    int sounding = 0; // how many of the last chunks had a sound in them
    int waited = 0;   // how many chunks Freeze has been on without a sound to hold
    std::array<Stream, 2> streams {};
    bool doubled = false;            // the second voice is on
    float sides = 0.0f, sidesTo = 0.0f; // how loud it is, over this chunk
    Settings now;
    bool first = true, frozen = false;
    double keptPlace = 0.0, rollPlace = 0.0, rollLength = 6000.0;
    double keptUntil = 0.0; // drums: `kept` goes on listening until then
    std::array<WaveMarks::Mark, 10> keptMarks {};
    int numKept = 0;
    float noteIn = 0.0f, noteOut = 0.0f;

    // For the picture of the pieces.
    struct Entry
    {
        std::atomic<double> start { 0.0 };
        std::atomic<float> back { 0.0f };
        std::atomic<bool> onHit { false };
    };
    std::array<Entry, 512> log {};
    std::atomic<unsigned> numLogged { 0 };
    std::atomic<double> clock { 0.0 };
};

} // namespace afax::dsp
