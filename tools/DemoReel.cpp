// Renders the ÄfÄX demo reel: every effect bypassed, then on, then with its knobs being
// turned, while the editor is filmed at 30 fps. The music is synthesized here, so the
// reel needs no samples and can be rebuilt after any UI or DSP change.
//
// Usage: afax_demo_reel <output-dir> [--quick] [--audio-only]
//   Writes <output-dir>/afax-demo-reel.mp4 (with chapters), afax-demo-reel.wav, a few still
//   frames, and the chapter timings as timings.json, chapters.vtt and timings.txt.
//   Needs ffmpeg on the PATH. --quick renders only three effects (for checking the look).
//   --audio-only skips the pictures and writes the WAV, an MP3 and the timings (much faster).
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "dsp/DspCore.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <functional>
#include <tuple>

namespace
{
using namespace afax;

constexpr double sr = 48000.0;
constexpr int fps = 30;
constexpr int frameSamples = (int) sr / fps; // 1600
constexpr double bpm = 128.0;
constexpr double beat = 60.0 / bpm;
constexpr double bar = 4.0 * beat;
constexpr int songBars = 8;
constexpr int videoW = 1920, videoH = 1080;
constexpr float editorScale = 1.4f;

double midiToHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
int toSamples (double seconds) { return (int) std::lround (seconds * sr); }

//==============================================================================
// Music. Eight bars at 128 BPM in A minor (Am F C G), one stem per instrument.
struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n = 0) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    int size() const { return (int) l.size(); }
    void add (int i, float v, float pan = 0.0f) // pan -1..1, equal power
    {
        if (i < 0 || i >= size())
            return;
        const float a = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        l[(size_t) i] += v * std::cos (a) * 1.41421f;
        r[(size_t) i] += v * std::sin (a) * 1.41421f;
    }
};

const int songLength = toSamples (songBars * bar + 2.0);

const int chordRoots[4] = { 45, 41, 48, 43 };                                       // A2 F2 C3 G2
const int chordNotes[4][3] = { { 57, 60, 64 }, { 57, 60, 65 }, { 55, 60, 64 }, { 55, 59, 62 } }; // voice-led triads

int chordAt (int barIndex) { return barIndex % 4; }

Stereo makeKick()
{
    Stereo s (songLength);
    dsp::Noise noise;
    for (int b = 0; b < songBars * 4; ++b)
    {
        const int start = toSamples (b * beat);
        double phase = 0.0;
        for (int i = 0; i < toSamples (0.45); ++i)
        {
            const double t = i / sr;
            const double f = 46.0 + 120.0 * std::exp (-t * 32.0);
            phase += 2.0 * juce::MathConstants<double>::pi * f / sr;
            const double amp = std::exp (-t * 6.5) * std::min (1.0, t / 0.0015);
            const float click = noise.next() * (float) std::exp (-t * 900.0) * 0.25f;
            s.add (start + i, 0.95f * (float) (std::sin (phase) * amp) + click);
        }
    }
    return s;
}

Stereo makeSnare()
{
    Stereo s (songLength);
    dsp::Noise noise;
    dsp::Svf bp, hp;
    bp.setup (dsp::Svf::Type::bandPass, sr, 2200.0f, 0.7f);
    hp.setup (dsp::Svf::Type::highPass, sr, 600.0f, 0.7f);
    for (int b = 0; b < songBars * 4; ++b)
    {
        if (b % 2 == 0)
            continue;
        const int start = toSamples (b * beat);
        double phase = 0.0;
        for (int i = 0; i < toSamples (0.35); ++i)
        {
            const double t = i / sr;
            phase += 2.0 * juce::MathConstants<double>::pi * (180.0 + 60.0 * std::exp (-t * 40.0)) / sr;
            const float n = noise.next();
            const float body = (float) (std::sin (phase) * std::exp (-t * 28.0)) * 0.45f;
            const float rattle = (bp.process (n, 0) * 1.4f + hp.process (n, 0) * 0.35f) * (float) std::exp (-t * 16.0);
            s.add (start + i, 0.55f * (body + rattle), 0.05f);
        }
    }
    return s;
}

Stereo makeHats()
{
    Stereo s (songLength);
    dsp::Noise noise;
    dsp::Svf hp;
    hp.setup (dsp::Svf::Type::highPass, sr, 7500.0f, 0.8f);
    for (int k = 0; k < songBars * 16; ++k)
    {
        const bool offbeat = k % 4 == 2;
        const bool open = k % 16 == 14;
        const float level = offbeat ? 1.0f : (k % 2 == 0 ? 0.45f : 0.3f);
        const double decay = open ? 9.0 : 55.0;
        const int start = toSamples (k * beat / 4.0);
        for (int i = 0; i < toSamples (open ? 0.35 : 0.08); ++i)
        {
            const double t = i / sr;
            s.add (start + i, 0.22f * level * hp.process (noise.next(), 0) * (float) std::exp (-t * decay), 0.3f);
        }
    }
    return s;
}

Stereo makeBass()
{
    Stereo s (songLength);
    dsp::Svf lp;
    const int pattern[8] = { 0, 0, 12, 0, 0, 12, 0, 7 };
    for (int k = 0; k < songBars * 8; ++k)
    {
        const int barIndex = k / 8;
        const double f = midiToHz (chordRoots[chordAt (barIndex)] - 12 + pattern[k % 8]);
        const int start = toSamples (k * beat / 2.0);
        const int len = toSamples (beat / 2.0 * 0.85);
        double phase = 0.0;
        lp.reset();
        for (int i = 0; i < len + toSamples (0.01); ++i)
        {
            const double t = i / sr;
            phase = std::fmod (phase + f / sr, 1.0);
            const float saw = (float) (2.0 * phase - 1.0);
            lp.setup (dsp::Svf::Type::lowPass, sr, 220.0f + 1100.0f * (float) std::exp (-t * 14.0), 1.1f);
            const double env = std::min (1.0, t / 0.003) * (0.6 + 0.4 * std::exp (-t * 8.0))
                               * (i < len ? 1.0 : std::max (0.0, 1.0 - (i - len) / (0.01 * sr)));
            s.add (start + i, 0.42f * lp.process (saw, 0) * (float) env);
        }
    }
    return s;
}

