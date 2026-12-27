#pragma once

#include "LoudnessMatch.h"
#include "Space.h"
#include "WaveMarks.h"

namespace afax::dsp
{

/** Which notes a singer means, and how far each is from them. Works wave by wave.

    The note only changes when the voice is clearly nearer to another one, and with few trills it also has to stay
    there for a moment, so that a scoop or a wide vibrato doesn't jump between two notes. */
class NoteChooser
{
public:
    static constexpr int anyNote = 0xfff;

    void reset() noexcept
    {
        note = -1;
        smooth = 0.0f;
        away = held = 0.0f;
    }

    /** `sung` in MIDI notes, `seconds` since the last call, `trills` 0..1. Returns the note. */
    int next (float sung, float seconds, int allowed, float trills) noexcept
    {
        if (note < 0)
            smooth = sung;
        smooth += (1.0f - std::exp (-seconds / 0.006f)) * (sung - smooth);
        const int wanted = nearest (smooth, allowed);
        held += seconds;
        if (note < 0 || ! isAllowed (note, allowed))
        {
            change (wanted);
            return note;
        }
        if (wanted == note)
        {
            away = 0.0f;
            return note;
        }
        // Past the middle between the two by this much, or by more than a semitone's half: then nobody can doubt it.
        const float beyond = std::abs (smooth - (float) note) - std::abs (smooth - (float) wanted);
        away = beyond > 0.5f * (1.0f - trills) ? away + seconds : 0.0f;
        if (away > 0.0f && (away >= 0.045f * (1.0f - trills) || beyond > 1.6f))
            change (wanted);
        return note;
    }

    /** How long this note has been held, in seconds. */
    float getHeld() const noexcept { return held; }
    int get() const noexcept { return note; }

    static bool isAllowed (int midi, int allowed) noexcept { return ((allowed >> (((midi % 12) + 12) % 12)) & 1) != 0; }

    /** The nearest note there is; with none switched on, every one is. */
    static int nearest (float sung, int allowed) noexcept
    {
        const int middle = (int) std::lround (sung);
        if ((allowed & anyNote) == 0)
            return middle;
        int best = middle;
        float least = 100.0f;
        for (int k = middle - 11; k <= middle + 11; ++k)
            if (const float d = std::abs (sung - (float) k); isAllowed (k, allowed) && d < least)
            {
                least = d;
                best = k;
            }
        return best;
    }

private:
    void change (int to) noexcept
    {
        note = to;
        away = held = 0.0f;
    }

    int note = -1;
    float smooth = 0.0f, away = 0.0f, held = 0.0f;
};

/** Holds one note for as long as the singer means one note, whatever the voice does around it.

    It moves on when the voice has gone somewhere else and stays there, or leaps. A slow drift, a scoop and a vibrato
    are not another note. A vibrato is told by its even swings, a few in a second: getMiddle() is the pitch without it,
    so whoever tunes by that leaves the vibrato as it was sung. */
class NoteHolder
{
public:
    void reset() noexcept { *this = {}; }

    /** A consonant: what comes next may be another note from its first wave on. */
    void newWord() noexcept { starts = true; }

