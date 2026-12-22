#pragma once

#include "HitFinder.h"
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

    With nothing turned up the sound comes out untouched, `getLatencySamples()` later. */
class GrainShifter
{
public:
    enum class Mode { voice, drums, texture };
    enum class Melody { own, nearest, one };

    struct Settings
    {
        Mode mode = Mode::voice;
        float pitch = 0.0f;   // semitones
        float size = 0.0f;    // semitones the voice's resonances go up: 12 is a singer half as big (Voice only)
        float grainMs = 0.0f; // 0: as long as suits the sound
        float scatter = 0.0f; // 0..1, how far back a grain may come from
        float spread = 0.0f;  // 0..1, how different the two sides are
        bool freeze = false;
        Melody melody = Melody::own; // Voice only, like the next two
        float note = 60.0f;          // the note Melody::one sings
        float glideMs = 0.0f;        // how slowly it gets to a note that isn't its own
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        late = juce::roundToInt (0.040 * sampleRate);
        lead = 0.002 * sampleRate;
        live.prepare (sampleRate, 2.5);
        kept.prepare (sampleRate, 2.5);
        marks.prepare (sampleRate);
        hits.prepare (sampleRate);
        coarseStep = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        soften.setup (false, sampleRate, 1800.0f, 4);
        coarse.assign ((size_t) (coarseSize), 0.0f);
        levels.assign ((size_t) (levelSize), 0.0f);
        reset();
    }

    void release()
    {
        live.release();
        kept.release();
        coarse = {};
        levels = {};
    }

    void reset() noexcept
    {
        live.clear();
        kept.clear();
        marks.reset();
        hits.reset();
        soften.reset();
        std::fill (coarse.begin(), coarse.end(), 0.0f);
        std::fill (levels.begin(), levels.end(), 0.0f);
        level = 0.0f;
        for (auto& s : streams)
            s = {};
        streams[1].rng.state = 0x51ed270bu;
        used = 1;
        frozen = false;
        keptFrom = 0;
        first = true;
    }