// Electric-piano-like FM stabs on the off-beats.
Stereo makeKeys()
{
    Stereo s (songLength);
    for (int k = 0; k < songBars * 4; ++k)
    {
        const int barIndex = k / 4;
        const int start = toSamples (k * beat + beat * 0.5);
        for (int v = 0; v < 3; ++v)
        {
            const double f = midiToHz (chordNotes[chordAt (barIndex)][v]);
            const float pan = (float) (v - 1) * 0.35f;
            for (int i = 0; i < toSamples (0.6); ++i)
            {
                const double t = i / sr;
                const double index = 1.6 * std::exp (-t * 9.0);
                const double w = 2.0 * juce::MathConstants<double>::pi * f * t;
                const double y = std::sin (w + index * std::sin (w)) * std::exp (-t * 5.5) * std::min (1.0, t / 0.002);
                s.add (start + i, 0.13f * (float) y, pan);
            }
        }
    }
    return s;
}

// Sustained saw chords, the left and right voices slightly detuned.
Stereo makePad()
{
    Stereo s (songLength);
    dsp::Svf lpL, lpR;
    lpL.setup (dsp::Svf::Type::lowPass, sr, 1900.0f, 0.7f);
    lpR.setup (dsp::Svf::Type::lowPass, sr, 1900.0f, 0.7f);
    std::vector<double> phases (12, 0.0);
    for (int i = 0; i < toSamples (songBars * bar); ++i)
    {
        const double t = i / sr;
        const int barIndex = (int) (t / bar);
        const double inBar = t - barIndex * bar;
        const double env = std::min (1.0, inBar / 0.25) * std::min (1.0, (bar - inBar) / 0.12);
        float l = 0.0f, r = 0.0f;
        for (int v = 0; v < 3; ++v)
        {
            const double f = midiToHz (chordNotes[chordAt (barIndex)][v]);
            for (int d = 0; d < 2; ++d)
            {
                auto& ph = phases[(size_t) (v * 2 + d)];
                // ±2.6 cents (it was ±7): wide enough for a stereo pad, narrow enough that an
                // effect folding left and right together doesn't sound out of tune.
                ph = std::fmod (ph + f * (d == 0 ? 0.9985 : 1.0015) / sr, 1.0);
                const float saw = (float) (2.0 * ph - 1.0);
                (d == 0 ? l : r) += saw;
            }
        }
        s.l[(size_t) i] += 0.085f * lpL.process (l, 0) * (float) env;
        s.r[(size_t) i] += 0.085f * lpR.process (r, 0) * (float) env;
    }
    return s;
}

// A sparse plucked-synth motif (leaves room for echoes).
Stereo makePluck()
{
    Stereo s (songLength);
    dsp::Svf lp;
    // (step in 8ths, chord tone, octave shift). Every note is a tone of the bar's chord: a fixed
    // interval (a minor third on top) clashed with the C and G major chords and made the
    // echoes and chorus sound out of tune.
    const std::tuple<int, int, int> motif[] = { { 0, 0, 12 }, { 3, 2, 0 }, { 6, 1, 12 } };
    for (int barIndex = 0; barIndex < songBars; ++barIndex)
    {
        for (auto [step, tone, octave] : motif)
        {
            const double f = midiToHz (chordNotes[chordAt (barIndex)][tone] + octave);
            const int start = toSamples (barIndex * bar + step * beat / 2.0);
            double phase = 0.0;
            lp.reset();
            for (int i = 0; i < toSamples (0.5); ++i)
            {
                const double t = i / sr;
                phase = std::fmod (phase + f / sr, 1.0);
                const float sq = phase < 0.5 ? 1.0f : -1.0f;
                const float saw = (float) (2.0 * phase - 1.0);
                lp.setup (dsp::Svf::Type::lowPass, sr, 400.0f + 5000.0f * (float) std::exp (-t * 16.0), 1.2f);
                const float y = lp.process (0.5f * sq + 0.5f * saw, 0) * (float) (std::exp (-t * 7.0) * std::min (1.0, t / 0.002));
                s.add (start + i, 0.3f * y);
            }
        }
    }
    return s;
}

// Karplus-Strong power chords: a long chord at each bar start, then muted eighths.
Stereo makeGuitar()
{
    Stereo s (songLength);
    dsp::Noise noise;
    for (int barIndex = 0; barIndex < songBars; ++barIndex)
    {
        const int root = chordRoots[chordAt (barIndex)];
        for (int step = 0; step < 8; ++step)
        {
            if (step == 1 || step == 2)
                continue; // let the opening chord ring
            const bool open = step == 0;
            const double length = open ? beat * 1.5 : beat / 2.0 * 0.8;
            const double damping = open ? 0.9985 : 0.982;
            const int start = toSamples (barIndex * bar + step * beat / 2.0);
            for (int v = 0; v < 3; ++v)
            {
                const int note = root + (v == 0 ? 0 : v == 1 ? 7 : 12);
                const int period = (int) std::lround (sr / midiToHz (note));
                std::vector<float> line ((size_t) period);
                float lpState = 0.0f;
                for (auto& x : line) // pick: bright noise, softened a little
                {
                    lpState += 0.6f * (noise.next() - lpState);
                    x = lpState;
                }
                const int strum = v * toSamples (0.006);
                size_t pos = 0;
                float prev = 0.0f;
                const int n = toSamples (length);
                for (int i = 0; i < n; ++i)
                {
                    const float cur = line[pos];
                    const float next = (float) damping * 0.5f * (cur + prev);
                    prev = cur;
                    line[pos] = next;
                    pos = (pos + 1) % line.size();
                    const float fade = i > n - 400 ? (float) (n - i) / 400.0f : 1.0f;
                    s.add (start + strum + i, 0.32f * cur * fade, v == 1 ? -0.2f : 0.2f);
                }
            }
        }
    }
    return s;
}