    /** `sung` in MIDI notes, `seconds` since the last call. Returns the note. */
    int next (float sung, float seconds, int allowed) noexcept
    {
        time += seconds;
        held += seconds;
        word += seconds;
        if (starts)
        {
            starts = false;
            word = 0.0f;
            count = 0;
            smooth = sung;
            sliding = note < 0 || std::abs (sung - (float) note) > 0.4f;
        }
        if (note < 0)
        {
            smooth = usual = top = bottom = middle = goal = turn = before = sung;
            topTime = bottomTime = turnTime = time;
        }
        smooth += (1.0f - std::exp (-seconds / 0.006f)) * (sung - smooth);
        past[(size_t) (count++ % past.size())] = { time, smooth };
        followVibrato (seconds);

        if (sliding && word < 0.09f && rangeOver (0.02f) > 0.25f) // sliding up to its first note: too early to say which
        {
            change (NoteChooser::nearest (smooth, allowed), smooth);
            return note;
        }
        const float now = swinging ? middle : smooth;
        if (sliding)
        {
            sliding = false;
            change (NoteChooser::nearest (now, allowed), now);
            return note;
        }
        const int wanted = NoteChooser::nearest (now, allowed);
        if (note < 0 || ! NoteChooser::isAllowed (note, allowed))
        {
            change (wanted, now);
            return note;
        }
        if (wanted == note)
        {
            away = 0.0f;
            usual += (1.0f - std::exp (-seconds / 0.25f)) * (now - usual);
            return note;
        }
        away += seconds;
        const float beyond = std::abs (now - (float) note) - std::abs (now - (float) wanted);
        const bool wentThere = std::abs (now - usual) > 0.7f || beyond > 0.5f; // and didn't just drift over the middle
        const bool stays = swinging ? away > 0.06f : rangeOver (0.07f) < 0.22f;
        const bool leapt = beyond > 1.3f && rangeOver (beyond > 3.0f ? 0.02f : 0.045f) < 0.3f;
        if ((wentThere && stays) || leapt || (beyond > 1.0f && away > 0.12f))
            change (wanted, now);
        return note;
    }

    float getHeld() const noexcept { return held; }
    /** A word has begun and is still on the way to its first note. Nobody should tune that slide. */
    bool isSliding() const noexcept { return sliding; }
    /** The middle that the vibrato swings around, and how sure it is that this is a vibrato, 0 to 1. */
    float getMiddle() const noexcept { return middle; }
    float getVibrato() const noexcept { return sure; }

private:
    void change (int to, float now) noexcept
    {
        note = to;
        usual = now;
        away = held = 0.0f;
    }

    /** How far the voice moved within the last `seconds`; a lot if it hasn't sung that long. */
    float rangeOver (float seconds) const noexcept
    {
        float low = smooth, high = smooth;
        for (size_t k = 1; k <= std::min (count, past.size()); ++k)
        {
            const auto& p = past[(count - k) % past.size()];
            low = std::min (low, p.second);
            high = std::max (high, p.second);
            if (time - p.first >= seconds)
                return high - low;
        }
        return count >= past.size() ? high - low : 100.0f;
    }

    void followVibrato (float seconds) noexcept
    {
        if (smooth > top)
        {
            top = smooth;
            topTime = time;
        }
        if (smooth < bottom)
        {
            bottom = smooth;
            bottomTime = time;
        }
        const float back = juce::jlimit (0.07f, 0.5f, 0.25f * swing);
        if (rising && smooth < top - back)
            turned (top, topTime);
        else if (! rising && smooth > bottom + back)
            turned (bottom, bottomTime);
        if (time - turnTime > 0.22f) // it stopped
            swing = 0.0f;
        // Or the voice went on to another note.
        if (juce::exactlyEqual (swing, 0.0f) || std::abs (smooth - goal) > 0.75f * swing + 0.35f)
            even = 0;
        swinging = even >= 2;
        if (swinging)
            middle += (1.0f - std::exp (-seconds / (sure > 0.05f ? 0.05f : 0.001f))) * (goal - middle);
        sure += (1.0f - std::exp (-seconds / (swinging ? 0.05f : 0.025f))) * ((swinging ? 1.0f : 0.0f) - sure);
    }

    void turned (float value, float when) noexcept
    {
        const float wide = std::abs (value - turn), took = when - turnTime;
        const bool fits = took > 0.045f && took < 0.17f && wide > 0.18f && wide < 3.5f;
        even = fits ? (even == 0 || (wide < 2.5f * swing && swing < 2.5f * wide) ? even + 1 : 1) : 0;
        goal = even >= 2 ? 0.25f * (before + 2.0f * turn + value) : 0.5f * (turn + value);
        swing = wide;
        before = turn;
        turn = value;
        turnTime = when;
        rising = ! rising;
        top = bottom = smooth;
        topTime = bottomTime = time;
    }

    int note = -1;
    bool starts = true, sliding = true;
    float word = 0.0f; // how long it has been sung
    float time = 0.0f, held = 0.0f, away = 0.0f, smooth = 0.0f;
    float usual = 0.0f; // where the voice has been on this note
    std::array<std::pair<float, float>, 128> past {};
    size_t count = 0;

