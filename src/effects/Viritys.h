#pragma once

#include "EffectBase.h"
#include "dsp/KeyFinder.h"
#include "dsp/Tuner.h"

namespace afax
{

/** Viritys: sings in tune, from a nudge nobody notices to the hard steps of a rapper who never sang in their life.

    dsp::Tuner finds the note wave by wave and moves the waves, not the resonances. Around it, Mumble closes the mouth:
    it slurs one vowel into the next, holds back S sounds and breath, evens out the words and takes the edge off. */
class Viritys final : public EffectBase
{
public:
    Viritys() : EffectBase (EffectId::viritys) {}

    enum P { key, scale, findKey, speed, correct, humanize, flutter,
             formant, mumble, harmony, harmonyLevel, vibrato, vibratoRate, voice, live,
             tolerance, trills, transpose, a4,
             firstNote, shortest = firstNote + 12, strict, // v1.4.0
             numParams };

    enum Scale { chromatic, major, minor, harmonicMinor, majorPentatonic, minorPentatonic, blues, dorian, phrygian, lydian, mixolydian, myNotes, numScales };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (7); // v1.3.0
        setGroup ("Tune");
        addChoice (g, "key", "Key", keyNames(), 0, true);
        addChoice (g, "scale", "Scale", { "Chromatic", "Major", "Minor", "Harmonic Minor", "Major Pentatonic", "Minor Pentatonic", "Blues",
                                          "Dorian", "Phrygian", "Lydian", "Mixolydian", "My Notes" }, chromatic, true);
        addBool (g, "findkey", "Find Key", false, true);
        addFloat (g, "speed", "Speed", 0.0f, 400.0f, 40.0f, Unit::ms, true, 60.0f);
        addFloat (g, "correct", "Correct", 0.0f, 100.0f, 100.0f, Unit::percent, true);
        addFloat (g, "humanize", "Humanize", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addBool (g, "flutter", "Flutter", false, true);
        setGroup ("Voice");
        addFloat (g, "formant", "Formant", -12.0f, 12.0f, 0.0f, Unit::interval, true);
        addFloat (g, "mumble", "Mumble", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addChoice (g, "harmony", "Harmony", { "Off", "Octave Below", "Octave Above", "Third Below", "Third Above", "Fifth Above", "Third and Fifth", "Two Octaves" }, 0, true);
        addFloat (g, "harmonylevel", "Harmony Level", -30.0f, 0.0f, -8.0f, Unit::dB, true);
        addFloat (g, "vibrato", "Vibrato", 0.0f, 100.0f, 0.0f, Unit::cents, false);
        addFloat (g, "vibratorate", "Vibrato Rate", 3.0f, 9.0f, 5.5f, Unit::Hz, false);
        addChoice (g, "voice", "Voice", { "Any", "Low Voice", "High Voice", "Instrument" }, 0, false);
        addBool (g, "live", "Live", false, false);
        setGroup ("Fine Tuning");
        addFloat (g, "tolerance", "Tolerance", 0.0f, 50.0f, 0.0f, Unit::cents, false);
        addFloat (g, "trills", "Trills", 0.0f, 100.0f, 35.0f, Unit::percent, false);
        addFloat (g, "transpose", "Transpose", -12.0f, 12.0f, 0.0f, Unit::interval, false, 0.0f, 1.0f);
        addFloat (g, "a4", "A4", 425.0f, 455.0f, 440.0f, Unit::Hz, false);
        setGroup ("Notes");
        for (int k = 0; k < 12; ++k)
            addBool (g, "note" + juce::String (k), keyNames()[k], true, false);
        // v1.4.0 (appended).
        setVersionHint (8);
        setGroup ("Tune");
        addFloat (g, "shortest", "Shortest Note", 30.0f, 400.0f, 160.0f, Unit::ms, true, 120.0f);
        showBehind ("shortest", "speed");
        setGroup ("Fine Tuning");
        addBool (g, "strict", "Strict Key", false, false);
        showBehind ("strict", "a4");
    }

    static const juce::StringArray& keyNames()
    {
        static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names;
    }

    /** The notes of a scale on C, one bit for each. */
    static int notesOf (int scale) noexcept
    {
        constexpr auto notes = [] (std::initializer_list<int> list) { int bits = 0; for (int k : list) bits |= 1 << k; return bits; };
        switch (scale)
        {
            case major:           return notes ({ 0, 2, 4, 5, 7, 9, 11 });
            case minor:           return notes ({ 0, 2, 3, 5, 7, 8, 10 });
            case harmonicMinor:   return notes ({ 0, 2, 3, 5, 7, 8, 11 });
            case majorPentatonic: return notes ({ 0, 2, 4, 7, 9 });
            case minorPentatonic: return notes ({ 0, 3, 5, 7, 10 });
            case blues:           return notes ({ 0, 3, 5, 6, 7, 10 });
            case dorian:          return notes ({ 0, 2, 3, 5, 7, 9, 10 });
            case phrygian:        return notes ({ 0, 1, 3, 5, 7, 8, 10 });
            case lydian:          return notes ({ 0, 2, 4, 6, 7, 9, 11 });
            case mixolydian:      return notes ({ 0, 2, 4, 5, 7, 9, 10 });
            default:              return dsp::NoteChooser::anyNote;
        }
    }

    /** The notes of a scale on `root`. */
    static int notesOf (int scale, int root) noexcept
    {
        const int bits = notesOf (scale);
        return ((bits << root) | (bits >> (12 - root))) & dsp::NoteChooser::anyNote;
    }

    /** The notes that it sings: bit 0 is C. Any thread. */
    int getAllowedNotes() const noexcept
    {
        if (pi (scale) == myNotes)
        {
            int bits = 0;
            for (int k = 0; k < 12; ++k)
                bits |= pb (firstNote + k) ? 1 << k : 0;
            return bits;
        }
        return notesOf (pi (scale), pi (key));
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        isLive = set (live) > 0.5f;
        tuner.prepare (sr, isLive ? liveLatency : studioLatency);
        latency.store (tuner.getLatencySamples());
        hiss.setup (true, sr, 4500.0f, 2);
        for (auto* e : { &hissLevel, &voiceLevel })
            e->setup (sr, 1.0f, 60.0f);
        wordLevel.setup (sr, 8.0f, 140.0f);
        reset();
    }

    void release() override { tuner.release(); }

    void reset() override
    {
        tuner.reset();
        clearMouth();
        mumbling = {};
        slurred = -1.0f;
        within = 0;
        noteIn.store (0.0f);
        noteOut.store (0.0f);
        ear.forget();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const bool stereo = b.getNumChannels() > 1;
        const auto s = settings();
        followLive();
        for (int done = 0; done < b.getNumSamples();)
        {
            std::array<float, piece> second;
            const int n = std::min (piece - within, b.getNumSamples() - done); // the same pieces, whatever the block size
            float *left = b.getWritePointer (0, done), *right = stereo ? b.getWritePointer (1, done) : second.data();
            if (! stereo)
                std::copy_n (left, n, right);
            tuner.process (left, right, n, s);
            if (within == 0)
                holdMouth();
            closeMouth (left, right, n);
            done += n;
            within = (within + n) % piece;
            if (within == 0)
                learn();
        }
        noteIn.store (tuner.getNoteIn());
        noteOut.store (tuner.getNoteOut());
    }

    void rest (const ProcessContext& c) noexcept override
    {
        tuner.rest (c.main.getNumSamples(), settings());
        within = (within + c.main.getNumSamples()) % piece;
    }

    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return 0.3; }