// A formant "singer" with strong S sounds, so the de-esser has something to catch.
Stereo makeVocal()
{
    Stereo s (songLength);
    dsp::Noise noise;
    struct Vowel { float f[3]; float g[3]; };
    const Vowel A { { 800, 1150, 2900 }, { 1.0f, 0.5f, 0.2f } };
    const Vowel E { { 500, 1800, 2550 }, { 1.0f, 0.45f, 0.25f } };
    const Vowel I { { 300, 2300, 3000 }, { 1.0f, 0.35f, 0.25f } };
    const Vowel O { { 480, 820, 2800 }, { 1.0f, 0.55f, 0.15f } };
    struct Syllable { double beatPos, beats; int midi; const Vowel* vowel; bool sibilant; };
    const Syllable phrase[] = {
        { 0.0, 1.5, 69, &A, true },  { 2.0, 1.0, 72, &I, true }, { 3.0, 0.9, 71, &E, false }, // sa-si-e
        { 4.0, 1.5, 69, &O, true },  { 6.0, 1.8, 65, &A, true },                              // so-sa
        { 8.0, 1.5, 67, &E, true },  { 10.0, 1.0, 64, &I, true }, { 11.0, 0.9, 67, &A, false },
        { 12.0, 1.5, 67, &O, true }, { 14.0, 1.8, 62, &E, true },
    };
    dsp::Svf formant[3], sibHp, sibBp;
    sibHp.setup (dsp::Svf::Type::highPass, sr, 4800.0f, 0.7f);
    sibBp.setup (dsp::Svf::Type::bandPass, sr, 7200.0f, 1.3f);
    double phase = 0.0, vibPhase = 0.0;
    float tilt = 0.0f;
    for (int rep = 0; rep < songBars / 4; ++rep)
    {
        for (const auto& syl : phrase)
        {
            const double startT = rep * 4 * bar + syl.beatPos * beat;
            const double sibLen = syl.sibilant ? 0.11 : 0.0;
            if (syl.sibilant)
            {
                const int st = toSamples (startT);
                for (int i = 0; i < toSamples (sibLen + 0.03); ++i)
                {
                    const double t = i / sr;
                    const double env = std::min (1.0, t / 0.015) * std::min (1.0, (sibLen + 0.03 - t) / 0.03);
                    const float n = noise.next();
                    s.add (st + i, 0.42f * (float) env * (0.6f * sibBp.process (n, 0) + 0.4f * sibHp.process (n, 0)));
                }
            }
            const int st = toSamples (startT + sibLen);
            const double len = syl.beats * beat - sibLen;
            for (int f = 0; f < 3; ++f)
                formant[f].setup (dsp::Svf::Type::bandPass, sr, syl.vowel->f[f], syl.vowel->f[f] / (70.0f + 30.0f * (float) f));
            for (int i = 0; i < toSamples (len); ++i)
            {
                const double t = i / sr;
                vibPhase += 5.5 / sr;
                const double vib = t > 0.18 ? 0.35 * std::sin (2.0 * juce::MathConstants<double>::pi * vibPhase) : 0.0;
                const double f0 = midiToHz (syl.midi + vib);
                phase = std::fmod (phase + f0 / sr, 1.0);
                const float pulse = (float) (2.0 * phase - 1.0);
                tilt += 0.25f * (pulse - tilt);
                float y = 0.0f;
                for (int f = 0; f < 3; ++f)
                    y += syl.vowel->g[f] * formant[f].process (tilt, 0);
                const double env = std::min (1.0, t / 0.03) * std::min (1.0, (len - t) / 0.06);
                s.add (st + i, 0.9f * y * (float) env);
            }
        }
    }
    return s;
}

struct Stems
{
    Stereo kick = makeKick(), snare = makeSnare(), hats = makeHats(), bass = makeBass(), keys = makeKeys(),
           pad = makePad(), pluck = makePluck(), guitar = makeGuitar(), vocal = makeVocal();
};

Stereo mixStems (std::initializer_list<std::pair<const Stereo*, float>> parts, float peakDb)
{
    Stereo out (songLength);
    for (auto [stem, gain] : parts)
        for (int i = 0; i < songLength; ++i)
        {
            out.l[(size_t) i] += gain * stem->l[(size_t) i];
            out.r[(size_t) i] += gain * stem->r[(size_t) i];
        }
    float peak = 1.0e-6f;
    for (int i = 0; i < songLength; ++i)
        peak = std::max ({ peak, std::abs (out.l[(size_t) i]), std::abs (out.r[(size_t) i]) });
    const float g = juce::Decibels::decibelsToGain (peakDb) / peak;
    for (int i = 0; i < songLength; ++i)
    {
        out.l[(size_t) i] *= g;
        out.r[(size_t) i] *= g;
    }
    return out;
}

//==============================================================================
// The script: what each effect plays, how it is set when switched on, and which
// knobs move during the tweak (keyframes over 0..1 of the tweak section).
struct Move
{
    juce::String param;                     // name inside the effect, e.g. "drive"
    std::vector<std::pair<float, float>> keys; // (position 0..1, plain value)
    bool caption = true;                    // name it under the editor while it moves
};

struct Scene
{
    EffectId effect;
    std::function<Stereo (const Stems&)> source;
    std::vector<std::pair<juce::String, float>> on; // settings for the "on" section
    std::vector<Move> tweak;
    bool advancedView = false;
};