    float top = 0.0f, bottom = 0.0f, topTime = 0.0f, bottomTime = 0.0f; // since the last turn
    bool rising = true;
    float before = 0.0f, turn = 0.0f, turnTime = 0.0f, swing = 0.0f; // the last two turns
    int even = 0; // swings in a row that look alike
    bool swinging = false;
    float goal = 0.0f, middle = 0.0f, sure = 0.0f;
};

/** Which key a tune is in, from how long each of the twelve notes was sung (Krumhansl and Kessler's key profiles). */
struct KeyGuess
{
    int root = 0;
    bool minor = false;
    float lead = 0.0f; // how much better it fits than the best key with other notes: 0 is a coin toss

    static KeyGuess from (const std::array<float, 12>& sung) noexcept
    {
        static constexpr std::array<std::array<float, 12>, 2> profiles { { { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f },
                                                                           { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f } } };
        std::array<float, 24> fits {};
        float mean = 0.0f;
        for (float v : sung)
            mean += v / 12.0f;
        for (int key = 0; key < 24; ++key)
        {
            const auto& profile = profiles[(size_t) (key / 12)];
            float middle = 0.0f, cross = 0.0f, a = 1.0e-9f, b = 1.0e-9f;
            for (float v : profile)
                middle += v / 12.0f;
            for (int k = 0; k < 12; ++k)
            {
                const float x = sung[(size_t) k] - mean, y = profile[(size_t) ((k - key % 12 + 12) % 12)] - middle;
                cross += x * y;
                a += x * x;
                b += y * y;
            }
            fits[(size_t) key] = cross / std::sqrt (a * b);
        }
        const int best = (int) (std::max_element (fits.begin(), fits.end()) - fits.begin());
        KeyGuess g { best % 12, best >= 12, 1.0f };
        const int sameNotes = g.minor ? (g.root + 3) % 12 : 12 + (g.root + 9) % 12; // A minor and C major tune alike
        for (int key = 0; key < 24; ++key)
            if (key != best && key != sameNotes)
                g.lead = std::min (g.lead, fits[(size_t) best] - fits[(size_t) key]);
        return g;
    }
};

/** Sings in tune, as it comes in: finds every wave of the voice (WaveMarks) and puts the waves back as far apart as the
    right note wants them. The waves themselves stay as they are, so the singer stays the same person (unless Formant says
    otherwise), and breath and S sounds, which have no note, pass by untouched.

    Up to two more voices sing along in the same key, made of the same waves. */
class Tuner
{
public:
    static constexpr int maxVoices = 3;
    enum class Harmony { off, octaveBelow, octaveAbove, thirdBelow, thirdAbove, fifthAbove, thirdAndFifth, octaves };

    struct Settings
    {
        int notes = NoteChooser::anyNote; // bit 0 is C, bit 11 is B
        float a4 = 440.0f;
        float speedMs = 40.0f;   // how slowly the voice is pulled to its note; 0 at once
        float correct = 1.0f;    // 0..1, how far
        float humanize = 0.0f;   // 0..1, held notes are pulled more slowly, so their vibrato stays
        float tolerance = 0.0f;  // semitones: this much out of tune is left alone
        bool flutter = false;    // jumps between notes on slides and vibrato, instead of holding one
        float trills = 0.3f;     // 0..1, how easily it jumps with flutter
        float size = 0.0f;       // semitones the resonances go up
        float transpose = 0.0f;  // semitones, after the tuning
        float vibrato = 0.0f;    // semitones, up and down
        float vibratoHz = 5.5f;
        float slur = 0.0f;       // 0..1, how much of the wave of a moment ago is still in this one
        Harmony harmony = Harmony::off;
        float harmonyGain = 0.5f;
        float lowestHz = 65.0f, highestHz = 1000.0f;
    };

    void prepare (double sampleRate, double latencySeconds)
    {
        sr = sampleRate;
        live.prepare (sampleRate, 0.6);
        marks.prepare (sampleRate);
        match.prepare (sampleRate, 1.5f);
        for (auto& g : level)
            g.prepare (sampleRate / chunk, 20.0f);
        setLatency (latencySeconds);
        reset();
    }