    float getBlendGain (float mix) const noexcept override
    {
        return 1.0f / std::sqrt (juce::square (1.0f - mix) + juce::square (mix) + 2.0f * mix * (1.0f - mix) * tuner.getLikeness());
    }

    std::pair<float, float> getNotes() const override { return { noteIn.load(), noteOut.load() }; }

    /** In Chromatic there is no key, and a note's switch says whether that note is allowed, whatever the scale. */
    int getShown (const juce::String& control) const override
    {
        if (control == getControlId (key))
            return pi (scale) == chromatic ? none : itself;
        const int note = noteOf (control);
        return note < 0 ? itself : dsp::NoteChooser::isAllowed (note, getAllowedNotes()) ? 1 : 0;
    }

    /** Choosing a key leaves out the notes that aren't in it, also when all twelve were allowed. A note switched by hand
        makes the notes your own: those of the scale, with or without that one. */
    bool pick (const juce::String& control, int value, const SetControl& set) override
    {
        const auto setNotes = [&] (int notes)
        {
            for (int k = 0; k < 12; ++k)
                set (getControlId (firstNote + k), dsp::NoteChooser::isAllowed (k, notes) ? 1.0f : 0.0f);
            set (getControlId (scale), (float) myNotes);
            return true;
        };
        const int now = getAllowedNotes(), was = pi (scale), note = noteOf (control);
        if (note >= 0)
            return setNotes (value != 0 ? now | 1 << note : now & ~(1 << note));
        if (control == getControlId (key) && (was == chromatic || was == myNotes))
        {
            set (control, (float) value);
            set (getControlId (scale), (float) (soundsMinor (value, now) ? minor : major));
            return true;
        }
        if (control == getControlId (scale) && value == myNotes)
        {
            int mine = 0;
            for (int k = 0; k < 12; ++k)
                mine |= pb (firstNote + k) ? 1 << k : 0;
            if (mine == dsp::NoteChooser::anyNote) // nothing was left out yet: they start as what is allowed now
                return setNotes (now);
        }
        return false;
    }