std::vector<Scene> makeScript()
{
    using E = EffectId;
    auto full = [] (float peakDb) {
        return [peakDb] (const Stems& s) {
            return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.8f }, { &s.hats, 0.8f }, { &s.bass, 0.9f },
                               { &s.keys, 0.8f }, { &s.pad, 0.7f }, { &s.pluck, 0.5f } }, peakDb);
        };
    };
    constexpr float peak = -4.0f; // source level; Maisteri and Kuri-Kalle get a quieter mix to push
    auto drums = [] (const Stems& s) { return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.9f }, { &s.hats, 1.0f } }, peak); };

    return {
        { E::iikuu, full (peak),
          { { "b2gain", 3.0f }, { "b3gain", -3.0f }, { "b5gain", 5.0f } },
          { { "b1freq", { { 0.0f, 20.0f }, { 0.4f, 1200.0f }, { 0.5f, 1200.0f }, { 0.62f, 20.0f } } },
            { "b6freq", { { 0.0f, 22000.0f }, { 0.6f, 22000.0f }, { 0.86f, 900.0f }, { 1.0f, 22000.0f } } } } },
        { E::moltibandi, full (peak),
          { { "lowamount", 70.0f }, { "midamount", 60.0f }, { "highamount", 70.0f }, { "speed", 60.0f }, { "upward", 30.0f },
            { "lowgain", 5.0f }, { "midgain", 5.0f }, { "highgain", 5.0f } }, // make up the level the compression takes
          { { "upward", { { 0.0f, 30.0f }, { 0.5f, 100.0f } } },
            { "highamount", { { 0.3f, 70.0f }, { 0.8f, 100.0f } } },
            { "lowamount", { { 0.4f, 70.0f }, { 0.9f, 100.0f } } } } },
        { E::masteri, full (-12.0f),
          { { "loudness", 5.0f }, { "intensity", 60.0f }, { "width", 120.0f } },
          { { "loudness", { { 0.0f, 5.0f }, { 0.55f, 14.0f } } },
            { "width", { { 0.35f, 120.0f }, { 0.9f, 200.0f } } } } },
        { E::presoori,
          [] (const Stems& s) { return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.9f }, { &s.hats, 1.0f } }, -8.0f); },
          { { "threshold", -26.0f }, { "ratio", 6.0f }, { "attack", 20.0f }, { "release", 80.0f }, { "character", 2.0f } },
          { { "threshold", { { 0.0f, -26.0f }, { 0.45f, -50.0f } } },
            { "attack", { { 0.45f, 20.0f }, { 0.7f, 0.1f }, { 1.0f, 50.0f } } } } },
        { E::diilei,
          [] (const Stems& s) { return mixStems ({ { &s.pluck, 1.0f }, { &s.pad, 0.25f } }, peak); },
          { { "sync", 0.0f }, { "time", (float) (beat * 750.0) }, { "feedback", 45.0f }, { "level", 55.0f }, { "mode", 1.0f }, { "tone", 6000.0f } },
          { { "feedback", { { 0.0f, 45.0f }, { 0.35f, 95.0f }, { 0.8f, 95.0f }, { 1.0f, 40.0f } } },
            { "time", { { 0.35f, (float) (beat * 750.0) }, { 0.6f, 110.0f }, { 0.85f, (float) (beat * 750.0) } } } },
          true },
        { E::riiverbi,
          [] (const Stems& s) { return mixStems ({ { &s.keys, 1.0f }, { &s.snare, 0.8f }, { &s.kick, 0.5f } }, peak); },
          { { "mode", 1.0f }, { "size", 60.0f }, { "decay", 2.5f }, { "predelay", 20.0f }, { "level", 35.0f } },
          { { "decay", { { 0.0f, 2.5f }, { 0.5f, 12.0f } } },
            { "size", { { 0.0f, 60.0f }, { 0.5f, 100.0f } } },
            { "level", { { 0.2f, 35.0f }, { 0.7f, 70.0f } } } } },
        { E::flainsari,
          [] (const Stems& s) { return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.9f }, { &s.hats, 1.0f }, { &s.pad, 0.6f } }, peak); },
          { { "style", 0.0f }, { "rate", 0.25f }, { "depth", 70.0f }, { "feedback", 60.0f } },
          { { "feedback", { { 0.0f, 60.0f }, { 0.4f, 92.0f } } },
            { "manual", { { 0.2f, 2.5f }, { 0.5f, 0.3f }, { 0.8f, 8.0f }, { 1.0f, 2.5f } } } } },
        { E::feisseri,
          [] (const Stems& s) { return mixStems ({ { &s.keys, 1.0f }, { &s.pad, 0.8f }, { &s.hats, 0.6f } }, peak); },
          { { "style", 0.0f }, { "stages", 1.0f }, { "rate", 0.4f }, { "depth", 70.0f }, { "feedback", 40.0f } },
          { { "rate", { { 0.0f, 0.4f }, { 0.5f, 5.0f }, { 0.8f, 5.0f }, { 1.0f, 0.4f } } },
            { "feedback", { { 0.0f, 40.0f }, { 0.5f, 85.0f } } } } },
        { E::dissari,
          [] (const Stems& s) { return mixStems ({ { &s.guitar, 1.0f } }, peak); },
          { { "drive", 22.0f }, { "character", 11.0f }, { "cabinet", 3.0f } },
          { { "drive", { { 0.0f, 22.0f }, { 0.35f, 4.0f }, { 0.7f, 44.0f } } },
            { "tone", { { 0.6f, 0.0f }, { 0.8f, -80.0f }, { 1.0f, 70.0f } } } } },
        { E::bittikrassari,
          [] (const Stems& s) { return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.9f }, { &s.hats, 1.0f }, { &s.bass, 0.9f } }, peak); },
          { { "bits", 8.0f }, { "rate", 11025.0f } },
          { { "bits", { { 0.0f, 8.0f }, { 0.4f, 2.5f }, { 0.55f, 2.5f }, { 0.7f, 8.0f } } },
            { "rate", { { 0.55f, 11025.0f }, { 0.85f, 1200.0f }, { 1.0f, 11025.0f } } } } },
        { E::nakkimuki, drums,
          { { "fat", 50.0f }, { "grease", 30.0f }, { "lard", 30.0f } },
          { { "lard", { { 0.0f, 30.0f }, { 0.5f, 100.0f } } },
            { "fat", { { 0.4f, 50.0f }, { 0.85f, 100.0f } } } } },
        { E::limitteri, full (-12.0f),
          { { "gain", 6.0f }, { "style", 1.0f } },
          { { "gain", { { 0.0f, 6.0f }, { 0.7f, 20.0f } } } } },
        { E::diiassari,
          [] (const Stems& s) { return mixStems ({ { &s.vocal, 1.0f }, { &s.pad, 0.15f } }, peak); },
          { { "threshold", -32.0f }, { "freq", 6500.0f }, { "range", 14.0f } },
          { { "listen", { { 0.0f, 1.0f }, { 0.33f, 1.0f }, { 0.34f, 0.0f } } },
            { "range", { { 0.34f, 14.0f }, { 0.7f, 24.0f } } },
            { "threshold", { { 0.34f, -32.0f }, { 0.7f, -40.0f } } } } },
        { E::chorus,
          [] (const Stems& s) { return mixStems ({ { &s.pad, 1.0f }, { &s.pluck, 0.6f } }, peak); },
          // The "Guitar: Acoustic Shimmer" preset (Eetu's pick); the tweak only deepens and widens
          // it gently (fast, deep settings turn a chorus into vibrato, which sounded out of tune).
          { { "style", 2.0f }, { "rate", 0.35f }, { "depth", 18.0f }, { "voices", 1.0f }, { "level", 45.0f },
            { "delay", 10.0f }, { "lowcut", 250.0f } },
          { { "depth", { { 0.0f, 18.0f }, { 0.5f, 35.0f }, { 1.0f, 25.0f } } },
            { "width", { { 0.2f, 100.0f }, { 0.7f, 140.0f } } } } },
        { E::loyly,
          [] (const Stems& s) { return mixStems ({ { &s.keys, 1.0f }, { &s.kick, 0.8f }, { &s.snare, 0.6f }, { &s.hats, 0.6f }, { &s.bass, 0.8f } }, peak); },
          { { "character", 1.0f }, { "warmth", 60.0f }, { "grain", 30.0f }, { "tone", -20.0f }, { "wobble", 15.0f } },
          { { "character", { { 0.0f, 4.0f } } },
            { "crackle", { { 0.0f, 45.0f } }, false }, // an Advanced knob: set, but not named
            { "wobble", { { 0.0f, 15.0f }, { 0.5f, 80.0f }, { 1.0f, 60.0f } } },
            { "warmth", { { 0.4f, 60.0f }, { 0.85f, 95.0f } } } } },
        { E::suodatin,
          [] (const Stems& s) { return mixStems ({ { &s.kick, 1.0f }, { &s.snare, 0.8f }, { &s.hats, 0.8f }, { &s.bass, 0.9f },
                                                   { &s.pad, 0.8f }, { &s.pluck, 0.7f } }, peak); },
          { { "type", 4.0f }, { "cutoff", 600.0f }, { "resonance", 45.0f }, { "drive", 25.0f },
            { "lfosync", 1.0f }, { "lfonote", 6.0f } }, // the LFO waits on 1/8 notes for the wobble at the end
          { { "cutoff", { { 0.0f, 600.0f }, { 0.4f, 9000.0f }, { 0.5f, 9000.0f }, { 0.68f, 450.0f } } },
            { "resonance", { { 0.0f, 45.0f }, { 0.4f, 80.0f } } },
            { "lfodepth", { { 0.66f, 0.0f }, { 0.8f, 60.0f } } } } },
    };
}