    void release()
    {
        live.release();
        marks.release();
    }

    /** Takes effect with the next reset(). */
    void setLatency (double seconds) noexcept { wantedLate = juce::roundToInt (seconds * sr); }
    int getLatencySamples() const noexcept { return wantedLate; }

    void reset() noexcept
    {
        late = wantedLate;
        live.clear();
        marks.reset();
        match.reset();
        gain = gainTo = 1.0f;
        for (int v = 0; v < maxVoices; ++v)
        {
            auto& s = voices[(size_t) v];
            s = {};
            s.behind = late + (v == 0 ? 0.0 : (0.004 + 0.007 * v) * sr); // nobody sings together to the sample
            s.next = s.behind;
            level[(size_t) v].snap (v == 0 ? 1.0f : 0.0f);
            levels[(size_t) v] = level[(size_t) v].now;
        }
        forget();
        bend = 0.0f;
        turn = 0.0;
        noteIn = noteOut = 0.0f;
        first = true;
    }

    void process (float* left, float* right, int n, const Settings& settings) noexcept
    {
        for (int done = 0, k = 0; done < n; done += k)
        {
            const std::int64_t start = live.now();
            const int within = (int) (start % chunk);
            if (within == 0)
                plan (settings);
            k = std::min (n - done, chunk - within);
            float *l = left + done, *r = right + done;
            for (int i = 0; i < k; ++i)
            {
                live.push (l[i], r[i]);
                marks.listen (0.5f * (l[i] + r[i]), start + i);
            }
            std::fill_n (l, k, 0.0f);
            std::fill_n (r, k, 0.0f);
            playVoice (0, l, r, k, start);
            even (l, r, k, start);
            for (int v = 1; v < maxVoices; ++v)
                if (levels[(size_t) v] + level[(size_t) v].now > 0.0f)
                    playVoice (v, l, r, k, start);
            if (levels[1] + levels[2] + level[1].now + level[2].now > 0.0f) // three voices together are as loud as one was
            {
                const auto share = [] (float a, float b) { return 1.0f / std::sqrt (1.0f + a * a + b * b); };
                const float from = share (levels[1], levels[2]), slope = (share (level[1].now, level[2].now) - from) / (float) chunk;
                for (int i = 0; i < k; ++i)
                {
                    const float g = from + slope * (float) (within + i);
                    l[i] *= g;
                    r[i] *= g;
                }
            }
        }
    }

    /** `n` samples of silence that the effect rested through. Nobody plays the grains, but where the next one starts
        depends on the last one. */
    void rest (int n, const Settings& settings) noexcept
    {
        for (int k = 0; n > 0; n -= k)
        {
            const std::int64_t start = live.now();
            const int within = (int) (start % chunk);
            if (within == 0)
                plan (settings);
            k = std::min (n, chunk - within);
            marks.rest (start, k);
            live.rest (k);
            for (auto& s : voices)
                for (auto& g : s.grains)
                    g.on = g.on && (double) live.now() < g.end;
        }
    }

    /** The note that comes in and the note that goes out right now, in Hz. 0: there is none. */
    float getNoteIn() const noexcept { return noteIn; }
    float getNoteOut() const noexcept { return noteOut; }
    /** The note it holds the voice to, in MIDI notes; -1 while there is none. */
    int getNote() const noexcept { return noteIn > 0.0f && (now.flutter || ! holder.isSliding()) ? note : -1; }
    /** How much of the sound that came in still is in the one that goes out, 0 to 1. */
    float getLikeness() const noexcept { return match.getLikeness (0.7f); }