    /** Find Key: once enough has been sung, sets Key and Scale and switches itself off. */
    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        if (set (findKey) < 0.5f)
        {
            wasFinding = false;
            return;
        }
        if (! wasFinding) // forget what was sung before it was switched on
        {
            wasFinding = true;
            startOver.store (true);
            return;
        }
        const auto guess = ear.guess();
        if (startOver.load() || ! dsp::KeyFinder::isSure (guess, ear.getSeconds()))
            return;
        setParam (state, "key", (float) guess.root);
        setParam (state, "scale", (float) (guess.minor ? minor : major));
        setParam (state, "findkey", 0.0f);
        wasFinding = false;
    }

    /** What the tune so far sounds like. */
    dsp::KeyGuess guessKey() const noexcept { return ear.guess(); }
    /** Seconds of notes that Find Key has heard. */
    float getSecondsHeard() const noexcept { return startOver.load() ? 0.0f : ear.getSeconds(); }

    juce::String getStatusText() const override
    {
        if (pb (findKey))
        {
            const float seconds = getSecondsHeard();
            if (seconds < 8.0f)
                return seconds < 0.1f ? juce::String ("Find Key: sing or play the track") : "Listening for the key, " + fixed (seconds, 0) + " s heard";
            const auto guess = guessKey();
            return "Not sure yet, maybe " + keyNames()[guess.root] + (guess.minor ? " Minor" : " Major") + ". Still listening, " + fixed (seconds, 0) + " s heard";
        }
        juce::String text (keyText());
        const float in = noteIn.load(), out = noteOut.load();
        if (in > 0.0f && out > 0.0f)
        {
            const float cents = 1200.0f * std::log2 (out / in);
            text << ", " << (std::abs (cents) < 3.0f ? juce::String ("spot on") : (cents > 0.0f ? "+" : "") + fixed (cents, 0) + " cents");
        }
        else if (p (speed) < 5.0f)
            text << ", hard steps";
        return text;
    }

    /** "A Minor", "All 12 notes", "My notes". */
    juce::String keyText() const
    {
        const int s = pi (scale);
        static const juce::StringArray names { {}, "Major", "Minor", "Harmonic Minor", "Major Pentatonic", "Minor Pentatonic", "Blues", "Dorian", "Phrygian", "Lydian", "Mixolydian" };
        return s == chromatic ? juce::String ("All 12 notes") : s == myNotes ? juce::String ("My notes") : keyNames()[pi (key)] + " " + names[s];
    }

    static constexpr double studioLatency = 0.200, liveLatency = 0.010;

private:
    static constexpr int piece = 32;

    int noteOf (const juce::String& control) const
    {
        for (int k = 0; k < 12; ++k)
            if (control == getControlId (firstNote + k))
                return k;
        return -1;
    }

    /** Is a tune on `root` minor rather than major? The notes that are allowed may tell, or else what was sung lately. */
    bool soundsMinor (int root, int allowed) const noexcept
    {
        const auto shared = [&] (int scaleOf) { int n = 0; for (int bits = notesOf (scaleOf, root) & allowed; bits != 0; bits &= bits - 1) ++n; return n; };
        if (const int more = shared (minor) - shared (major); more != 0)
            return more > 0;
        const auto sung = ear.getPitches();
        return ear.getSeconds() >= 4.0f && dsp::KeyGuess::fit (sung, root, true) > dsp::KeyGuess::fit (sung, root, false);
    }

    dsp::Tuner::Settings settings() const noexcept
    {
        dsp::Tuner::Settings s;
        s.notes = getAllowedNotes();
        s.strict = pb (strict) || pi (scale) == myNotes; // who picks notes by hand means it
        s.a4 = p (a4);
        s.speedMs = p (speed);
        s.correct = 0.01f * p (correct);
        s.humanize = 0.01f * p (humanize);
        s.tolerance = 0.01f * p (tolerance);
        s.shortestMs = p (shortest);
        s.flutter = pb (flutter);
        s.trills = 0.01f * p (trills);
        s.size = p (formant);
        s.transpose = std::round (p (transpose)); // Motion plays it like keys
        s.vibrato = 0.01f * p (vibrato);
        s.vibratoHz = p (vibratoRate);
        s.slur = 0.01f * p (mumble);
        s.harmony = static_cast<dsp::Tuner::Harmony> (pi (harmony));
        s.harmonyGain = dsp::dbToGain (p (harmonyLevel));
        static constexpr std::pair<float, float> ranges[] { { 65.0f, 1000.0f }, { 55.0f, 450.0f }, { 130.0f, 1100.0f }, { 40.0f, 1100.0f } };
        std::tie (s.lowestHz, s.highestHz) = ranges[pi (voice)];
        return s;
    }