/** Normalised (0..1) value of a move at position u, eased between keyframes. */
float moveValue (const Move& m, juce::RangedAudioParameter& p, float u)
{
    const auto& k = m.keys;
    auto norm = [&] (float plain) { return p.convertTo0to1 (plain); };
    if (u <= k.front().first)
        return norm (k.front().second);
    for (size_t i = 1; i < k.size(); ++i)
        if (u <= k[i].first)
        {
            const float t = (u - k[i - 1].first) / std::max (1.0e-6f, k[i].first - k[i - 1].first);
            const float e = t * t * (3.0f - 2.0f * t);
            return juce::jmap (e, norm (k[i - 1].second), norm (k[i].second));
        }
    return norm (k.back().second);
}

//==============================================================================
class Reel
{
public:
    Reel (const juce::File& outDirIn) : outDir (outDirIn)
    {
        processor.setNonRealtime (true);
        processor.setPlayConfigDetails (2, 2, sr, frameSamples);
        processor.prepareToPlay (sr, frameSamples);
    }

    bool openVideo()
    {
        const auto path = outDir.getChildFile ("video-only.mp4").getFullPathName();
        const auto cmd = "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s " + juce::String (videoW) + "x"
                         + juce::String (videoH) + " -r " + juce::String (fps)
                         + " -i - -c:v libx264 -preset medium -crf 19 -pix_fmt yuv420p \"" + path + "\"";
        video = popen (cmd.toRawUTF8(), "w");
        return video != nullptr;
    }

    void closeVideo()
    {
        if (video != nullptr)
            pclose (video);
        video = nullptr;
    }

    void titleCard (const Stereo& music, double seconds, bool intro)
    {
        const int frames = (int) (seconds * fps);
        chapters.push_back ({ {}, intro ? "Intro" : "Outro", {}, 0, framesWritten, -1, -1, framesWritten + frames });
        for (int f = 0; f < frames; ++f)
        {
            const int start = f * frameSamples;
            for (int i = 0; i < frameSamples; ++i)
            {
                const int n = start + i;
                const float u = (float) n / (float) (frames * frameSamples);
                const float gain = intro ? std::min (1.0f, u * 1.6f) * 0.7f : 0.7f * (1.0f - u);
                const int src = n % music.size();
                audioL.push_back (music.l[(size_t) src] * gain);
                audioR.push_back (music.r[(size_t) src] * gain);
            }
            if (audioOnly)
            {
                writeFrame ({});
                continue;
            }
            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            drawTitle (g, intro, (float) f / (float) frames);
            writeFrame (frame);
        }
    }

    void scene (const Scene& sc, int number, int total)
    {
        auto& state = processor.getState();
        const auto& info = getEffectInfo (sc.effect);
        const juce::String key (info.key.data(), info.key.size());

        auto* effectParam = state.getParameter (ParamIDs::effect);
        effectParam->setValueNotifyingHost (effectParam->convertTo0to1 ((float) sc.effect));
        processor.serviceEffects();
        processor.setUiAdvanced (sc.advancedView);

        auto* bypass = state.getParameter (ParamIDs::bypass);
        auto set = [&] (const juce::String& name, float plain) {
            if (auto* p = state.getParameter (key + "." + name))
                p->setValueNotifyingHost (p->convertTo0to1 (plain));
            else
                std::fprintf (stderr, "unknown parameter %s.%s\n", key.toRawUTF8(), name.toRawUTF8());
        };
        for (auto& [name, v] : sc.on)
            set (name, v);
        bypass->setValueNotifyingHost (1.0f);
        processor.getEffectHost().get ((int) sc.effect).reset();

        std::unique_ptr<juce::AudioProcessorEditor> editor (audioOnly ? nullptr : processor.createEditor());
        if (editor != nullptr)
            editor->setSize (EditorView::baseWidth, EditorView::baseHeight);
        auto* view = editor != nullptr ? dynamic_cast<EditorView*> (editor->getChildComponent (0)) : nullptr;

        juce::StringArray tweakNames;
        const auto prefix = juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()) + " ";
        for (auto& m : sc.tweak)
            if (auto* p = state.getParameter (key + "." + m.param); p != nullptr && m.caption)
                tweakNames.addIfNotAlreadyThere (p->getName (64).fromFirstOccurrenceOf (prefix, false, false));