    /** The note a harmony sings with a melody note. It stays in the key: a third is a small or a large one, whichever is
        there. Pentatonic keys without either take the nearest note they have. */
    static int harmonyNote (int melody, int interval, int allowed) noexcept
    {
        const auto pick = [&] (std::initializer_list<int> steps)
        {
            for (int s : steps)
                if (NoteChooser::isAllowed (melody + s, allowed))
                    return melody + s;
            return melody + *steps.begin();
        };
        // In a key every other note is a third away. Where all twelve are allowed, nobody knows the key: a major third.
        switch (interval)
        {
            case 3:  return (allowed & NoteChooser::anyNote) == NoteChooser::anyNote ? melody + 4 : pick ({ 4, 3, 5, 2 });
            case -3: return (allowed & NoteChooser::anyNote) == NoteChooser::anyNote ? melody - 3 : pick ({ -3, -4, -5, -2 });
            case 5:  return pick ({ 7, 6, 8, 5 });
            default: return melody + interval;
        }
    }

private:
    static constexpr int chunk = 32;

    struct Grain
    {
        bool on = false;
        double start = 0.0, end = 0.0;    // when it sounds
        double origin = 0.0, place = 0.0; // at the time `origin` it plays what is at `place`
        double speed = 1.0;
        float fadeIn = 1.0f, fadeOut = 1.0f, gain = 1.0f;
        int filter = 0;
    };

    struct Voice
    {
        std::array<Grain, 32> grains {};
        double behind = 0.0;   // how much later than what comes in it plays
        double next = 0.0;     // when the middle of the next grain sounds
        int latest = -1;       // the newest grain
        std::int64_t mark = 0; // the wave in it
        bool following = true; // no note: every piece stays where it was
        float extra = 0.0f;    // harmonies: semitones above the melody, gliding
        bool glides = false;   // `extra` is that of the note before this one
        bool sang = false;     // the newest grain has a note
        double moved = 0.0;    // WaveMarks::Mark::moved of it
        double lasted = 0.0;   // samples from the last wave with a note to this one
    };

    static double ratio (double semitones) noexcept { return std::exp2 (semitones / 12.0); }
    float midiOf (double hz) const noexcept { return 69.0f + 12.0f * (float) std::log2 (hz / now.a4); }

    /** Brings the level back to that of the voice that came in: other notes meet other resonances. */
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

    /** What the two harmonies sing: semitones that are fixed, or steps of the key. */
    static std::array<int, 2> intervalsOf (Harmony h) noexcept
    {
        switch (h)
        {
            case Harmony::octaveBelow:   return { -12, 0 };
            case Harmony::octaveAbove:   return { 12, 0 };
            case Harmony::thirdBelow:    return { -3, 0 };
            case Harmony::thirdAbove:    return { 3, 0 };
            case Harmony::fifthAbove:    return { 5, 0 };
            case Harmony::thirdAndFifth: return { 3, 5 };
            case Harmony::octaves:       return { -12, 12 };
            case Harmony::off:           break;
        }
        return { 0, 0 };
    }

    void plan (const Settings& s) noexcept
    {
        const auto before = now;
        now = s;
        const auto ease = first ? 1.0f : 1.0f - std::exp (-(float) chunk / (0.015f * (float) sr));
        now.size = before.size + ease * (s.size - before.size);
        if (first || std::abs (now.size - s.size) < 0.002f)
            now.size = s.size;
        if (first || ! juce::exactlyEqual (before.lowestHz, s.lowestHz) || ! juce::exactlyEqual (before.highestHz, s.highestHz))
            marks.setRange (s.lowestHz, s.highestHz);
        first = false;

        gain = gainTo;
        gainTo = match.update (chunk, LoudnessMatch::Held::nothing, false);
        const auto wanted = intervalsOf (s.harmony);
        const double end = (double) live.now() + chunk;
        for (int v = 0; v < maxVoices; ++v)
        {
            const auto k = (size_t) v;
            if (v > 0)
            {
                if (wanted[k - 1] != 0)
                    intervals[k - 1] = wanted[k - 1]; // one that is switched off fades out on its last interval
                levels[k] = level[k].now;
                const bool was = levels[k] > 0.0f;
                level[k].next (wanted[k - 1] != 0 ? s.harmonyGain : 0.0f);
                if (level[k].now <= 0.0f)
                    continue;
                if (! was) // join in where the song is
                {
                    auto& voice = voices[k];
                    for (auto& g : voice.grains)
                        g.on = false;
                    voice.latest = -1;
                    voice.following = false;
                    voice.sang = voice.glides = false;
                    voice.next = end + 0.012 * sr;
                }
            }
            planVoice (v, end);
        }
    }