    /** Live changes the latency, so the voice starts afresh. */
    void followLive() noexcept
    {
        if (const bool wanted = set (live) > 0.5f; wanted != isLive)
        {
            isLive = wanted;
            tuner.setLatency (isLive ? liveLatency : studioLatency);
            tuner.reset();
            latency.store (tuner.getLatencySamples());
        }
    }

    void clearMouth() noexcept
    {
        for (auto* f : { &lips, &cheeks })
            f->reset();
        hiss.reset();
        hissLevel.reset();
        voiceLevel.reset();
        wordLevel.reset();
        usual = heard = hissNow = voiceNow = wordNow = 0.0f;
        duck = ride = duckTo = rideTo = 1.0f;
    }

    /** What Mumble does to the sound itself, for the next piece: how dull, how far down an S goes, how even the words are. */
    void holdMouth() noexcept
    {
        const float to = 0.01f * p (mumble), n = (float) piece / (float) sr;
        if (slurred < 0.0f)
            slurred = to;
        if (mumbling.starts (to > 0.0f || slurred > 0.0f))
        {
            clearMouth();
            shaped = -1.0f;
        }
        slurred += (1.0f - std::exp (-n / 0.02f)) * (to - slurred);
        if (std::abs (slurred - to) < 1.0e-4f)
            slurred = to;
        if (slurred <= 0.0f)
            return;
        if (! juce::exactlyEqual (slurred, shaped))
        {
            shaped = slurred;
            lips.setup (dsp::Svf::Type::highShelf, sr, 3200.0f, 0.6f, -9.0f * slurred);
            cheeks.setup (dsp::Svf::Type::bell, sr, 420.0f, 0.8f, 3.0f * slurred);
        }
        const float share = voiceNow > 1.0e-5f ? hissNow / voiceNow : 0.0f; // near 1 for an S, 0.1 for a vowel
        duckTo = dsp::dbToGain (-14.0f * slurred * juce::jlimit (0.0f, 1.0f, (share - 0.35f) / 0.4f));
        // Words come closer to their usual level. Breaths and pauses stay where they are.
        if (wordNow <= 0.003f)
            rideTo = 1.0f;
        else if (share < 0.35f)
        {
            const float db = dsp::gainToDb (wordNow);
            if (heard <= 0.0f)
                usual = db;
            heard = std::min (4.0f, heard + n);
            usual += (1.0f - std::exp (-n / std::max (0.1f, heard))) * (db - usual);
            const float below = usual - db, lift = below < 10.0f ? below : std::max (0.0f, 20.0f - below); // the end of a word may fade
            rideTo = dsp::dbToGain (juce::jlimit (-8.0f, 8.0f, 0.65f * slurred * lift));
        }
    }

    void closeMouth (float* left, float* right, int n) noexcept
    {
        if (slurred <= 0.0f)
            return;
        const float duckPace = 1.0f - dsp::msToCoeff (2.0f, sr), ridePace = 1.0f - dsp::msToCoeff (20.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (left[i] + right[i]);
            hissNow = hissLevel.process (std::abs (hiss.process (mono, 0)), 0);
            voiceNow = voiceLevel.process (std::abs (mono), 0);
            wordNow = wordLevel.process (std::abs (mono), 0);
            duck += duckPace * (duckTo - duck);
            ride += ridePace * (rideTo - ride);
            left[i] = duck * ride * cheeks.process (lips.process (left[i], 0), 0);
            right[i] = duck * ride * cheeks.process (lips.process (right[i], 1), 1);
        }
    }

    /** Listens for the key of the tune: Find Key asks for it, and so does a key that is picked without a scale. */
    void learn() noexcept
    {
        if (startOver.exchange (false))
            ear.forget();
        const float hz = tuner.getNoteIn();
        ear.listen (hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / p (a4)) : -1.0f, (float) piece / (float) sr);
    }

    double sr = 48000.0;
    dsp::Tuner tuner;
    bool isLive = false;
    std::atomic<int> latency { 0 };
    std::atomic<float> noteIn { 0.0f }, noteOut { 0.0f };

    // Mumble
    dsp::Switch mumbling;
    dsp::Svf lips, cheeks;
    dsp::CutFilter hiss;
    dsp::EnvelopeFollower hissLevel, voiceLevel, wordLevel;
    int within = 0; // the piece
    float hissNow = 0.0f, voiceNow = 0.0f, wordNow = 0.0f;
    float slurred = -1.0f, shaped = -1.0f, usual = 0.0f, heard = 0.0f;
    float duck = 1.0f, duckTo = 1.0f, ride = 1.0f, rideTo = 1.0f;

    // Find Key
    dsp::KeyFinder ear;
    std::atomic<bool> startOver { false };
    bool wasFinding = false; // message thread
};

} // namespace afax