        const Stereo music = sc.source (stems);
        const double offEnd = 2 * bar, onEnd = 4 * bar, tweakEnd = 7 * bar;
        const int frames = (int) std::ceil (tweakEnd * fps);
        chapters.push_back ({ key, juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()),
                              juce::String::fromUTF8 (info.category.data(), (int) info.category.size()), number, framesWritten,
                              framesWritten + (int) std::ceil (offEnd * fps), framesWritten + (int) std::ceil (onEnd * fps),
                              framesWritten + frames });
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;

        for (int f = 0; f < frames; ++f)
        {
            const double t = (double) f / fps;
            const int section = t < offEnd ? 0 : t < onEnd ? 1 : 2;
            bypass->setValueNotifyingHost (section == 0 ? 1.0f : 0.0f);
            if (section == 2)
            {
                const float u = (float) ((t - onEnd) / (tweakEnd - onEnd));
                for (auto& m : sc.tweak)
                    if (auto* p = state.getParameter (key + "." + m.param))
                        p->setValueNotifyingHost (moveValue (m, *p, u));
            }

            // The "on" section replays the same two bars as the "off" section, so switching the
            // effect on never coincides with a chord change (which sounded like the effect moving
            // the pitch). The tweak section carries on from there. The jump back is crossfaded.
            const int start = f * frameSamples;
            const int replay = toSamples (offEnd), xfade = toSamples (0.02);
            auto sampleAt = [&music] (const std::vector<float>& ch, int src) {
                return src >= 0 && src < music.size() ? ch[(size_t) src] : 0.0f;
            };
            for (int i = 0; i < frameSamples; ++i)
            {
                const int n = start + i, src = n < replay ? n : n - replay;
                const float jump = n < replay ? 1.0f : std::min (1.0f, (float) (n - replay) / (float) xfade);
                buf.setSample (0, i, sampleAt (music.l, src) * jump + sampleAt (music.l, n) * (1.0f - jump));
                buf.setSample (1, i, sampleAt (music.r, src) * jump + sampleAt (music.r, n) * (1.0f - jump));
            }
            processor.processBlock (buf, midi);
            const int fadeIn = toSamples (0.01), fadeOut = toSamples (0.12);
            const int totalSamples = frames * frameSamples;
            for (int i = 0; i < frameSamples; ++i)
            {
                const int n = start + i;
                const float g = std::min ({ 1.0f, (float) n / (float) fadeIn, (float) (totalSamples - n) / (float) fadeOut });
                audioL.push_back (buf.getSample (0, i) * g);
                audioR.push_back (buf.getSample (1, i) * g);
            }
            if (audioOnly)
            {
                writeFrame ({});
                continue;
            }

            if (view != nullptr)
                view->pollNow();
            const auto shot = editor->createComponentSnapshot (editor->getLocalBounds(), true, editorScale);

            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            const float sectionProgress = section == 0 ? (float) (t / offEnd)
                                        : section == 1 ? (float) ((t - offEnd) / (onEnd - offEnd))
                                                       : (float) ((t - onEnd) / (tweakEnd - onEnd));
            drawSceneFrame (g, info, shot, number, total, section, sectionProgress, (float) (t / tweakEnd), tweakNames);
            writeFrame (frame);

            if (f == (int) ((onEnd + 1.0) * fps) || f == (int) ((onEnd + 4.0) * fps))
                saveStill (frame, juce::String (number).paddedLeft ('0', 2) + "_" + key + (f < (int) ((onEnd + 2.0) * fps) ? "_a" : "_b"));
        }

        bypass->setValueNotifyingHost (0.0f);
        editor.reset();
    }

    void writeAudio() const
    {
        // 24-bit PCM WAV, written by hand (the plugin target doesn't link the audio-format readers).
        const auto file = outDir.getChildFile ("afax-demo-reel.wav");
        file.deleteFile();
        juce::FileOutputStream os (file);
        const auto frames = (juce::uint32) audioL.size();
        const juce::uint32 dataBytes = frames * 2 * 3;
        os.write ("RIFF", 4);
        os.writeInt ((int) (36 + dataBytes));
        os.write ("WAVEfmt ", 8);
        os.writeInt (16);
        os.writeShort (1);
        os.writeShort (2);
        os.writeInt ((int) sr);
        os.writeInt ((int) sr * 2 * 3);
        os.writeShort (6);
        os.writeShort (24);
        os.write ("data", 4);
        os.writeInt ((int) dataBytes);
        float maxPeak = 1.0e-6f;
        for (juce::uint32 i = 0; i < frames; ++i)
            maxPeak = std::max ({ maxPeak, std::abs (audioL[i]), std::abs (audioR[i]) });
        const float safety = std::min (1.0f, juce::Decibels::decibelsToGain (-1.0f) / maxPeak);
        std::vector<char> bytes;
        bytes.reserve (dataBytes);
        for (juce::uint32 i = 0; i < frames; ++i)
            for (const auto* ch : { &audioL, &audioR })
            {
                const auto v = (int) std::lround (juce::jlimit (-1.0f, 1.0f, (*ch)[i] * safety) * 8388607.0f);
                bytes.push_back ((char) (v & 0xff));
                bytes.push_back ((char) ((v >> 8) & 0xff));
                bytes.push_back ((char) ((v >> 16) & 0xff));
            }
        os.write (bytes.data(), bytes.size());
    }

    const Stems stems;
    std::vector<Scene> script = makeScript();