    /** Decides which grains start within the next chunk. */
    void planVoice (int number, double end) noexcept
    {
        auto& s = voices[(size_t) number];
        for (int guard = 0; guard < 64; ++guard)
        {
            WaveMarks::Mark wave;
            std::int64_t at = s.mark;
            double before;
            if (s.following)
            {
                const auto last = marks.get (s.mark);
                marks.reach (live, last.place + 1.0);
                if (s.mark + 1 < marks.numMarks())
                {
                    at = s.mark + 1;
                    wave = marks.get (at);
                }
                else // a note may have begun, which takes a while to be sure of
                {
                    const double period = std::max (0.004 * sr, (double) last.period);
                    if (last.place + s.behind + period - 0.004 * sr > end)
                        return;
                    s.following = false;
                    s.next = last.place + s.behind + period;
                    continue;
                }
                before = wave.place - last.place;
                s.next = wave.place + s.behind;
            }
            else
            {
                const double aim = s.next - s.behind;
                marks.reach (live, aim + 0.001 * sr);
                wave = waveNear (aim, at);
                // As late as possible, when the wave is known, but before the longest one would have to start.
                if (s.next - 2.0 * std::max (wave.period, 0.002f * (float) sr) > end)
                    return;
                before = wave.period;
            }
            if (wave.note)
            {
                // Where a mark has slid along the wave, the grain slides with it: the waves stay evenly apart, to the cent.
                if (s.sang)
                    s.next += wave.moved - s.moved;
                s.moved = wave.moved;
                wave.period = std::max (8.0f, wave.period - wave.slide);
            }
            s.sang = wave.note;
            const double size = ratio (wave.note ? now.size : 0.5f * now.size); // an S moves half as far
            before = std::max (8.0, before) / size;
            if (s.next - before > end)
                return;

            const double step = wave.note ? stepFor (number, wave) : silent (number, wave);
            if (s.latest < 0 && s.next - before < end - chunk) // too late for this one
            {
                s.mark = at;
                s.following = false;
                s.next += step;
                continue;
            }

            Grain g;
            g.origin = s.next;
            g.place = wave.place;
            g.speed = size;
            g.filter = SoundMemory::filterFor (size);
            g.start = std::max (s.next - before, end - chunk); // a long wave after a change of note may be due already
            g.fadeIn = (float) std::max (s.next - g.start, std::min (before, 0.001 * sr));
            g.fadeOut = (float) (wave.period / size);
            g.end = s.next + g.fadeOut;
            g.gain = wave.note ? std::min (1.5f, std::sqrt ((float) (step * size / wave.period)))
                               : std::sqrt ((float) size) * (1.0f + 0.155f * std::min (1.0f, 0.5f * std::abs (now.size)));
            if (number > 0 && ! wave.note)
                g.gain *= 0.35f; // three people saying the same S are two too many
            if (s.following)
                if (auto* last = latestOf (s); last != nullptr && last->end - last->fadeOut >= end - chunk - 1.0)
                {
                    const auto length = (float) ((wave.place - marks.get (s.mark).place) / last->speed);
                    last->fadeOut = length;
                    last->end = last->origin + length;
                }
            if (now.slur > 0.001f && wave.note)
                slur (s, g, wave);
            else
                start (s, g);

            s.mark = at;
            if (! wave.note)
            {
                s.following = at < marks.numMarks();
                if (! s.following)
                    s.next += step;
                continue;
            }
            s.following = false;
            s.next += step;
            if (number == 0 && std::abs (step - wave.period) < 0.0001 * step) // nothing to tune: slide back to where the waves lay
                s.next += juce::jlimit (-0.004 * step, 0.004 * step, wave.place + wave.period + s.behind - s.next);
        }
    }