    int getLatencySamples() const noexcept { return late; }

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
            for (auto& s : streams)
                for (auto& g : s.grains)
                    if (g.on)
                        play (g, left + done, right + done, k, start);
            done += k;
        }
    }

    /** The note that comes in and the note that goes out right now, in Hz. 0: there is none. */
    float getNoteIn() const noexcept { return noteIn; }
    float getNoteOut() const noexcept { return noteOut; }
    bool isFrozen() const noexcept { return frozen; }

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
        float gain = 1.0f, gainTo = 1.0f; // over the next chunk
        float left = 1.0f, right = 1.0f;
        int filter = 0;

        double placeAt (double time) const noexcept { return place + (time - origin) * speed; }
    };

    /** One side of the sound, or both while they are the same. */
    struct Stream
    {
        std::array<Grain, 24> grains {};
        int latest = -1;         // the newest grain
        double next = 0.0;       // when the next one starts; in Voice when its middle sounds
        std::int64_t mark = 0;   // Voice: the wave in the newest grain
        bool following = true;   // Voice: every wave stays where it is
        double held = 0.0, holdUntil = -1.0;
        float bend = 0.0f;       // Voice: semitones between the singer's own note and what comes out
        int lastPick = -1;
        std::int64_t hit = 0;    // Drums: the next hit to start on
        double shift = 0.0;      // Drums: how much earlier the hit that plays instead lies
        Noise rng;
    };

    void listen (float l, float r, std::int64_t place) noexcept
    {
        live.push (l, r);
        if (! frozen)
            kept.push (l, r);
        const float mono = 0.5f * (l + r);
        if (now.mode == Mode::voice)
            marks.listen (mono, place);
        else
            hits.listen (mono, place);
        const float low = soften.process (mono, 0);
        if (place % coarseStep == 0)
            coarse[(size_t) ((place / coarseStep) & (coarseSize - 1))] = low;
        const float loud = std::max (std::abs (l), std::abs (r));
        level = loud > level ? loud : level + (loud - level) * levelFall;
        if ((place + 1) % chunk == 0)
            levels[(size_t) ((place / chunk) & (levelSize - 1))] = level;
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
        levelFall = 1.0f - std::exp (-1.0f / (0.025f * (float) sr));

        const double from = (double) live.now(), end = from + chunk;
        if (first)
        {
            for (auto& stream : streams)
                stream.next = now.mode == Mode::voice ? (double) late : from;
            first = false;
        }
        if (now.freeze != frozen)
            setFrozen (now.freeze, from);
        if (now.mode != before.mode)
            takeOver (from);

        const int wanted = now.spread > 0.001f ? 2 : 1;
        if (wanted > used)
        {
            auto grains = std::array<Grain, 24> {}; // what plays now plays on, on both sides
            const auto rng = streams[1].rng;
            streams[1] = streams[0];
            streams[1].grains = grains;
            streams[1].latest = -1;
            streams[1].rng = rng;
        }
        else if (wanted < used)
            takeOver (from);
        used = wanted;

        for (int k = 0; k < used; ++k)
        {
            auto& stream = streams[(size_t) k];
            side = used == 1 ? 0.0f : (k == 0 ? -1.0f : 1.0f);
            if (now.mode == Mode::voice)
                planVoice (stream, end);
            else
                planPieces (stream, from, end);
            changeSpeed (stream, from);
        }
    }

    /** Everything that plays fades out, and the streams start afresh. */
    void takeOver (double time) noexcept
    {
        const double fade = 0.010 * sr;
        for (auto& s : streams)
        {
            for (auto& g : s.grains)
                if (g.on && g.end > time + fade)
                {
                    g.end = time + fade;
                    g.fadeOut = (float) fade;
                }
            s.latest = -1;
            s.next = time;
            s.following = false;
            s.hit = hits.numHits();
            s.shift = 0.0;
            s.holdUntil = -1.0;
        }
        if (now.mode == Mode::voice && ! marksRunning())
            marks.reset();
    }

    bool marksRunning() const noexcept { return marks.newest().place > (double) live.now() - 0.5 * sr; }

    float detune() const noexcept { return side * now.spread * 0.10f; } // semitones
    static double ratio (double semitones) noexcept { return std::exp2 (semitones / 12.0); }

    Grain* start (Stream& s, const Grain& g) noexcept
    {
        for (size_t k = 0; k < s.grains.size(); ++k)
            if (! s.grains[k].on)
            {
                s.grains[k] = g;
                s.grains[k].on = true;
                s.grains[k].left = side > 0.0f ? 0.0f : 1.0f;
                s.grains[k].right = side < 0.0f ? 0.0f : 1.0f;
                s.latest = (int) k;
                return &s.grains[k];
            }
        return nullptr;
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
                s.next = sound.place + late;
            }
            else
            {
                s.following = false;
                marks.reach (live, s.next - late + 0.001 * sr);
                tune = waveNear (s.next - late, number);
                if (s.next - 2.0 * std::max (tune.period, 0.002f * (float) sr) > end) // far off, whatever it will be
                    return;
                sound = plain ? tune : pick (s, s.next - late, tune, hold);
                before = sound.period;
            }
            const double size = ratio (sound.note ? now.size : 0.5f * now.size); // an S moves half as far
            before = std::max (8.0, before) / size;
            if (s.next - before > end)
                return;

            const double step = tune.note ? stepFor (s, tune) : (double) tune.period;
            Grain g;
            g.fromKept = frozen;
            g.origin = s.next;
            g.place = sound.place;
            g.speed = size;
            g.filter = SoundMemory::filterFor (size);
            g.start = s.next - before;
            g.fadeIn = (float) before;
            g.fadeOut = (float) (sound.period / size);
            g.end = s.next + g.fadeOut;
            g.gain = g.gainTo = tune.note || ! plain ? std::sqrt ((float) (step * size / sound.period))
                                                     : std::sqrt ((float) size) * (1.0f + 0.155f * std::min (1.0f, 0.5f * (float) std::abs (now.size)));
            if (s.following && plain)
                if (auto* last = latestOf (s))
                {
                    const auto length = (float) ((sound.place - marks.get (s.mark).place) / last->speed);
                    last->fadeOut = length;
                    last->end = last->origin + length;
                }
            start (s, g);
            if (side <= 0.0f)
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
                marks.reach (live, s.next - late + 0.001 * sr);
                std::int64_t to = 0;
                const double off = waveNear (s.next - late, to).place + late - s.next;
                s.following = std::abs (off) < 0.02 * step && to < marks.numMarks();
                if (s.following)
                    s.mark = to - 1;
                else
                    s.next += juce::jlimit (-0.02 * step, 0.02 * step, off);
            }
        }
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
        double semitones = now.pitch + detune();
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

    /** Another wave to play instead: one that is held, scattered or frozen. */
    WaveMarks::Mark pick (Stream& s, double aim, WaveMarks::Mark& tune, float hold) noexcept
    {
        if (frozen)
        {
            if (numKept == 0)
                return tune;
            int k = (int) (0.5f * (s.rng.next() + 1.0f) * (float) numKept) % numKept;
            if (k == s.lastPick)
                k = (k + 1) % numKept;
            s.lastPick = k;
            auto m = keptMarks[(size_t) k];
            tune = keptMarks[0];
            if (tune.note) // a held note that never moves sounds like a machine
                tune.period *= 1.0f + 0.0025f * driftAt (aim / sr * 3.1 + (side > 0.0f ? 50.0 : 0.0));
            else
                tune.period *= 1.0f + 0.3f * s.rng.next();
            return m;
        }
        if (aim >= s.holdUntil || aim < s.holdUntil - 2.0 * hold - 1.0)
        {
            const float far = 0.5f * (s.rng.next() + 1.0f);
            s.held = aim - now.scatter * now.scatter * far * 0.8 * sr;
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
    bool plainNow() const noexcept
    {
        return ! frozen && std::abs (now.pitch) < 0.004f && now.scatter < 0.001f && now.spread < 0.001f;
    }

    bool playPlain (Stream& s, double from, double fade) noexcept
    {
        auto* last = latestOf (s);
        if (last != nullptr && last->end >= openEnd && juce::exactlyEqual (last->speed, 1.0) && std::abs (last->placeAt (from) - (from - late)) < 1.0e-6)
            return true;
        Grain g;
        g.origin = g.start = std::max (from, s.next);
        g.place = g.origin - late;
        g.fadeIn = (float) fade;
        g.end = openEnd;
        leave (s, g.origin, fade);
        start (s, g);
        s.next = g.origin;
        return true;
    }

    /** What plays now ends with a fade that starts at `time`. */
    void leave (Stream& s, double time, double fade) noexcept
    {
        for (auto& g : s.grains)
            if (g.on && g.end > time + fade)
            {
                g.end = time + fade;
                g.fadeOut = (float) fade;
            }
    }

    /** Drums and Texture: one piece after the other, `hop` apart, each fading in over the end of the
        one before it. A hit always starts a new piece, right on time and with its attack whole. */
    void planPieces (Stream& s, double from, double end) noexcept
    {
        const bool soft = now.mode != Mode::drums || frozen;
        if (plainNow())
        {
            s.hit = hits.numHits();
            s.shift = 0.0;
            playPlain (s, from, (soft ? 0.015 : 0.008) * sr);
            return;
        }
        const double speed = ratio (now.pitch + detune());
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
            const double wall = hitAhead ? hits.get (s.hit).place - lead : 1.0e15, due = wall + late;
            const double time = std::max (from, s.next);
            const double quick = std::min (fade, 0.004 * sr);
            const bool runsOut = last != nullptr && last->placeAt (end + quick) > (last->fromKept ? 1.0e15 : std::min (end + quick - margin, wall));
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
                place = g.start - late - s.shift - 0.5 * (speed - 1.0) * (hop + fade);
                if (soft)
                    place -= (now.scatter * now.scatter * back * 0.8 + (side > 0.0f ? 0.018 * now.spread : 0.0)) * sr;
            }
            const double range = (soft ? 0.025 : 0.008) * sr;
            place = std::min (place, soft && speed > 1.0 ? newest - 0.5 * range : newest);
            // Not the attack of the last hit once more.
            const double lastHit = usesHits() && s.hit > 0 ? hits.get (s.hit - 1).place - s.shift + 0.005 * sr : -1.0e15;
            place = std::max (place, lastHit);
            if (last != nullptr && last->fromKept == g.fromKept)
                place = std::max (lastHit, fit (last->placeAt (g.start), place, range, std::max (place, newest), std::min (0.035 * sr, speed * std::max (over, 0.010 * sr)), g.fromKept));
            g.place = place;
            g.fadeIn = (float) over;
            leave (s, g.start, over);
            start (s, g);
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
        if (s.hit >= hits.numHits() || hits.get (s.hit).place - lead + late >= end)
            return false;
        const auto number = s.hit++;
        const auto& h = hits.get (number);
        s.shift = 0.0;
        if (now.mode == Mode::drums && 0.5f * (s.rng.next() + 1.0f) < now.scatter) // another hit takes its place
        {
            const auto oldest = std::max<std::int64_t> (0, number - 10);
            const auto other = oldest + (std::int64_t) (0.5f * (s.rng.next() + 1.0f) * (float) (number - oldest));
            if (other < number && hits.get (other).place > from - 2.0 * sr)
                s.shift = h.place - hits.get (other).place;
        }
        Grain g;
        g.speed = speed;
        g.filter = SoundMemory::filterFor (speed);
        g.origin = g.start = std::max (from, h.place - lead + late);
        g.place = g.origin - late - s.shift;
        g.end = openEnd;
        g.fadeIn = (float) lead;
        leave (s, g.start, lead);
        start (s, g);
        // It plays on until it runs out of sound.
        const double lasts = speed > 1.0 ? (late - margin) / (speed - 1.0) : 1.0e15;
        const bool soft = now.mode != Mode::drums;
        const double length = now.grainMs > 0.0f ? now.grainMs * 0.001 * sr : (soft ? 0.070 : 0.060) * sr;
        s.next = g.start + std::max (lead, std::min (length, lasts) * (soft ? 0.5 : 1.0) - (soft ? 0.0 : 0.007 * sr));
        return true;
    }

    /** The place near `to`, but not after `newestPlace`, where the sound fits best to what follows after `from`. */
    double fit (double from, double to, double range, double newestPlace, double window, bool inKept) const noexcept
    {
        const auto& memory = inKept ? kept : live;
        const auto step = (double) coarseStep;
        const auto a = (std::int64_t) std::llround (from / step), b = (std::int64_t) std::llround (to / step);
        const int w = std::max (8, (int) (window / step)), r = (int) (range / step);
        const std::int64_t newest = (memory.now() - 1) / coarseStep, oldest = newest - coarseSize + 1;
        if (a < oldest || b - r < oldest)
            return to;
        const int usable = (int) std::min<std::int64_t> (w, newest - a);
        if (usable < 8)
            return to;
        auto at = [this] (std::int64_t k) { return coarse[(size_t) (k & (coarseSize - 1))]; }; // before the start there is silence
        float best = -1.0e9f, energy = 1.0e-9f;
        int off = 0;
        for (int i = 0; i < usable; ++i)
            energy += at (a + i) * at (a + i);
        for (int d = -r; d <= r; ++d)
        {
            if (b + d + usable > newest || (double) (b + d) * step > newestPlace)
                break;
            float cross = 0.0f, other = 1.0e-9f;
            for (int i = 0; i < usable; ++i)
            {
                const float x = at (b + d + i);
                cross += at (a + i) * x;
                other += x * x;
            }
            const float score = cross / std::sqrt (energy * other) - 0.04f * std::abs ((float) d / (float) std::max (1, r));
            if (score > best)
            {
                best = score;
                off = d;
            }
        }
        // To the sample, with the highs.
        const auto fineA = (std::int64_t) std::llround (from), fineB = (std::int64_t) std::llround (to) + off * coarseStep;
        const int span = std::min ((int) window, 1024);
        std::array<float, 3> around {};
        float top = -2.0f, before = -2.0f;
        int at2 = 0;
        bool wantNext = false;
        for (int d = -coarseStep - 1; d <= coarseStep + 1; ++d)
        {
            float cross = 0.0f, one = 1.0e-9f, two = 1.0e-9f;
            for (int i = 0; i < span; ++i)
            {
                if (fineA + i >= memory.now() || fineB + d + i >= memory.now())
                    break;
                const float x = memory.mono (fineA + i), y = memory.mono (fineB + d + i);
                cross += x * y;
                one += x * x;
                two += y * y;
            }
            const float m = 2.0f * cross / (one + two);
            if (wantNext)
            {
                around[2] = m;
                wantNext = false;
            }
            if (m > top)
            {
                top = m;
                at2 = d;
                around = { before, m, m };
                wantNext = true;
            }
            before = m;
        }
        const float bend = around[0] - 2.0f * around[1] + around[2];
        const double part = std::abs (bend) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (around[0] - around[2]) / bend) : 0.0f;
        return (double) (fineB + at2) + part + (from - (double) fineA);
    }

    //==============================================================================
    void setFrozen (bool on, double from) noexcept
    {
        frozen = on;
        if (! on)
        {
            keptFrom = (std::int64_t) from;
            kept.follow (live);
        }
        else
        {
            keptPlace = from - late;
            numKept = 0;
            if (now.mode == Mode::voice)
                keepWaves (from - late);
        }
        for (auto& s : streams)
        {
            s.following = false;
            s.holdUntil = -1.0;
            s.hit = hits.numHits();
        }
    }

    /** The waves that Freeze sings on: the newest few of a note that is still loud. */
    void keepWaves (double heard) noexcept
    {
        const auto last = marks.nearest (heard + 0.5 * late);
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
    }

    //==============================================================================
    /** Grains that play already follow Pitch and Formant too, and drums keep the shape of the hit. */
    void changeSpeed (Stream& s, double from) noexcept
    {
        const bool voice = now.mode == Mode::voice;
        const double speed = ratio (now.pitch + detune());
        for (auto& g : s.grains)
        {
            if (! g.on || g.start > from || voice)
                continue;
            const bool straight = g.end >= openEnd && juce::exactlyEqual (g.speed, 1.0) && plainNow();
            if (! straight && std::abs (g.speed - speed) > 1.0e-6 && ! juce::exactlyEqual (g.speed, 1.0))
            {
                g.place = g.placeAt (from);
                g.origin = from;
                g.speed = speed;
                g.filter = SoundMemory::filterFor (speed);
            }
            g.gain = g.gainTo;
            if (now.mode == Mode::drums && ! frozen)
            {
                const double t = from + chunk, offset = g.placeAt (t) + s.shift - (t - late);
                g.gainTo = std::abs (offset) < 1.0 ? 1.0f
                                                   : juce::jlimit (0.25f, 3.0f, (levelAt (t - late - s.shift) + 1.0e-4f) / (levelAt (g.placeAt (t)) + 1.0e-4f));
            }
        }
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
        const int to = std::min (n, (int) std::ceil (std::min (g.end - (double) begin, (double) n)));
        const double in = 1.0 / g.fadeIn, out = 1.0 / g.fadeOut;
        const auto& memory = g.fromKept ? kept : live;
        const float slope = (g.gainTo - g.gain) / (float) chunk;
        const auto within = (float) (begin % chunk);
        for (int i = from; i < to; ++i)
        {
            const double t = (double) (begin + i);
            const auto x = (float) std::min (1.0, std::min ((t - g.start) * in, (g.end - t) * out));
            const float fade = (g.gain + slope * (within + (float) i)) * x * x * (3.0f - 2.0f * x);
            const auto v = memory.read (g.fromKept ? g.placeAt (t) : std::min (g.placeAt (t), t - SoundMemory::reach), g.filter);
            left[i] += fade * g.left * v.left;
            right[i] += fade * g.right * v.right;
        }
        g.on = (double) (begin + n) < g.end;
    }

    static constexpr double margin = SoundMemory::reach + 2 * chunk;
    static constexpr std::int64_t coarseSize = 32768, levelSize = 4096; // powers of two

    double sr = 48000.0, lead = 96.0; // the fade before a hit
    int late = 1920, coarseStep = 6;
    SoundMemory live, kept; // `kept` stands still while the sound is frozen
    WaveMarks marks;
    HitFinder hits;
    CutFilter soften;
    std::vector<float> coarse, levels;
    float level = 0.0f, levelFall = 0.001f;
    std::array<Stream, 2> streams {};
    int used = 1;
    float side = 0.0f; // of the stream that is being planned: -1 left, 1 right, 0 both
    Settings now;
    bool first = true, frozen = false;
    double keptPlace = 0.0;
    std::int64_t keptFrom = 0;
    std::array<WaveMarks::Mark, 10> keptMarks {};
    int numKept = 0;
    float noteIn = 0.0f, noteOut = 0.0f;
};

} // namespace afax::dsp