private:
    void writeFrame (const juce::Image& img)
    {
        if (video == nullptr)
        {
            framesWritten += audioOnly ? 1 : 0;
            return;
        }
        const juce::Image::BitmapData data (img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < videoH; ++y)
            std::fwrite (data.getLinePointer (y), 4, (size_t) videoW, video);
        ++framesWritten;
    }

    void saveStill (const juce::Image& img, const juce::String& name)
    {
        const auto file = outDir.getChildFile ("stills").getChildFile (name + ".png");
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    static juce::Colour col (std::uint32_t c) { return juce::Colour (c); }
    static juce::Font font (float size, bool bold) { return juce::FontOptions ("Inter", size, bold ? juce::Font::bold : juce::Font::plain); }

    void drawBackdrop (juce::Graphics& g, const Palette& pal)
    {
        g.setGradientFill (juce::ColourGradient (col (pal.background).brighter (0.15f), 0.0f, 0.0f,
                                                 col (pal.background).darker (0.7f), 0.0f, (float) videoH, false));
        g.fillAll();
        g.setColour (col (pal.primary).withAlpha (0.08f));
        g.fillEllipse (-300.0f, 500.0f, 900.0f, 900.0f);
        g.fillEllipse ((float) videoW - 600.0f, -400.0f, 900.0f, 900.0f);
    }

    void drawSceneFrame (juce::Graphics& g, const EffectInfo& info, const juce::Image& shot, int number, int total,
                         int section, float sectionProgress, float sceneProgress, const juce::StringArray& tweakNames)
    {
        const auto& pal = info.palette;
        drawBackdrop (g, pal);
        const auto text = col (0xfff4f6fa);

        // Header
        g.setColour (text);
        g.setFont (font (40.0f, true));
        g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), 72, 30, 200, 56, juce::Justification::centredLeft);
        g.setColour (text.withAlpha (0.55f));
        g.setFont (font (24.0f, false));
        g.drawText ("demo reel", 196, 34, 300, 52, juce::Justification::centredLeft);
        g.setFont (font (28.0f, true));
        g.drawText (juce::String (number) + " / " + juce::String (total), videoW - 372, 30, 300, 56, juce::Justification::centredRight);

        // Editor, with a soft shadow
        const int ex = (videoW - shot.getWidth()) / 2, ey = 112;
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 40, { 0, 14 }).drawForRectangle (g, { ex, ey, shot.getWidth(), shot.getHeight() });
        g.drawImageAt (shot, ex, ey);

        // Footer: name, type and what is happening
        const int fy = ey + shot.getHeight() + 22;
        const juce::String name = juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size());
        const juce::String type = juce::String::fromUTF8 (info.category.data(), (int) info.category.size());
        g.setColour (text);
        g.setFont (font (44.0f, true));
        const int nameW = juce::GlyphArrangement::getStringWidthInt (font (44.0f, true), name);
        g.drawText (name, 72, fy, nameW + 10, 60, juce::Justification::centredLeft);
        g.setColour (text.withAlpha (0.6f));
        g.setFont (font (30.0f, false));
        g.drawText ("(" + type + ")", 72 + nameW + 18, fy + 4, 700, 56, juce::Justification::centredLeft);

        const juce::String labels[3] = { "OFF", "ON", "TWEAK" };
        const auto accent = col (pal.primary).getPerceivedBrightness() < 0.25f ? col (pal.accent) : col (pal.primary);
        int x = videoW - 72;
        juce::String detail = section == 2 ? tweakNames.joinIntoString (", ") : section == 0 ? "bypassed" : "effect on";
        g.setFont (font (26.0f, false));
        const int detailW = juce::GlyphArrangement::getStringWidthInt (font (26.0f, false), detail);
        x -= detailW;
        g.setColour (text.withAlpha (0.8f));
        g.drawText (detail, x, fy + 6, detailW + 4, 50, juce::Justification::centredLeft);
        x -= 20;
        for (int sct = 2; sct >= 0; --sct)
        {
            const int w = sct == 2 ? 130 : 86;
            x -= w;
            juce::Rectangle<float> pill ((float) x, (float) fy + 9, (float) w, 44.0f);
            const bool active = sct == section;
            g.setColour (active ? (sct == 0 ? juce::Colour (0xff5b6270) : accent) : text.withAlpha (0.08f));
            g.fillRoundedRectangle (pill, 22.0f);
            g.setColour (active ? (sct == 0 || accent.getPerceivedBrightness() < 0.6f ? text : juce::Colours::black) : text.withAlpha (0.4f));
            g.setFont (font (22.0f, true));
            g.drawText (labels[sct], pill, juce::Justification::centred);
            x -= 10;
        }
        juce::ignoreUnused (sectionProgress);

        // Progress through this effect
        const float barY = (float) videoH - 10.0f;
        g.setColour (text.withAlpha (0.08f));
        g.fillRect (0.0f, barY, (float) videoW, 10.0f);
        g.setColour (accent);
        g.fillRect (0.0f, barY, (float) videoW * sceneProgress, 10.0f);
    }

    void drawTitle (juce::Graphics& g, bool intro, float progress)
    {
        const auto& pal = getEffectInfo (EffectId::iikuu).palette;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff10161f), 0.0f, 0.0f, juce::Colour (0xff05080c), 0.0f, (float) videoH, false));
        g.fillAll();
        // A row of team colours, one per effect.
        const auto& all = getAllEffects();
        const float w = (float) videoW / (float) all.size();
        for (size_t i = 0; i < all.size(); ++i)
        {
            g.setColour (col (all[i].palette.primary).withAlpha (0.85f));
            g.fillRect ((float) i * w, (float) videoH * 0.70f, w, 8.0f);
        }
        const float alpha = intro ? std::min (1.0f, progress * 3.0f) : std::min (1.0f, (1.0f - progress) * 3.0f);
        const auto text = juce::Colour (0xfff4f6fa).withAlpha (alpha);
        g.setColour (text);
        g.setFont (font (180.0f, true));
        g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), 0, 250, videoW, 240, juce::Justification::centred);
        g.setColour (text.withMultipliedAlpha (0.75f));
        g.setFont (font (40.0f, false));
        g.drawText (intro ? "16 effects in one free plugin" : "VST3, FL Studio, CLAP and AU for Windows and Mac",
                    0, 500, videoW, 60, juce::Justification::centred);
        if (! intro)
        {
            g.setFont (font (30.0f, false));
            g.setColour (text.withMultipliedAlpha (0.55f));
            g.drawText ("github.com/derpmunster/afax", 0, 800, videoW, 50, juce::Justification::centred);
        }
        juce::ignoreUnused (pal);
    }