    /** Leaves some of the wave from a moment ago in this one. Both are cut at the same point of the wave, so they don't
        cancel: the mouth just takes longer to get to the next vowel. */
    void slur (Voice& s, Grain g, const WaveMarks::Mark& wave) noexcept
    {
        static constexpr std::array<float, 2> back { 0.028f, 0.056f };
        const float much = 0.62f * now.slur;
        std::array<WaveMarks::Mark, back.size()> old;
        std::array<float, back.size()> share {};
        float all = 1.0f;
        for (size_t k = 0; k < back.size(); ++k)
        {
            old[k] = marks.get (std::max (marks.oldest(), marks.nearest (wave.place - back[k] * sr)));
            const bool fits = old[k].note && std::abs (old[k].period / wave.period - 1.0f) < 0.2f && old[k].place < wave.place - 1.0;
            share[k] = fits ? much / (1.0f - much) * (k == 0 ? 1.0f : 0.6f) : 0.0f;
            all += share[k];
        }
        const float loud = g.gain;
        for (size_t k = 0; k < back.size(); ++k)
            if (share[k] > 0.0f)
            {
                auto older = g;
                older.place = old[k].place;
                older.gain = loud * share[k] / all * juce::jlimit (0.3f, 3.0f, (wave.level + 1.0e-5f) / (old[k].level + 1.0e-5f)); // as loud as now
                start (s, older);
            }
        g.gain = loud / all;
        start (s, g);
    }

    void start (Voice& s, const Grain& g) noexcept
    {
        size_t k = 0;
        for (size_t j = 0; j < s.grains.size() && s.grains[k].on; ++j) // a free one, or else the one that ends first
            if (! s.grains[j].on || s.grains[j].end < s.grains[k].end)
                k = j;
        s.grains[k] = g;
        s.grains[k].on = true;
        s.latest = (int) k;
    }
    Grain* latestOf (Voice& s) noexcept { return s.latest >= 0 && s.grains[(size_t) s.latest].on ? &s.grains[(size_t) s.latest] : nullptr; }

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

    double silent (int number, const WaveMarks::Mark& wave) noexcept
    {
        if (number == 0)
        {
            noteIn = noteOut = 0.0f;
            breath += wave.period / (float) sr;
            if (breath > 0.015f)
                holder.newWord();
            if (breath > 0.06f) // the next word starts afresh; a T in the middle of one doesn't
            {
                forget();
                bend = 0.0f;
            }
        }
        voices[(size_t) number].glides = false;
        voices[(size_t) number].lasted = 0.0;
        return wave.period;
    }

    /** How long after this wave the next one comes. */
    double stepFor (int number, const WaveMarks::Mark& wave) noexcept
    {
        auto& mine = voices[(size_t) number];
        const auto seconds = (float) ((mine.lasted > 0.0 ? mine.lasted : wave.period) / sr); // since the wave before
        if (number == 0)
            tune (midiOf (sr / wave.period), seconds);

        double semitones = bend + wobble + now.transpose;
        if (number > 0)
        {
            auto& s = mine;
            const int melody = std::max (0, note), interval = intervals[(size_t) number - 1];
            const auto wanted = (float) (harmonyNote (melody, interval, now.notes) - melody);
            s.extra = s.glides ? s.extra + (1.0f - std::exp (-seconds / 0.012f)) * (wanted - s.extra) : wanted;
            s.glides = true;
            semitones += s.extra + 0.05f * driftAt ((double) live.now() / sr * 1.3 + 40.0 * number); // two people
        }
        const double step = wave.period / juce::jlimit (0.125, 8.0, ratio (semitones));
        mine.lasted = step;
        if (number == 0)
        {
            noteIn = (float) sr / wave.period;
            noteOut = (float) (sr / step);
        }
        return step;
    }