public:
    /** Where each part of the reel starts, for a website or a video page. Frame numbers;
        `on` and `tweak` are -1 for the title cards. */
    struct Chapter
    {
        juce::String key, name, type;
        int number = 0, start = 0, on = -1, tweak = -1, end = 0;
        juce::String title() const { return type.isEmpty() ? name : name + " (" + type + ")"; }
    };

    /** Writes the chapter timings three ways: timings.json (for a website), chapters.vtt
        (WebVTT chapters for an HTML5 <video> track) and timings.txt (a plain list that also
        works as YouTube chapters), plus chapters.ffmeta, which the final mux embeds in the MP4. */
    void writeTimings() const
    {
        auto secs = [] (int frame) { return (double) frame / fps; };
        auto clock = [&] (int frame, bool millis)
        {
            const double t = secs (frame);
            const int whole = (int) t, m = whole / 60, sec = whole % 60, ms = (int) std::lround ((t - whole) * 1000.0) % 1000;
            auto two = [] (int v) { return juce::String (v).paddedLeft ('0', 2); };
            return millis ? "00:" + two (m) + ":" + two (sec) + "." + juce::String (ms).paddedLeft ('0', 3)
                          : juce::String (m) + ":" + two (sec);
        };
        auto num = [&] (int frame) { return juce::String (secs (frame), 3); };
        const int total = chapters.empty() ? 0 : chapters.back().end;

        const auto reelTitle = juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X demo reel");
        juce::String json = "{\n  \"title\": \"" + reelTitle + "\",\n  \"duration\": " + num (total)
                            + ",\n  \"sections\": \"Each effect plays the same two bars bypassed (off), then on, then carries on with its knobs turned (tweak). Times are in seconds.\",\n  \"chapters\": [\n";
        juce::String vtt = "WEBVTT\n\n", txt, meta = ";FFMETADATA1\ntitle=" + reelTitle + "\n";
        for (size_t i = 0; i < chapters.size(); ++i)
        {
            const auto& c = chapters[i];
            json << "    { ";
            if (c.number > 0)
                json << "\"number\": " << c.number << ", \"key\": \"" << c.key << "\", \"name\": \"" << c.name << "\", \"type\": \"" << c.type
                     << "\", \"start\": " << num (c.start) << ", \"off\": " << num (c.start) << ", \"on\": " << num (c.on)
                     << ", \"tweak\": " << num (c.tweak) << ", \"end\": " << num (c.end);
            else
                json << "\"name\": \"" << c.name << "\", \"start\": " << num (c.start) << ", \"end\": " << num (c.end);
            json << " }" << (i + 1 < chapters.size() ? "," : "") << "\n";

            vtt << (int) i + 1 << "\n" << clock (c.start, true) << " --> " << clock (c.end, true) << "\n" << c.title() << "\n\n";
            meta << "[CHAPTER]\nTIMEBASE=1/1000\nSTART=" << juce::roundToInt (secs (c.start) * 1000.0)
                 << "\nEND=" << juce::roundToInt (secs (c.end) * 1000.0) << "\ntitle=" << c.title() << "\n";

            // YouTube wants the first chapter at 0:00 and none shorter than 10 s, so the title
            // cards are folded into the first and last effects in this list.
            if (c.number > 0)
                txt << clock (i == 1 ? 0 : c.start, false) << " " << c.title() << "\n";
        }
        json << "  ]\n}\n";
        outDir.getChildFile ("timings.json").replaceWithText (json, false, false, "\n");
        outDir.getChildFile ("chapters.vtt").replaceWithText (vtt, false, false, "\n");
        outDir.getChildFile ("timings.txt").replaceWithText (txt, false, false, "\n");
        outDir.getChildFile ("chapters.ffmeta").replaceWithText (meta, false, false, "\n");
    }

private:

    juce::File outDir;
    AfaxProcessor processor;
    FILE* video = nullptr;
    int framesWritten = 0;
public:
    bool audioOnly = false; // count frames for the timings, but draw and encode nothing
private:
    std::vector<Chapter> chapters;
    std::vector<float> audioL, audioR;
};
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                      : juce::File::getCurrentWorkingDirectory().getChildFile ("demo-reel"));
    bool quick = false, audioOnly = false;
    for (int i = 2; i < argc; ++i)
    {
        quick = quick || juce::String (argv[i]) == "--quick";
        audioOnly = audioOnly || juce::String (argv[i]) == "--audio-only";
    }
    outDir.createDirectory();

    Reel reel (outDir);
    reel.audioOnly = audioOnly;
    if (! audioOnly && ! reel.openVideo())
    {
        std::fprintf (stderr, "could not start ffmpeg\n");
        return 1;
    }

    const auto intro = mixStems ({ { &reel.stems.kick, 1.0f }, { &reel.stems.snare, 0.8f }, { &reel.stems.hats, 0.8f },
                                   { &reel.stems.bass, 0.9f }, { &reel.stems.keys, 0.8f }, { &reel.stems.pad, 0.7f } }, -8.0f);
    reel.titleCard (intro, 3.0, true);

    std::vector<int> order;
    for (int i = 0; i < (int) reel.script.size(); ++i)
        if (! quick || i == 0 || i == 8 || i == 15)
            order.push_back (i);

    for (size_t k = 0; k < order.size(); ++k)
    {
        const auto& sc = reel.script[(size_t) order[k]];
        std::fprintf (stderr, "%d/%d %s\n", (int) k + 1, (int) order.size(), getEffectInfo (sc.effect).key.data());
        reel.scene (sc, (int) sc.effect + 1, numEffects);
    }

    reel.titleCard (intro, 4.0, false);
    reel.closeVideo();
    reel.writeAudio();
    reel.writeTimings();

    if (audioOnly)
    {
        outDir.getChildFile ("chapters.ffmeta").deleteFile();
        const auto wav = outDir.getChildFile ("afax-demo-reel.wav").getFullPathName();
        const auto mp3 = outDir.getChildFile ("afax-demo-reel-audio.mp3").getFullPathName();
        const int rc = std::system (("ffmpeg -loglevel error -y -i \"" + wav + "\" -codec:a libmp3lame -b:a 192k \"" + mp3 + "\"").toRawUTF8());
        std::printf ("%s\n", mp3.toRawUTF8());
        return rc == 0 ? 0 : 1;
    }

    const auto v = outDir.getChildFile ("video-only.mp4").getFullPathName();
    const auto a = outDir.getChildFile ("afax-demo-reel.wav").getFullPathName();
    const auto o = outDir.getChildFile ("afax-demo-reel.mp4").getFullPathName();
    const auto meta = outDir.getChildFile ("chapters.ffmeta").getFullPathName();
    const auto cmd = "ffmpeg -loglevel error -y -i \"" + v + "\" -i \"" + a + "\" -i \"" + meta
                     + "\" -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c:v copy -c:a aac -b:a 256k -movflags +faststart -shortest \""
                     + o + "\"";
    const int rc = std::system (cmd.toRawUTF8());
    if (rc == 0)
    {
        outDir.getChildFile ("video-only.mp4").deleteFile();
        outDir.getChildFile ("chapters.ffmeta").deleteFile();
    }
    std::printf ("%s\n", o.toRawUTF8());
    return rc == 0 ? 0 : 1;
}