    /** The heart of it: how far this wave is moved, in semitones (`bend`), and the vibrato that is added (`wobble`). */
    void tune (float sung, float seconds) noexcept
    {
        breath = 0.0f;
        float held;
        if (now.flutter)
        {
            holder.reset();
            note = chooser.next (sung, seconds, now.notes, now.trills);
            held = chooser.getHeld();
        }
        else // it listens to the newest wave, which plays a moment later: so it knows sooner where the voice is going
        {
            chooser.reset();
            const auto& ahead = marks.newest();
            note = holder.next (ahead.note ? midiOf (sr / ahead.period) : sung, seconds, now.notes);
            held = holder.getHeld();
            sung += holder.getVibrato() * (holder.getMiddle() - sung); // the vibrato stays as it was sung
        }
        const float out = ! now.flutter && holder.isSliding() ? 0.0f : (float) note - sung;
        const float wanted = now.correct * std::copysign (std::max (0.0f, std::abs (out) - now.tolerance), out);
        // Held notes: the vibrato comes in after about a fifth of a second, and from there on the pull is slower.
        const float settled = juce::jlimit (0.0f, 1.0f, (held - 0.12f) / 0.25f);
        const float ms = now.speedMs + 350.0f * now.humanize * now.humanize * settled;
        bend += (ms < 0.5f ? 1.0f : 1.0f - std::exp (-1000.0f * seconds / ms)) * (wanted - bend);

        turn += seconds * now.vibratoHz * (1.0 + 0.06 * driftAt ((double) live.now() / sr * 2.0));
        turn -= std::floor (turn);
        if (held < seconds) // every note starts straight
            turn = 0.0;
        wobble = now.vibrato * juce::jlimit (0.0f, 1.0f, (held - 0.2f) / 0.35f) * (float) std::sin (juce::MathConstants<double>::twoPi * turn);
    }

    void forget() noexcept
    {
        chooser.reset();
        holder.reset();
        note = -1;
    }

    void playVoice (int number, float* left, float* right, int n, std::int64_t begin) noexcept
    {
        const auto v = (size_t) number;
        // Two harmonies stand a little to either side.
        const float pan = number == 0 ? 0.0f : number == 1 ? -0.45f : 0.45f;
        const float l = number == 0 ? 1.0f : std::sqrt (1.0f - pan), r = number == 0 ? 1.0f : std::sqrt (1.0f + pan);
        const float from = number == 0 ? 1.0f : levels[v] * gain, slope = number == 0 ? 0.0f : (level[v].now * gainTo - from) / (float) chunk;
        const auto within = (float) (begin % chunk);
        float* const both[] { left, right };
        const LeftRight out (both, 2);
        for (auto& g : voices[v].grains)
        {
            if (! g.on)
                continue;
            const int a = std::max (0, (int) std::ceil (std::max (g.start - (double) begin, -1.0)));
            const int b = std::min (n, (int) std::ceil (std::min (g.end - (double) begin, (double) n)));
            const double coming = 1.0 / g.fadeIn, going = 1.0 / g.fadeOut;
            for (int i = a; i < b; ++i)
            {
                const double t = (double) (begin + i);
                const float fade = g.gain * soft ((t - g.start) * coming) * soft ((g.end - t) * going) * (from + slope * (within + (float) i));
                const Four x = live.read (std::min (g.place + (t - g.origin) * g.speed, t - SoundMemory::reach), g.filter);
                out.set (i, out[i] + Four (l * fade, r * fade) * x);
            }
            g.on = (double) (begin + n) < g.end;
        }
    }

    static float soft (double x) noexcept
    {
        if (x >= 1.0)
            return 1.0f;
        const auto y = (float) std::max (0.0, x);
        return y * y * (3.0f - 2.0f * y);
    }

    double sr = 48000.0;
    int late = 1440, wantedLate = 1440;
    SoundMemory live;
    WaveMarks marks;
    LoudnessMatch match;
    float gain = 1.0f, gainTo = 1.0f;
    std::array<Voice, maxVoices> voices {};
    std::array<int, 2> intervals { 12, 12 };
    std::array<Glide, maxVoices> level {};      // per chunk
    std::array<float, maxVoices> levels {};     // where it was a chunk ago
    NoteChooser chooser;
    NoteHolder holder;
    int note = -1;
    float bend = 0.0f, wobble = 0.0f, breath = 0.0f;
    double turn = 0.0; // of the vibrato
    float noteIn = 0.0f, noteOut = 0.0f;
    Settings now;
    bool first = true;
};

} // namespace afax::dsp
