// Renders the ÄfÄX demo reel: seven minutes at 120 BPM, cut on bar lines, that plays real
// source loops through the real plugin code while the editor is filmed at 30 fps.
//
// The script follows docs/prompts/DEMO_REEL.md (Eetu, 2026-12-22): every one of the 24 effects gets
// a scene with sound, at least two controls slide in each, the changes are dramatic, and where one
// is subtle the effect goes off and on and the picture under the window shows what it did. Every
// reel shows long, ethereal reverb, also with delay, and lets it ring out after the music stops.
// Then come the stacks: one built up on a voice, and eight at work on the eight tracks of a NiilBongo
// kit. It ends with one song that uses all 24 at once.
//
// While an effect is on, its scene is as loud as the untouched source in the same bars, within 1 LU
// (ITU-R BS.1770, K-weighted). Only the limiter's scene gets louder, and says by how much.
//
// Usage: afax_demo_reel <output-dir> --loops <folder> [--audio-only | --stills] [--only 3,7]
//   <folder> holds the loops that loopNames lists, as .wav at 120 BPM in A, cut on bar lines
//   (any rate or format ffmpeg reads). tools/reel/make_recorded_loops.py writes the guitars, the bass
//   guitar and the piano from recordings, tools/reel/make_kit_loops.py the kit from NiilBongo, and
//   tools/reel/make_standin_loops.py stand-ins for the rest.
//   Writes afax-demo-reel.mp4 (with chapters), afax-demo-reel.wav, afax-demo-reel-audio.mp3,
//   timings.json, chapters.vtt, timings.txt, cue-sheet.md, a presets/ folder with one .afaxpreset
//   file per plugin in a scene, and a few stills. Needs ffmpeg on the PATH.
//   --audio-only skips the pictures (seconds instead of minutes). --stills draws only one frame per
//   second, into stills/, to look the pictures over before the film is made. --only renders just those
//   scenes (1 = the first; the kit and the finale come after the last).
#include "Movement.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "StackPresets.h"
#include "reel/SoundPicture.h"
#include "ui/Pictograms.h"
#include "ui/Type.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <set>

namespace
{
using namespace afax;
using namespace afax::reel;

constexpr int videoW = 1920, videoH = 1080;
const juce::String afaxName = juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X");
const juce::String siteUrl = "eetusalin.fi/projects/afax/";

constexpr const char* loopNames[] { "drums", "bass", "keys", "pad", "synth", "organ", "strums", "riff", "bassguitar", "piano", "singer", "ballad", "vocal", "vocalchop", "sibilant",
                                    "kit1", "kit2", "kit3", "kit4", "kit5", "kit6", "kit7", "kit8" };

constexpr const char* kitName = "Synthwave"; // the kit of NiilBongo, Eetu's drum synth, that tools/reel/make_kit_loops.py plays
constexpr double kitPeakDb = -2.5;           // how high the hits may go

/** Other people's recordings in the film. Their licence asks for these names wherever it is shown. */
struct Credit
{
    const char *heard, *work, *shortName, *people, *source, *changes;
};
constexpr Credit credits[] {
    { "strummed guitar", "GuitarSet", "Qingyang Xi et al.", "Qingyang Xi, Rachel M. Bittner, Johan Pauwels, Xuzhou Ye, Juan P. Bello",
      "https://zenodo.org/records/3371780", "shortened, retimed and retuned" },
    { "electric guitar riff", "Guitar-TECHS", "Hegel Pedroza et al.", "Hegel Emmanuel Pedroza Villalobos, Termeh Taheri, Wallace Abreu, Ryan Corey, Iran R. Roman",
      "https://zenodo.org/records/14963133", "shortened, retimed, retuned and brightened" },
    { "singer", "VocalSet", "Julia Wilkins et al.", "Julia Wilkins, Prem Seetharaman, Alison Wahl, Bryan Pardo",
      "https://zenodo.org/records/1193957", "shortened, retuned and bent out of tune" },
};
constexpr const char *creditLicence = "CC BY 4.0", *creditLicenceUrl = "https://creativecommons.org/licenses/by/4.0/";

//==============================================================================
/** The song position, so that whatever follows the song lands on its bars. Every scene starts on
    bar 9, which begins a new group for every pattern (they last up to four bars). */
struct Song : juce::AudioPlayHead
{
    double beats = 0.0; // into the scene; < 0 = pre-roll
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setPpqPosition (32.0 + beats);
        info.setIsPlaying (true);
        return info;
    }
};

/** One plugin's settings: a factory preset and/or plain values, by the control's name inside the
    effect ("cutoff") or one that every effect has ("amount", "focus_low"). */
struct Setting
{
    EffectId effect;
    juce::String preset;
    std::vector<std::pair<juce::String, float>> values {};
    bool advanced = false; // which page the window shows
};

/** A control that moves: plain values at times in bars, counted from where the effect comes on. */
struct Move
{
    juce::String param;
    std::vector<std::pair<float, float>> at;
    bool jumps = false; // from value to value instead of gliding
    int plugin = 0;     // 1 = the second plugin of a pair; in a stack, the place in the chain
};

/** What a scene sounded like. */
struct Take
{
    Stereo before, after;   // the source and the result, at the same moments
    std::vector<char> on;   // for every video frame: is the effect heard?
    std::vector<char> settled {}; // the same, over the last two bars of music: what the scene ends up with
};

/** How far the notes are from the nearest semitone, in cents: the middle of all the moments where the effect is on. */
int outOfTune (const Stereo& s, const std::vector<char>& on)
{
    std::vector<float> off;
    for (size_t f = 0; f < on.size(); ++f)
        if (on[f])
            if (const float n = SoundPicture::noteAt (s, (int) f * frameSamples); n > 0.0f)
                off.push_back (100.0f * std::abs (n - std::round (n)));
    if (off.empty())
        return 0;
    std::nth_element (off.begin(), off.begin() + (std::ptrdiff_t) (off.size() / 2), off.end());
    return juce::roundToInt (off[off.size() / 2]);
}

struct Scene
{
    juce::String section, title;
    juce::String source;                  // what plays, for the cue sheet and the screen
    std::function<const Stereo& ()> audio;
    Setting fx;
    std::optional<Setting> second {};     // a second plugin after the first; both windows show
    juce::String stack {};                // a ready-made stack instead: one window with the whole chain; `fx` names its first effect and what to change in it
    std::vector<float> comesOn {};        // the bar where each effect of the stack is switched on (default: all at once)
    int dryBars = 1, wetBars = 3, tailBars = 0; // tail: the source is silent and the effect rings out
    std::vector<int> bars {};             // which bar of the loop each bar plays (default: the wet part starts over from the first)
    std::vector<Move> moves {};
    std::vector<std::pair<float, float>> off {};   // stretches (in bars, from where the effect comes on) with the effect off again
    std::vector<std::pair<float, float>> delta {}; // stretches where only the difference plays
    SoundPicture::Kind picture = SoundPicture::Kind::spectrum;
    juce::StringArray show {};            // the controls shown large; "2:level" belongs to the second plugin
    juce::StringArray notes {};           // one or two short lines
    std::function<juce::String (const Take&)> fact {}; // one measured number
    bool getsLouder = false;              // the limiter: its level rises on purpose
    float rideBars = 0.75f;               // how far the level match looks to each side
    float heldFrom = 1.0e6f;              // from this bar on the effect sings by itself: there is nothing to match, so the level stays
    float pictureRange = 12.0f;           // dB, for Kind::change
    float quieter = 0.0f;                 // dB: for hits so tall that they would hold the whole film's level down
    bool rings = false;                   // the source has a tail of its own: it plays on through the tail bars
};

/** Where a move is, 0..1 along the control's travel. Hands start and stop gently. */
float moveValue (const Move& m, const juce::RangedAudioParameter& p, float bars)
{
    const auto& k = m.at;
    if (bars < k.front().first)
        return p.convertTo0to1 (k.front().second);
    for (size_t i = 1; i < k.size(); ++i)
        if (bars < k[i].first)
        {
            if (m.jumps)
                return p.convertTo0to1 (k[i - 1].second);
            const float t = (bars - k[i - 1].first) / std::max (1.0e-6f, k[i].first - k[i - 1].first);
            return juce::jmap (0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t), p.convertTo0to1 (k[i - 1].second), p.convertTo0to1 (k[i].second));
        }
    return p.convertTo0to1 (k.back().second);
}

bool within (const std::vector<std::pair<float, float>>& stretches, float bars)
{
    return std::any_of (stretches.begin(), stretches.end(), [bars] (auto& s) { return bars >= s.first && bars < s.second; });
}

//==============================================================================
// Measured numbers for the screen.

/** Loudest moments of the parts with the effect on (the top twentieth of 10 ms peaks), in dB. */
double loudMoments (const Stereo& s, const std::vector<char>& on)
{
    std::vector<float> peaks;
    for (int i = 0; i + 480 <= s.size(); i += 480)
        if (on[(size_t) std::min ((int) on.size() - 1, i / frameSamples)])
        {
            float p = 0.0f;
            for (int k = i; k < i + 480; ++k)
                p = std::max ({ p, std::abs (s.l[(size_t) k]), std::abs (s.r[(size_t) k]) });
            peaks.push_back (p);
        }
    std::sort (peaks.begin(), peaks.end(), std::greater<>());
    double sum = 0.0;
    const size_t n = std::max<size_t> (1, peaks.size() / 20);
    for (size_t i = 0; i < std::min (n, peaks.size()); ++i)
        sum += peaks[i];
    return 20.0 * std::log10 (std::max (1.0e-6, sum / (double) n));
}

/** Power between two frequencies over the parts with the effect on, in dB. */
double bandLevel (const Stereo& s, const std::vector<char>& on, float low, float high)
{
    Spectrum spectrum (12);
    double sum = 0.0;
    int n = 0;
    for (int f = 0; f < (int) on.size(); ++f)
        if (on[(size_t) f])
        {
            spectrum.read (s, f * frameSamples + frameSamples / 2);
            for (int k = 1; k < spectrum.bins(); ++k)
                if (spectrum.frequency (k) >= low && spectrum.frequency (k) < high)
                    sum += spectrum.both (k);
            ++n;
        }
    return 10.0 * std::log10 (std::max (1.0e-12, sum / std::max (1, n)));
}

/** How much of the sound lies outside the centre, in percent. */
double outsideCentre (const Stereo& s, const std::vector<char>& on)
{
    double mid = 0.0, side = 0.0;
    for (int i = 0; i < s.size(); ++i)
        if (on[(size_t) std::min ((int) on.size() - 1, i / frameSamples)])
        {
            const double l = s.l[(size_t) i], r = s.r[(size_t) i];
            mid += (l + r) * (l + r);
            side += (l - r) * (l - r);
        }
    return 100.0 * side / std::max (1.0e-12, mid + side);
}

/** The moments a list of video frames names, for loudnessWhere(). */
auto during (const std::vector<char>& frames)
{
    return [&frames] (int sample) { return frames[(size_t) std::min ((int) frames.size() - 1, sample / frameSamples)] != 0; };
}

/** How much quieter a range got, in dB, in the moments where the effect took something away from it. */
double quieterWhereTaken (const Take& t, float low, float high)
{
    Spectrum b (10), a (10);
    double before = 0.0, after = 0.0, loudest = 0.0;
    std::vector<std::pair<double, double>> moments;
    for (int i = 0; i + 960 <= t.before.size(); i += 480)
        if (t.settled[(size_t) std::min ((int) t.settled.size() - 1, i / frameSamples)])
        {
            b.read (t.before, i + 480);
            a.read (t.after, i + 480);
            moments.emplace_back (b.between (low, high), a.between (low, high));
            loudest = std::max (loudest, moments.back().first);
        }
    for (auto& [was, is] : moments)
        if (was > 0.05 * loudest) // an S, not the breath between
        {
            before += was;
            after += is;
        }
    return 10.0 * std::log10 (std::max (1.0e-12, after) / std::max (1.0e-12, before));
}

/** How much the pauses between the hits sink against the hits, in dB. */
double quieterBetween (const Take& t)
{
    const auto depth = [&t] (const Stereo& s)
    {
        std::vector<double> levels; // of every 20 ms
        for (int i = 0; i + 960 <= s.size(); i += 960)
            if (t.settled[(size_t) std::min ((int) t.settled.size() - 1, i / frameSamples)])
            {
                double sum = 1.0e-9;
                for (int k = i; k < i + 960; ++k)
                    sum += s.l[(size_t) k] * s.l[(size_t) k] + s.r[(size_t) k] * s.r[(size_t) k];
                levels.push_back (10.0 * std::log10 (sum));
            }
        std::sort (levels.begin(), levels.end());
        return levels[levels.size() * 19 / 20] - levels[levels.size() / 4];
    };
    return depth (t.after) - depth (t.before);
}

juce::String signedDb (double db) { return (db >= 0.0 ? "+" : "") + juce::String (db, 1) + " dB"; }


//==============================================================================
class Reel
{
public:
    enum class Mode { film, stills, audioOnly };

    Reel (const juce::File& outDirIn, const juce::File& loopDir, Mode modeIn, std::set<int> onlyIn)
        : outDir (outDirIn), mode (modeIn), only (std::move (onlyIn))
    {
        for (auto* name : loopNames)
        {
            const auto f = loopDir.getChildFile (juce::String (name) + ".wav");
            loops[name] = f.existsAsFile() ? loadAudio (f) : Stereo();
            if (loops[name].size() < barSamples)
                missing.add (f.getFullPathName());
        }
        auto l = [this] (const char* name) { return &loops[name]; };
        hook = mix ({ { l ("drums"), 1.0f }, { l ("vocalchop"), 0.8f } });
        beatLoop = mix ({ { l ("drums"), 1.0f }, { l ("keys"), 0.55f }, { l ("vocalchop"), 0.5f } });
        club = mix ({ { l ("drums"), 1.0f }, { l ("bass"), 0.6f }, { l ("synth"), 0.55f } });
        melody = mix ({ { l ("keys"), 0.8f }, { l ("vocalchop"), 0.7f }, { l ("pad"), 0.5f } });
        rawMix = mix ({ { l ("drums"), 0.8f }, { l ("bass"), 0.35f }, { l ("keys"), 0.5f }, { l ("synth"), 0.8f }, { l ("pad"), 0.5f }, { l ("vocalchop"), 0.7f } });
        // A song as a first mix can come out: the low mids pile up, a blanket lies over the highs
        // and nearly everything sits in the middle.
        using C = juce::dsp::IIR::Coefficients<float>;
        badMix = filtered (mix ({ { l ("drums"), 0.7f }, { l ("bass"), 0.4f }, { l ("keys"), 0.5f }, { l ("synth"), 0.7f }, { l ("pad"), 0.7f }, { l ("vocalchop"), 0.6f } }),
                           { C::makePeakFilter (sr, 270.0f, 0.8f, juce::Decibels::decibelsToGain (6.0f)), C::makeHighShelf (sr, 3500.0f, 0.7f, juce::Decibels::decibelsToGain (-7.0f)) });
        for (size_t i = 0; i < badMix.l.size(); ++i)
        {
            const float middle = 0.5f * (badMix.l[i] + badMix.r[i]), side = 0.35f * 0.5f * (badMix.l[i] - badMix.r[i]);
            badMix.l[i] = middle + side;
            badMix.r[i] = middle - side;
        }
        // Drums and a bass guitar as a laptop plays them: the lows are there, but far down.
        thinLoop = filtered (mix ({ { l ("drums"), 1.0f }, { l ("bassguitar"), 0.77f } }), { C::makeLowShelf (sr, 150.0f, 0.7071f, juce::Decibels::decibelsToGain (-11.0f)) });
        ampedRiff = recordedThrough (loops["riff"], { EffectId::dissari, {}, { { "character", 7 }, { "cabinet", 3 }, { "drive", 30 }, { "tone", 30 }, { "cleanlow", 80 } } });
{
            Stereo hits (4 * barSamples); // the groove of the kit: its kicks and its snares
            const auto kit = mix ({ { l ("kit1"), 1.0f }, { l ("kit2"), 1.0f } });
            for (int bar = 0; bar < 4; ++bar)
                copyBar (kit, 8 + bar, hits, bar * barSamples);
            hallKit = recordedThrough (hits, { EffectId::riiverbi, {}, { { "mode", 1 }, { "size", 85 }, { "decay", 3.0f }, { "predelay", 8 }, { "damping", 9000 }, { "level", 75 }, { "lowcut", 200 } } });
        }
        lowEnd = mix ({ { l ("drums"), 1.0f }, { l ("bassguitar"), 0.77f } });
        {
            // The guitar plays two bars, starts over, plays four, and then only the hall is left.
            Stereo in (fogBars * barSamples);
            for (int b = 0; b < 6; ++b)
                copyBar (loops["strums"], b < 2 ? b : b - 2, in, b * barSamples);
            softenJoin (in, 2 * barSamples, 480);
            softenJoin (in, 6 * barSamples, 1920);
            guitarInHall = recordedThrough (in, { EffectId::riiverbi, "Keys: Hall 1978, Piano Hangs in the Air", {} },
                                            { { "level", { { 0, 34 }, { 5, 34 }, { 6, 100 } } }, { "decay", { { 0, 4 }, { 4.8f, 4 }, { 5.8f, 22 } } } }); // it opens on the last chord, so the chords don't pile up
        }
        pianoInHall = recordedThrough (loops["piano"], { EffectId::riiverbi, "Keys: Grand Piano Hall", { { "decay", 3.6f }, { "level", 34 }, { "damping", 11000 } } });
    }

    juce::StringArray missing;
    std::vector<Scene> scenes;

    //==========================================================================
    void writeScript()
    {
        using E = EffectId;
        using K = SoundPicture::Kind;
        auto loop = [this] (const char* name) { return [this, name] () -> const Stereo& { return loops[name]; }; };
        auto of = [] (const Stereo& s) { return [&s] () -> const Stereo& { return s; }; };
        auto target = [] (const char* control) { return (float) Movement::targetFor (control); };
        auto add = [this] (Scene s) { scenes.push_back (std::move (s)); };
        const auto focusable = (int) std::count_if (getAllEffects().begin(), getAllEffects().end(), [] (auto& info) { return AfaxProcessor::canFocus (info.id); });

        //----------------------------------------------------------------------
        add ({ .section = "Hook", .title = "Cut up on the beat", .source = "drums and vocal chops", .audio = of (hook),
               .fx = { E::bittikrassari, {}, { { "model", 1 }, { "bits", 16 }, { "rate", 48000 }, { "beatwhen", 2 }, { "beatslice", 3 }, { "gatepattern", 3 }, { "beat", 1 } } },
               .dryBars = 0, .wetBars = 4,
               .moves = { { "beat", { { 0, 1 }, { 1, 3 }, { 2, 4 }, { 3, 2 } }, true },
                          { "beatwhen", { { 0, 2 }, { 2, 1 }, { 3, 3 } }, true },
                          { "bits", { { 1, 16 }, { 1.9f, 8 }, { 2.98f, 8 }, { 3, 16 } } },
                          { "rate", { { 1, 48000 }, { 1.95f, 12000 }, { 2.98f, 12000 }, { 3, 48000 } } } },
               .picture = K::waveform, .show = { "bits", "rate", "beat", "beatwhen" },
               .notes = { "Stutter, Reverse, Gate and Tape Stop,", "in time with the song" } });

        //----------------------------------------------------------------------
        add ({ .section = "Transform", .title = "The same tune, any size", .source = "one dry voice", .audio = loop ("vocal"),
               .fx = { E::peikko, {}, { { "mode", 0 }, { "glide", 60 } } },
               .wetBars = 4, .tailBars = 2, .bars = { 0, 0, 1, 0, 1 },
               .moves = { { "formant", { { 0, 0 }, { 0.6f, 6 }, { 1.0f, 6 }, { 1.3f, -6 }, { 1.95f, -6 }, { 2.0f, -3 }, { 2.45f, -3 }, { 2.55f, 3 }, { 3.0f, 3 }, { 3.1f, 0 }, { 3.6f, 0 }, { 5.2f, -6 } } },
                          { "pitch", { { 0, 0 }, { 2, -12 }, { 2.5f, 12 }, { 3, 0 } }, true },
                          { "mix", { { 0, 100 }, { 1.9f, 100 }, { 2.0f, 50 }, { 3.0f, 50 }, { 3.1f, 100 } } }, // the octaves join the voice instead of replacing it
                          { "spread", { { 3.3f, 0 }, { 4.2f, 100 } } },
                          { "freeze", { { 0, 0 }, { 3.27f, 1 } }, true } },
               .picture = K::spectrum, .show = { "formant", "pitch", "mix", "freeze" },
               .notes = { "Gnome, troll, then an octave below and above.", "Then Freeze turns the voice to stone" },
               .heldFrom = 3.27f });

        add ({ .section = "Transform", .title = "From closed to talking", .source = "drums, bass and synth", .audio = of (club),
               .fx = { E::suodatin, {}, { { "type", 4 }, { "cutoff", 18000 }, { "resonance", 20 }, { "drive", 10 }, { "motion_target", target ("suodatin.cutoff") },
                                          { "motion_note", 6 }, { "motion_shape", 5 }, { "motion_depth", 42 } } },
               .moves = { { "cutoff", { { 0, 18000 }, { 0.85f, 220 }, { 1.0f, 220 }, { 1.2f, 1800 }, { 1.95f, 1800 }, { 2.05f, 220 }, { 2.95f, 7000 } } },
                          { "resonance", { { 0, 15 }, { 0.85f, 50 }, { 1.9f, 40 }, { 2.1f, 52 } } },
                          { "drive", { { 1, 10 }, { 1.8f, 30 } } },
                          { "motion", { { 0, 0 }, { 1, 1 }, { 2, 0 } }, true },
                          { "type", { { 0, 4 }, { 2, 16 } }, true } },
               .picture = K::spectrum, .show = { "cutoff", "resonance", "drive", "type" },
               .notes = { "By hand, then Motion moves it in steps,", "then the filter sings vowels" } });

        // The switch every organ player knows: the horn is light and gets there in a second, the drum below takes its time.
        add ({ .section = "Transform", .title = "The speaker starts to spin", .source = "rock organ", .audio = loop ("organ"),
               .fx = { E::flainsari, {}, { { "style", 4 }, { "rotor", 0 }, { "depth", 40 }, { "feedback", 0 }, { "manual", 2.5f }, { "stereo", 0 }, { "age", 0 } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "rotor", { { 0, 0 }, { 1.25f, 1 }, { 3.25f, 0 } }, true },
                          { "depth", { { 0, 40 }, { 0.9f, 75 }, { 1.6f, 75 }, { 2.6f, 95 } } },
                          { "stereo", { { 0.1f, 0 }, { 1.1f, 120 } } } },
               .picture = K::spectrum, .show = { "rotor", "depth", "stereo" },
               .notes = { "A horn and a drum turn inside a cabinet.", "Slow, then fast, and it takes a moment" } });

        add ({ .section = "Transform", .title = "From cable to full roar", .source = "electric guitar, straight from the cable", .audio = loop ("riff"),
               .fx = { E::dissari, {}, { { "character", 11 }, { "cabinet", 3 }, { "drive", 2 }, { "cleanlow", 80 } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "drive", { { 0, 2 }, { 1.6f, 30 }, { 3, 30 }, { 3.6f, 44 } } },
                          { "tone", { { 1.2f, 0 }, { 2.4f, 45 }, { 3.2f, -15 } } },
                          { "character", { { 0, 11 }, { 2, 7 }, { 3, 5 } }, true },
                          { "cleanlow", { { 3, 80 }, { 3.7f, 240 } } } },
               .picture = K::spectrum, .show = { "drive", "tone", "character", "cleanlow" },
               .notes = { "13 characters and five cabinets,", "or a cabinet file of your own" } });

        add ({ .section = "Transform", .title = "The jet flies over", .source = "the same guitar, through Räyhääjä", .audio = of (ampedRiff),
               .fx = { E::flainsari, {}, { { "style", 5 }, { "sync", 1 }, { "note", 15 }, { "shape", 1 }, { "depth", 40 }, { "feedback", 20 }, { "manual", 2 }, { "stereo", 0 }, { "age", 0 } } },
               .bars = { 0, 0, 1, 2 },
               .moves = { { "depth", { { 0, 40 }, { 0.8f, 100 } } }, { "feedback", { { 0, 20 }, { 1.0f, 75 } } }, { "stereo", { { 1.4f, 0 }, { 2.4f, 90 } } } },
               .picture = K::spectrum, .show = { "depth", "feedback", "stereo", "manual" },
               .notes = { "The wide, slow sweep of an old pedal,", "over four octaves, up and back down" } });

        add ({ .section = "Transform", .title = "Forty years in the attic", .source = "a piano in Kaivo's Grand Piano Hall", .audio = of (pianoInHall),
               .fx = { E::loyly, {}, { { "character", 1 }, { "warmth", 10 }, { "grain", 5 }, { "worn", 0 }, { "wobble", 0 }, { "flutter", 55 }, { "age", 70 } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "warmth", { { 0, 10 }, { 1.0f, 85 } } },
                          { "worn", { { 1.0f, 0 }, { 2.2f, 95 } } },
                          { "wobble", { { 1.1f, 0 }, { 2.0f, 90 } } },
                          { "grain", { { 2.8f, 5 }, { 3.6f, 60 } } },
                          { "character", { { 0, 1 }, { 3, 4 } }, true } },
               .picture = K::spectrum, .show = { "warmth", "worn", "wobble", "grain" },
               .notes = { "Warm tape, then a worn-out cassette,", "then a dusty record" } });

        add ({ .section = "Transform", .title = "A subwoofer in the boot", .source = "a thin loop of drums and bass guitar", .audio = of (thinLoop),
               .fx = { E::takakontti, {}, { { "boost", 0 }, { "presence", 0 }, { "frequency", 110 } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "presence", { { 0, 0 }, { 0.9f, 100 } } }, { "boost", { { 1, 0 }, { 1.9f, 12 } } }, { "frequency", { { 1, 110 }, { 1.9f, 45 } } } },
               .off = { { 2.5f, 3 } },
               .picture = K::change, .show = { "presence", "boost", "frequency" },
               .notes = { "First the overtones that a phone can play,", "then the lows. Off for two beats, and on again" },
               .fact = [] (const Take& t) { return signedDb (bandLevel (t.after, t.settled, 30, 80) - bandLevel (t.before, t.settled, 30, 80)) + " below 80 Hz, just as loud"; },
               .pictureRange = 24 });

        add ({ .section = "Transform", .title = "Liquid, then a ray gun", .source = "strummed guitar", .audio = loop ("strums"),
               .fx = { E::feisseri, {}, { { "style", 1 }, { "stages", 2 }, { "rate", 0.25f }, { "depth", 95 }, { "feedback", 30 }, { "centre", 500 }, { "stereo", 120 } } },
               .moves = { { "feedback", { { 0, 30 }, { 0.8f, 85 } } },
                          { "rate", { { 0, 0.25f }, { 1.0f, 0.4f }, { 1.9f, 6 }, { 2.2f, 0.3f } } },
                          { "stages", { { 0, 2 }, { 1, 4 }, { 2, 5 } }, true },
                          { "centre", { { 1.9f, 500 }, { 2.9f, 3200 } } },
                          { "sharp", { { 1.9f, 0 }, { 2.3f, 90 } } } },
               .picture = K::spectrum, .show = { "rate", "feedback", "centre", "sharp" },
               .notes = { "Up to 24 stages. Rate speeds up,", "then Sharp turns the notches into teeth" } });

        add ({ .section = "Transform", .title = "The bouncer shuts the door", .source = "NiilBongo's kicks and snares in Kaivo's hall", .audio = of (hallKit),
               .fx = { E::portsari, {}, { { "listenfor", 0 }, { "hysteresis", 4 }, { "threshold", -12 }, { "range", 0 }, { "hold", 230 }, { "release", 900 }, { "attack", 0.1f } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "range", { { 0, 0 }, { 0.8f, 60 } } },
                          { "release", { { 0.5f, 900 }, { 1.4f, 35 } } },
                          { "hold", { { 2.6f, 230 }, { 3.2f, 45 } } } },
               .off = { { 2, 2.5f } },
               .picture = K::waveform, .show = { "range", "release", "hold", "threshold" },
               .notes = { "The hall stops dead after every hit.", "Shorten Hold, and the drums are bone dry" },
               .fact = [] (const Take& t) { return juce::String (juce::roundToInt (quieterBetween (t))) + " dB quieter between the hits"; },
               .quieter = 1.8f });

        add ({ .section = "Transform", .title = "One singer becomes a choir", .source = "one dry voice", .audio = loop ("vocal"),
               .fx = { E::chorus, {}, { { "style", 9 }, { "voices", 0 }, { "level", 0 }, { "width", 0 }, { "depth", 25 }, { "rate", 0.8f }, { "timing", 45 }, { "lowcut", 150 }, { "delay", 18 } } },
               .wetBars = 3, .bars = { 0, 1, 0, 1 },
               .moves = { { "level", { { 0, 0 }, { 0.7f, 85 }, { 2, 85 }, { 2.4f, 100 } } },
                          { "voices", { { 0.8f, 0 }, { 1.9f, 7 } } },
                          { "width", { { 0.4f, 0 }, { 1.6f, 150 } } },
                          { "depth", { { 1.8f, 25 }, { 2.6f, 70 } } },
                          { "style", { { 0, 9 }, { 2, 0 } }, true } },
               .picture = K::stereo, .show = { "level", "voices", "width", "depth" },
               .notes = { "A second take, then eight of them,", "from the center out to both sides" },
               .fact = [] (const Take& t) { return juce::String (juce::roundToInt (outsideCentre (t.after, t.settled))) + " % to the sides, from " + juce::String (juce::roundToInt (outsideCentre (t.before, t.settled))) + " %"; } });

        add ({ .section = "Transform", .title = "Heavier with every turn", .source = "drums", .audio = loop ("drums"),
               .fx = { E::nakkimuki, {}, { { "source", 0 }, { "fat", 0 }, { "grease", 0 }, { "lard", 0 }, { "sub", 200 }, { "low", 120 }, { "mid", 50 } } },
               .moves = { { "fat", { { 0, 0 }, { 0.9f, 95 } } }, { "grease", { { 1, 0 }, { 1.8f, 75 } } }, { "lard", { { 1.9f, 0 }, { 2.6f, 95 } } } },
               .picture = K::change, .show = { "fat", "grease", "lard" },
               .notes = { "First Fat, then Grease, then Lard" },
               .fact = [] (const Take& t) { return signedDb (bandLevel (t.after, t.settled, 90, 700) - bandLevel (t.before, t.settled, 90, 700)) + " of body, just as loud"; } });

        add ({ .section = "Transform", .title = "Wide, then up the stairs", .source = "a piano, close and dry", .audio = loop ("piano"),
               .fx = { E::hanuri, {}, { { "detune", 0 }, { "level", 0 }, { "delay", 22 }, { "offset", 9 }, { "age", 10 }, { "note", 7 }, { "lowcut", 200 }, { "tone", 9000 } } },
               .dryBars = 2, .wetBars = 4, .tailBars = 1, .bars = { 0, 1, 0, 1, 2, 3 },
               .moves = { { "level", { { 0, 0 }, { 0.6f, 85 }, { 1.95f, 85 }, { 2.1f, 45 }, { 3.0f, 45 }, { 4.0f, 70 } } },
                          { "detune", { { 0.2f, 0 }, { 1.4f, 24 }, { 1.95f, 24 }, { 2.2f, 7 } } },
                          { "sync", { { 0, 0 }, { 2, 1 } }, true },
                          { "pitch", { { 0, 0 }, { 2, 12 } }, true },
                          { "feedback", { { 2.0f, 0 }, { 2.8f, 65 }, { 3.4f, 65 }, { 4.0f, 80 } } } },
               .picture = K::spectrum, .show = { "level", "detune", "pitch", "feedback" },
               .notes = { "Two detuned voices, left and right. Then", "every echo climbs an octave, up and up" } });

        add ({ .section = "Transform", .title = "Every note where it belongs", .source = "one singer, out of tune", .audio = loop ("singer"),
               .fx = { E::viritys, {}, { { "key", 4 }, { "scale", 1 }, { "correct", 0 }, { "speed", 60 }, { "trills", 90 } } },
               .dryBars = 2, .wetBars = 6, .bars = { 0, 1, 0, 1, 2, 3, 0, 1 },
               .moves = { { "correct", { { 0, 0 }, { 0.8f, 100 } } },
                          { "speed", { { 0, 60 }, { 1.9f, 60 }, { 2.5f, 0 } } },
                          { "flutter", { { 0, 0 }, { 4, 1 } }, true },
                          { "mumble", { { 4, 0 }, { 4.8f, 55 } } } },
               .picture = K::melody, .show = { "correct", "speed", "flutter", "mumble" },
               .notes = { "First gently, then in hard steps,", "then Flutter steps on every slide" },
               .fact = [] (const Take& t) { return juce::String (outOfTune (t.before, t.on)) + " cents out of tune before, " + juce::String (outOfTune (t.after, t.on)) + " after"; } });

        add ({ .section = "Transform", .title = "Crush only what you choose", .source = "drums, keys and vocal chops", .audio = of (beatLoop),
               .fx = { E::bittikrassari, {}, { { "bits", 16 }, { "rate", 48000 }, { "focus", 1 }, { "focus_low", 1500 }, { "focus_high", 20000 } } },
               .moves = { { "bits", { { 0, 16 }, { 0.6f, 4 } } },
                          { "rate", { { 0.2f, 48000 }, { 0.9f, 4500 } } },
                          { "focus_low", { { 1, 1500 }, { 1.9f, 20 } } },
                          { "focus_high", { { 2, 20000 }, { 2.8f, 500 } } } },
               .picture = K::spectrum, .show = { "bits", "rate", "focus_low", "focus_high" },
               .notes = { "Focus, on " + juce::String (focusable) + " of the effects:", "only the highs, everything, only the lows" } });

        //----------------------------------------------------------------------
        add ({ .section = "Ethereal space", .title = "Echoes that run away", .source = "vocal chops", .audio = loop ("vocalchop"),
               .fx = { E::diilei, {}, { { "note", 7 }, { "pingpong", 1 }, { "mode", 1 }, { "drive", 35 }, { "level", 0 }, { "feedback", 35 }, { "tone", 12000 }, { "lowcut", 200 },
                                        { "filter", 1 }, { "filterfreq", 12000 }, { "filterreso", 4 }, { "smear", 0 } }, true },
               .tailBars = 2,
               .moves = { { "level", { { 0, 0 }, { 0.8f, 75 }, { 3, 75 }, { 4, 100 } } },
                          { "feedback", { { 0.7f, 35 }, { 1.8f, 95 }, { 2.4f, 95 }, { 3.0f, 108 } } },
                          { "filterfreq", { { 1.2f, 12000 }, { 2.4f, 1200 }, { 3, 1200 }, { 4.1f, 9000 }, { 5, 600 } } },
                          { "smear", { { 3.6f, 0 }, { 4.8f, 60 } } } },
               .picture = K::stereo, .show = { "level", "feedback", "filterfreq", "smear" },
               .notes = { "Left, right, left. Then the music stops,", "Feedback is past 100 %, and they go on" } });

        add ({ .section = "Ethereal space", .title = "Four times the distance", .source = "warm pad", .audio = loop ("pad"),
               .fx = { E::riiverbi, "Ambient: Ethereal, Four Times the Distance", { { "level", 0 }, { "size", 50 }, { "bloom", 20 }, { "shimmer", 0 } } },
               .tailBars = 3,
               .moves = { { "level", { { 0, 0 }, { 0.9f, 58 }, { 2.8f, 58 }, { 4.2f, 100 } } }, { "size", { { 0.3f, 50 }, { 1.4f, 100 } } }, { "bloom", { { 0.9f, 20 }, { 2, 70 } } },
                          { "shimmer", { { 1.8f, 0 }, { 3.4f, 50 } } } },
               .picture = K::spectrum, .show = { "level", "size", "bloom", "shimmer" },
               .notes = { "Decay 48 s, Tone 15 kHz: long and bright.", "Then the music stops" } });

        add ({ .section = "Ethereal space", .title = "Echoes into heaven", .source = "one dry voice", .audio = loop ("vocal"),
               .fx = { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "level", 0 }, { "decay", 6 }, { "echoin", 0 }, { "shimmer", 0 } }, true },
               .tailBars = 3, .bars = { 0, 1, 0, 1 },
               .moves = { { "level", { { 0, 0 }, { 0.8f, 60 }, { 2.7f, 60 }, { 4, 100 } } }, { "echoin", { { 0.5f, 0 }, { 1.5f, 80 } } }, { "decay", { { 1, 6 }, { 2.2f, 18 } } },
                          { "shimmer", { { 1.8f, 0 }, { 3.2f, 40 } } } },
               .picture = K::spectrum, .show = { "level", "echoin", "decay", "shimmer" },
               .notes = { "Dotted echoes inside the reverb,", "and a shimmer an octave above" } });

        add ({ .section = "Ethereal space", .title = "A tide of light", .source = "keys", .audio = loop ("keys"),
               .fx = { E::diilei, "Keys: Ethereal, Piano Ripples", { { "level", 0 }, { "smear", 0 } } },
               .second = Setting { E::riiverbi, "Keys: Ethereal, Single Notes Forever",
                                   { { "level", 0 }, { "damping", 14000 }, { "shimmer", 35 }, { "motion", 1 }, { "motion_target", target ("riiverbi.shimmer") },
                                     { "motion_depth", 70 }, { "motion_note", 15 }, { "motion_shape", 0 } } },
               .tailBars = 3,
               .moves = { { "level", { { 0, 0 }, { 0.6f, 60 } } }, { "smear", { { 0.5f, 0 }, { 1.4f, 75 } } },
                          { "level", { { 0.9f, 0 }, { 1.8f, 60 }, { 2.8f, 60 }, { 4.2f, 100 } }, false, 1 }, { "bloom", { { 1.5f, 10 }, { 2.6f, 60 } }, false, 1 } },
               .picture = K::spectrum, .show = { "level", "smear", "2:level", "2:shimmer" },
               .notes = { "Two plugins in a row: a delay into a reverb.", "Motion moves Shimmer, up and down" } });

        // The hall is in the source: when the guitar stops, the light still sweeps over what rings.
        add ({ .section = "Ethereal space", .title = "A lighthouse over the bay", .source = "a strummed guitar in Kaivo's Hall 1978", .audio = of (guitarInHall),
               .fx = { E::majakka, {}, { { "style", 0 }, { "depth", 0 }, { "rate", 2 }, { "notch", 60 }, { "drive", 15 }, { "note", 3 } } },
               .dryBars = 2, .wetBars = 4, .tailBars = 3, .bars = { 0, 1, 2, 3, 4, 5, 6, 7, 8 },
               .moves = { { "depth", { { 0, 0 }, { 0.7f, 85 }, { 2, 85 }, { 2.2f, 95 } } },
                          { "rate", { { 0.4f, 2 }, { 1.8f, 8 }, { 3.0f, 8 }, { 3.2f, 5 }, { 4.0f, 5 }, { 5.6f, 0.8f } } },
                          { "sync", { { 0, 0 }, { 2, 1 }, { 3, 0 } }, true },
                          { "flashes", { { 0, 0 }, { 2, 3 }, { 3, 0 } }, true },
                          { "shape", { { 1.9f, 0 }, { 2.0f, 45 }, { 3.0f, 45 }, { 3.1f, 20 } } },
                          { "style", { { 0, 0 }, { 2, 2 }, { 3, 3 } }, true } },
               .picture = K::stereo, .show = { "depth", "rate", "style", "shape" },
               .notes = { "A swirl, a chop, then from side to side.", "The guitar stops, and the light slows down" },
               .quieter = 1.6f, .rings = true });

        //----------------------------------------------------------------------
        add ({ .section = "Fit", .title = "Shape it until it fits", .source = "a raw mix", .audio = of (rawMix),
               .fx = { E::iikuu, {}, { { "b1slope", 3 }, { "b6slope", 3 }, { "b3freq", 320 }, { "b3q", 0.9f }, { "b5freq", 9000 }, { "b2freq", 70 }, { "autogain", 0 } } },
               .wetBars = 5, .bars = { 0, 0, 1, 2, 2, 2 },
               .moves = { { "b1freq", { { 0, 20 }, { 0.85f, 480 }, { 1.1f, 480 }, { 1.9f, 28 } } },
                          { "b6freq", { { 0, 22000 }, { 0.85f, 2600 }, { 1.1f, 2600 }, { 1.9f, 22000 } } },
                          { "b3gain", { { 1.9f, 0 }, { 2.7f, -7 } } }, { "b5gain", { { 2.1f, 0 }, { 2.9f, 7 } } }, { "b2gain", { { 2.0f, 0 }, { 2.8f, 2.5f } } } },
               .off = { { 3, 3.5f }, { 4, 4.5f } },
               .picture = K::change, .show = { "b1freq", "b6freq", "b3gain", "b5gain" },
               .notes = { "First a telephone, then the full range,", "then less mud and more air. Off, on, off, on" },
               .fact = [] (const Take& t) { return signedDb (bandLevel (t.after, t.settled, 200, 450) - bandLevel (t.before, t.settled, 200, 450)) + " of mud, "
                                                   + signedDb (bandLevel (t.after, t.settled, 7000, 16000) - bandLevel (t.before, t.settled, 7000, 16000)) + " of air"; } });

        add ({ .section = "Fit", .title = "Snow in the air", .source = "one singer, close and dry", .audio = loop ("ballad"),
               .fx = { E::tuiske, {}, { { "air", 0 }, { "presence", 0 }, { "guard", 80 }, { "reach", -36 } } },
               .dryBars = 2, .wetBars = 6, .bars = { 0, 1, 0, 1, 2, 3, 0, 1 },
               .moves = { { "air", { { 0, 0 }, { 0.9f, 90 }, { 4, 90 }, { 4.6f, 100 } } },
                          { "presence", { { 0.8f, 0 }, { 1.6f, 55 } } },
                          { "crush", { { 4.0f, 0 }, { 5.0f, 80 } } },
                          { "body", { { 4.4f, 0 }, { 5.2f, 60 } } } },
               .off = { { 2.5f, 3 }, { 3.5f, 4 } },
               .picture = K::spectrum, .show = { "air", "presence", "crush", "body" },
               .notes = { "Breath and air rise, loud notes stay.", "Then Crush brings the whole blizzard" },
               .fact = [] (const Take& t) { return signedDb (bandLevel (t.after, t.settled, 9000, 18000) - bandLevel (t.before, t.settled, 9000, 18000)) + " of air above 9 kHz"; } });

        add ({ .section = "Fit", .title = "Everything under pressure", .source = "drums", .audio = loop ("drums"),
               .fx = { E::presoori, {}, { { "character", 2 }, { "threshold", -4 }, { "ratio", 3 }, { "attack", 5 }, { "release", 400 }, { "knee", 0 }, { "saturation", 30 }, { "makeup", 0 } } },
               .wetBars = 5, .bars = { 0, 0, 1, 2, 2, 2 },
               .moves = { { "attack", { { 0, 5 }, { 0.6f, 0.05f } } }, { "threshold", { { 0, -4 }, { 1.3f, -46 } } }, { "ratio", { { 0.2f, 3 }, { 1.3f, 20 } } },
                          { "makeup", { { 0.4f, 0 }, { 1.6f, 12 } } }, { "release", { { 1.6f, 400 }, { 2.7f, 60 } } } },
               .off = { { 3, 3.5f }, { 4, 4.5f } },
               .picture = K::waveform, .show = { "threshold", "ratio", "makeup", "release" },
               .notes = { "The yellow tips are what it presses down.", "Then off, on, off, on" },
               .fact = [] (const Take& t) { return "Peaks " + juce::String (loudMoments (t.before, t.settled) - loudMoments (t.after, t.settled), 1) + " dB lower, just as loud"; } });

        add ({ .section = "Fit", .title = "Only the S gets quieter", .source = "a voice too close to a bright microphone", .audio = loop ("sibilant"),
               .fx = { E::diiassari, {}, { { "freq", 5000 }, { "threshold", 0 }, { "range", 4 }, { "tracking", 0 } } },
               .dryBars = 2, .wetBars = 4, .bars = { 0, 1, 0, 1, 0, 1 },
               .moves = { { "threshold", { { 0, 0 }, { 0.7f, -26 } } }, { "range", { { 0.2f, 4 }, { 1.0f, 18 } } } },
               .delta = { { 2, 3 } },
               .picture = K::spectrum, .show = { "threshold", "range" },
               .notes = { "First with it on, then only what it", "takes away, then on again" },
               .fact = [] (const Take& t) { return "Every S " + juce::String (juce::roundToInt (-quieterWhereTaken (t, 4500, 10000))) + " dB quieter, the rest untouched"; } });

        // Low and Low Cut together: each has its own shape, so the bottom rises and the mud beside it goes.
        add ({ .section = "Fit", .title = "Old iron, warm kitchen", .source = "drums and bass guitar", .audio = of (lowEnd),
               .fx = { E::hella, {}, { { "lowat", 3 }, { "highat", 4 }, { "midat", 1 }, { "drive", 10 } } },
               .dryBars = 1, .wetBars = 5, .bars = { 0, 0, 1, 2, 2, 3 },
               .moves = { { "low", { { 0, 0 }, { 0.8f, 11 }, { 2.1f, 11 }, { 2.6f, 14 } } },
                          { "high", { { 0.4f, 0 }, { 1.1f, 8 } } },
                          { "drive", { { 1.0f, 10 }, { 1.8f, 90 }, { 2.0f, 90 }, { 2.3f, 15 } } },
                          { "model", { { 0, 1 }, { 2, 0 } }, true },
                          { "lowcut", { { 2.1f, 0 }, { 2.9f, 9 } } } },
               .off = { { 3, 3.5f }, { 4, 4.5f } },
               .picture = K::change, .show = { "low", "lowcut", "high", "drive" },
               .notes = { "The console first, driven hot. Then the tubes:", "Low up, Low Cut up, deep but never muddy" },
               .fact = [] (const Take& t)
               {
                   const auto gain = [&t] (float low, float high) { return bandLevel (t.after, t.settled, low, high) - bandLevel (t.before, t.settled, low, high); };
                   return signedDb (gain (180, 500)) + " of mud, " + signedDb (gain (6000, 14000)) + " of shine";
               } });

        add ({ .section = "Fit", .title = "One knob turns them all", .source = "keys, pad and vocal chops", .audio = of (melody),
               .fx = { E::moltibandi, {}, { { "lowamount", 66 }, { "midamount", 66 }, { "highamount", 66 }, { "speed", 85 }, { "upward", 66 }, { "lowx", 120 }, { "highx", 2500 }, { "lowthr", -28 },
                                            { "midthr", -30 }, { "highthr", -36 }, { "lowgain", 3 }, { "midgain", 1 }, { "highgain", 6 }, { "lowattack", 0.1f }, { "midattack", 0.1f },
                                            { "highattack", 0.1f }, { "amount", 0 } } },
               .moves = { { "amount", { { 0, 0 }, { 1.2f, 100 }, { 2, 100 }, { 2.6f, 150 } } } },
               .picture = K::change, .show = { "amount", "upward", "midamount", "highgain" },
               .notes = { "Amount is on every effect: it takes the whole", "setting from subtle to beyond its design" },
               .fact = [] (const Take& t) { return signedDb (bandLevel (t.after, t.settled, 2500, 12000) - bandLevel (t.before, t.settled, 2500, 12000)) + " of detail above 2.5 kHz"; }, .pictureRange = 18 });

        //----------------------------------------------------------------------
        add ({ .section = "Finish", .title = "Saving a bad mix", .source = "a badly mixed song", .audio = of (badMix),
               .fx = { E::masteri, "Start Here: Streaming -14", { { "intensity", 80 }, { "loudness", 4 }, { "warmth", 45 }, { "b1freq", 62 }, { "b2freq", 240 }, { "b2q", 0.35f },
                                                                  { "b3freq", 2500 }, { "b3q", 0.42f }, { "b4freq", 3500 } } },
               .dryBars = 2, .wetBars = 6, .bars = { 0, 1, 0, 1, 2, 3, 0, 0 },
               .moves = { { "b2gain", { { 0, 0 }, { 0.9f, -11 } } }, { "b1gain", { { 0.3f, 0 }, { 1.0f, 10 } } }, { "bass", { { 0.4f, 0 }, { 1.0f, 3 } } },
                          { "tone", { { 0.8f, 0 }, { 1.7f, 100 } } }, { "b3gain", { { 0.9f, 0 }, { 1.6f, 4.9f } } }, { "b4gain", { { 1.0f, 0 }, { 1.8f, 3.6f } } }, { "air", { { 1.1f, 0 }, { 1.9f, 3 } } },
                          { "width", { { 1.8f, 100 }, { 2.7f, 200 } } }, { "widthmid", { { 1.8f, 100 }, { 2.7f, 140 } } }, { "widthhigh", { { 1.8f, 100 }, { 2.7f, 170 } } },
                          { "glue", { { 2.2f, 25 }, { 2.9f, 60 } } }, { "loudness", { { 2.2f, 4 }, { 2.9f, 7 } } } },
               .off = { { 4, 5 } },
               .picture = K::balance, .show = { "b2gain", "tone", "width", "glue" },
               .notes = { "The mud goes, the highs open, the sides", "come out. Then off and on, equally loud" },
               .fact = [] (const Take& t)
               {
                   const Balance balance (t.before, t.after, t.on);
                   const int end = (int) std::distance (t.settled.begin(), std::find (t.settled.rbegin(), t.settled.rend(), 1).base()) - 1;
                   return juce::String (Balance::fitting (balance.at (end))) + " of " + juce::String (Balance::bands) + " bands in balance, from " + juce::String (Balance::fitting (balance.source()));
               },
               .pictureRange = 16 });

        add ({ .section = "Finish", .title = "Louder, and never over", .source = "a raw mix", .audio = of (rawMix),
               .fx = { E::limitteri, {}, { { "gain", 0 }, { "ceiling", -1 }, { "style", 1 }, { "release", 60 } } },
               .wetBars = 3,
               .moves = { { "gain", { { 0, 0 }, { 1.2f, 14 } } }, { "clip", { { 1.1f, 0 }, { 1.7f, 6 } } }, { "out_gain", { { 0, 0 }, { 1.2f, -12 }, { 2, -12 }, { 2.4f, -3 } } } },
               .picture = K::waveform, .show = { "gain", "clip", "out_gain" },
               .notes = { "First just as loud, with lower peaks. Clip", "trims the hits, then up to the ceiling" },
               .fact = [] (const Take& t) { return juce::String (juce::roundToInt (loudnessWhere (t.after, during (t.settled)) - loudnessWhere (t.before, during (t.settled)))) + " LU louder, and nothing over the ceiling"; },
               .getsLouder = true });

        //----------------------------------------------------------------------
        add ({ .section = "Stacks", .title = "Up to eight in one window", .source = "one singer, out of tune", .audio = loop ("singer"),
               .fx = { E::viritys, {}, { { "key", 4 }, { "scale", 1 } } },
               .stack = "Hip-Hop: Mumble Rap, Lost in the Haze", .comesOn = { 0, 1, 2, 3, 4 },
               .wetBars = 6, .tailBars = 2,
               .picture = K::spectrum,
               .notes = { "One dry voice, one more effect in every bar.", "One of " + juce::String ((int) getStackPresets().size()) + " ready-made stacks" } });
    }

    //==========================================================================
    bool openVideo()
    {
        if (mode != Mode::film)
            return true;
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

    /** Plays every scene twice: once to measure it, once to film it at the right level. */
    void renderScenes()
    {
        for (size_t i = 0; i < scenes.size(); ++i)
            if (isWanted ((int) i + 1))
                renderScene (scenes[i], (int) i + 1);
        if (isWanted (kitNumber()))
            renderKit();
        if (isWanted (kitNumber() + 1))
            renderFinale();
    }

private:
    int kitNumber() const { return (int) scenes.size() + 1; } // the scene with the kit; the song is the one after it
    bool isWanted (int number) const { return only.empty() || only.count (number) > 0; }

    //==========================================================================
    // Sound

    /** The bar of the loop that a scene's bar plays. */
    static int loopBar (const Scene& s, int b)
    {
        if (! s.bars.empty())
            return s.bars[(size_t) std::min (b, (int) s.bars.size() - 1)];
        return b < s.dryBars ? b : b - s.dryBars;
    }

    /** What the scene's effect gets to hear: one bar to warm up, the bars, and silence for the tail. */
    static Stereo sourceOf (const Scene& s, bool levelled = true)
    {
        const Stereo& loop = s.audio();
        const int played = s.dryBars + s.wetBars, loopBars = loop.size() / barSamples;
        Stereo in ((1 + played + s.tailBars) * barSamples);
        const int start = loopBar (s, 0);
        copyBar (loop, (start + loopBars - 1) % loopBars, in, 0);
        for (int b = 0; b < played + (s.rings ? s.tailBars : 0); ++b)
        {
            copyBar (loop, loopBar (s, b) % loopBars, in, (b + 1) * barSamples);
            if (b > 0 && (loopBar (s, b - 1) + 1) % loopBars != loopBar (s, b) % loopBars)
                softenJoin (in, (b + 1) * barSamples, 480);
        }
        if (s.tailBars > 0 && ! s.rings)
            softenJoin (in, (1 + played) * barSamples, 1920); // the music stops, but not with a click
        if (levelled)
            in.gain ((float) juce::Decibels::decibelsToGain (sourceLufs - s.quieter - loudness (in, barSamples, (1 + played) * barSamples)));
        return in;
    }

    static void copyBar (const Stereo& from, int barIndex, Stereo& to, int at)
    {
        std::copy_n (from.l.begin() + barIndex * barSamples, barSamples, to.l.begin() + at);
        std::copy_n (from.r.begin() + barIndex * barSamples, barSamples, to.r.begin() + at);
    }

    /** Fades out before a bar line and in after it, where the music doesn't simply run on. */
    static void softenJoin (Stereo& s, int at, int out)
    {
        for (auto* ch : { &s.l, &s.r })
        {
            for (int i = 0; i < out; ++i)
                (*ch)[(size_t) (at - 1 - i)] *= (float) i / (float) out;
            for (int i = 0; i < 48 && at + i < s.size(); ++i)
                (*ch)[(size_t) (at + i)] *= (float) i / 48.0f;
        }
    }

    using Chain = std::vector<std::unique_ptr<AfaxProcessor>>;
    struct Moment { int frame; float bars; bool on, onlyChange; };

    /** The ready-made stack that a scene plays. */
    static const StackPreset& stackOf (const Scene& s)
    {
        for (const auto& p : getStackPresets())
            if (juce::String::fromUTF8 (p.name) == s.stack)
                return p;
        std::fprintf (stderr, "unknown stack %s\n", s.stack.toRawUTF8());
        std::exit (1);
    }

    /** The plugin that a move is about: one of the row, or an effect inside the stack. */
    static AfaxProcessor& unitOf (const Scene& s, const Chain& chain, int index)
    {
        return s.stack.isEmpty() ? *chain[(size_t) index] : *chain[0]->getStack().getLayout()[(size_t) index];
    }

    /** Switches the stack's effects on, each at its bar, and shows the one that is new; when they come on together, each in turn. */
    static void playStack (const Scene& s, AfaxProcessor& plugin, float bars)
    {
        auto& stack = plugin.getStack();
        const auto units = stack.getLayout();
        int shown = 0;
        if (s.comesOn.empty())
            shown = juce::jlimit (0, (int) units.size() - 1, (int) std::floor (bars / (float) s.wetBars * (float) units.size()));
        else
            for (int i = 0; i < (int) units.size(); ++i)
            {
                const bool on = bars >= s.comesOn[(size_t) i];
                if (units[(size_t) i]->isUnitOn() != on)
                    units[(size_t) i]->setUnitOnQuietly (on);
                shown = on ? i : shown;
            }
        stack.select (shown);
    }

    /** One video frame of a scene: sets every control for this moment and plays `buf` through the plugins.
        Frames below 0 warm up. `output` holds a level in dB for every frame, or is empty. */
    static Moment playFrame (const Scene& s, Chain& chain, int f, const std::vector<float>& output, juce::AudioBuffer<float>& buf)
    {
        const float bars = (float) (f - s.dryBars * barFrames) / (float) barFrames;
        const Moment now { f, bars, bars >= 0.0f && ! within (s.off, bars), within (s.delta, bars) };
        for (auto& p : chain)
        {
            setPlain (*p, ParamIDs::bypass, now.on ? 0.0f : 1.0f);
            setPlain (*p, ParamIDs::delta, now.onlyChange ? 1.0f : 0.0f);
        }
        if (s.stack.isNotEmpty())
            playStack (s, *chain[0], bars);
        else if (! s.getsLouder) // Output matches the level, and only while the effect is on: it works in bypass too
            setPlain (*chain.back(), ParamIDs::outGain, now.on && ! output.empty() ? output[(size_t) f] : 0.0f);
        for (auto& m : s.moves)
            if (auto& unit = unitOf (s, chain, m.plugin); auto* p = findParam (unit, unit.getSelectedEffect(), m.param))
                p->setValueNotifyingHost (moveValue (m, *p, bars));
        juce::MidiBuffer midi;
        for (auto& p : chain)
            p->processBlock (buf, midi);
        return now;
    }

    static int latencyOf (const Chain& chain)
    {
        int n = 0;
        for (auto& p : chain)
            n += p->getStack().getLatencySamples();
        return n;
    }

    /** Plays a scene from start to end. `in` starts one bar early, for the plugins to warm up. */
    static Take play (const Scene& s, const Stereo& in, Chain& chain, const std::vector<float>& output, const std::function<void (const Moment&)>& eachFrame)
    {
        Song song;
        for (auto& p : chain)
            p->setPlayHead (&song);
        const int frames = in.size() / frameSamples - barFrames;
        const int early = latencyOf (chain); // the source goes in this much earlier, so the result comes out on the beat
        Take t { Stereo (frames * frameSamples), Stereo (frames * frameSamples), std::vector<char> ((size_t) frames) };
        juce::AudioBuffer<float> buf (2, frameSamples);
        for (int f = -barFrames; f < frames; ++f)
        {
            song.beats = 4.0 * f / barFrames;
            readFrame (in, (f + barFrames) * frameSamples + early, buf);
            const auto now = playFrame (s, chain, f, output, buf);
            if (f >= 0)
            {
                std::copy_n (buf.getReadPointer (0), frameSamples, t.after.l.begin() + f * frameSamples);
                std::copy_n (buf.getReadPointer (1), frameSamples, t.after.r.begin() + f * frameSamples);
                t.on[(size_t) f] = now.on;
                t.settled.push_back (now.on && ! now.onlyChange && now.bars >= (float) s.wetBars - 2.0f + 0.7f && now.bars < (float) s.wetBars);
            }
            if (eachFrame != nullptr)
                eachFrame (now);
        }
        for (auto& p : chain)
            p->setPlayHead (nullptr);
        const int late = latencyOf (chain) - early; // a control may have changed the latency on the way
        for (int i = 0; i < t.before.size(); ++i)
        {
            const auto from = (size_t) std::min (in.size() - 1, barSamples + i - late);
            t.before.l[(size_t) i] = in.l[from];
            t.before.r[(size_t) i] = in.r[from];
        }
        return t;
    }

    /** One video frame of sound from `at`, with silence after the end. */
    static void readFrame (const Stereo& s, int at, juce::AudioBuffer<float>& to)
    {
        for (int k = 0; k < frameSamples; ++k)
            for (int ch = 0; ch < 2; ++ch)
                to.setSample (ch, k, at + k < s.size() ? (ch == 0 ? s.l : s.r)[(size_t) (at + k)] : 0.0f);
    }

    //==========================================================================
    // Level

    /** Whether a video frame counts for the level match: the effect is on, the music plays, and it's the whole sound. */
    static auto matched (const Scene& s)
    {
        return [&s] (int f)
        {
            const float bars = (float) f / (float) barFrames - (float) s.dryBars;
            return bars >= 0.0f && bars < std::min ((float) s.wetBars, s.heldFrom) && ! within (s.off, bars) && ! within (s.delta, bars);
        };
    }

    /** K-weighted power of every video frame. */
    static std::vector<double> framePowers (const Stereo& s)
    {
        std::vector<double> power ((size_t) (s.size() / frameSamples), 0.0);
        KWeighting l, r;
        for (int i = 0; i < (int) power.size() * frameSamples; ++i)
        {
            const double a = l (s.l[(size_t) i]), b = r (s.r[(size_t) i]);
            power[(size_t) (i / frameSamples)] += a * a + b * b;
        }
        return power;
    }

    /** Output, in dB for every video frame, that keeps the result as loud as the source all the way:
        the difference in loudness around that moment, a beat or two at a time. Pauses in the source
        don't count (as in BS.1770), so an echo that fills one isn't turned down for it. When the
        source has ended, Output stays where it was, and the tail rings out by itself. */
    static std::vector<float> rideLevel (const Take& t, const std::function<bool (int)>& counts, float bars)
    {
        const auto before = framePowers (t.before), after = framePowers (t.after);
        const int frames = (int) before.size(), reach = juce::roundToInt (bars * (float) barFrames);
        double sum = 0.0;
        int n = 0;
        for (int f = 0; f < frames; ++f)
            if (counts (f))
            {
                sum += before[(size_t) f];
                ++n;
            }
        const double pause = 0.03 * sum / std::max (1, n); // 15 dB below the average
        std::vector<float> db ((size_t) frames, 0.0f);
        float last = 0.0f;
        int first = -1;
        for (int f = 0; f < frames; ++f)
        {
            double b = 0.0, a = 0.0;
            for (int d = -reach + 1; d < reach; ++d)
                if (const int k = f + d; k >= 0 && k < frames && counts (k) && before[(size_t) k] > pause)
                {
                    const double w = 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * d / reach);
                    b += w * before[(size_t) k];
                    a += w * after[(size_t) k];
                }
            if (b > 0.0 && a > 0.0)
            {
                last = (float) juce::jlimit (-24.0, 24.0, 10.0 * std::log10 (b / a));
                first = first < 0 ? f : first;
            }
            db[(size_t) f] = last;
        }
        for (int f = 0; f < first; ++f)
            db[(size_t) f] = db[(size_t) first];
        int end = frames - 1;
        while (end > 0 && ! counts (end))
            --end;
        std::fill (db.begin() + end, db.end(), db[(size_t) end]);
        return db;
    }

    /** The plugins' Output comes last, so its effect can be worked out without playing again. */
    static void applyLevel (Take& t, const std::vector<float>& db)
    {
        for (int i = 0; i < t.after.size(); ++i)
            if (const auto f = (size_t) (i / frameSamples); t.on[f])
            {
                const float share = (float) (i % frameSamples) / (float) frameSamples, next = db[std::min (db.size() - 1, f + 1)];
                const float g = juce::Decibels::decibelsToGain (db[f] + share * (next - db[f]));
                t.after.l[(size_t) i] *= g;
                t.after.r[(size_t) i] *= g;
            }
    }

    /** Integrated loudness as in BS.1770-4: 400 ms blocks 100 ms apart, without those that are 10 LU quieter than the rest. */
    static double integrated (const std::vector<double>& power, const std::function<bool (int)>& counts)
    {
        std::vector<double> blocks;
        for (int f = 0; f + 12 <= (int) power.size(); f += 3)
        {
            double sum = 0.0;
            bool whole = true;
            for (int k = f; whole && k < f + 12; ++k)
            {
                whole = counts (k);
                sum += power[(size_t) k];
            }
            if (whole)
                blocks.push_back (sum / (12.0 * frameSamples));
        }
        auto mean = [&blocks] (double gate)
        {
            double sum = 0.0;
            int n = 0;
            for (double b : blocks)
                if (b > gate)
                {
                    sum += b;
                    ++n;
                }
            return n > 0 ? sum / n : 0.0;
        };
        return -0.691 + 10.0 * std::log10 (std::max (1.0e-12, mean (0.1 * mean (1.0e-7))));
    }

    /** How much louder the result is than the source: over everything that counts, and in the bar where it is furthest off. */
    static std::pair<double, double> levelGaps (const Take& t, const std::function<bool (int)>& counts)
    {
        const auto before = framePowers (t.before), after = framePowers (t.after);
        double worst = 0.0;
        for (int f = 0; f + barFrames <= (int) before.size(); ++f)
        {
            double b = 1.0e-9, a = 1.0e-9;
            bool whole = true;
            for (int k = f; whole && k < f + barFrames; ++k)
            {
                whole = counts (k);
                b += before[(size_t) k];
                a += after[(size_t) k];
            }
            if (const double gap = 10.0 * std::log10 (a / b); whole && std::abs (gap) > std::abs (worst))
                worst = gap;
        }
        return { integrated (after, counts) - integrated (before, counts), worst };
    }

    //==========================================================================
    // Plugins

    static bool isShared (const juce::String& name)
    {
        return name == ParamIDs::mix || name == ParamIDs::amount || name == ParamIDs::outGain || name == ParamIDs::inGain
               || name.startsWith (ParamIDs::motion) || name.startsWith (ParamIDs::focus);
    }
    static juce::String effectKey (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }
    static juce::String fullId (EffectId id, const juce::String& name) { return isShared (name) ? name : effectKey (id) + "." + name; }
    static juce::String effectFull (EffectId id) { return juce::String::fromUTF8 (getFullDisplayName (id).c_str()); }
    static juce::String presetShort (const juce::String& p) { return p.contains (": ") ? p.fromFirstOccurrenceOf (": ", false, false) : p; }

    static void setPlain (AfaxProcessor& p, const juce::String& id, float plain)
    {
        if (auto* param = p.getState().getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (plain));
    }

    /** A control by its name in the script: the effect's own, or one that every effect has. */
    static juce::RangedAudioParameter* findParam (AfaxProcessor& p, EffectId id, const juce::String& name)
    {
        auto* param = p.getState().getParameter (fullId (id, name));
        if (param == nullptr)
            std::fprintf (stderr, "unknown parameter %s of %s\n", name.toRawUTF8(), effectKey (id).toRawUTF8());
        return param;
    }

    static std::unique_ptr<AfaxProcessor> makeProcessor (const Setting& s)
    {
        auto p = std::make_unique<AfaxProcessor>();
        p->setNonRealtime (true);
        p->setPlayConfigDetails (2, 2, sr, frameSamples);
        p->prepareToPlay (sr, frameSamples);
        p->setUiAdvanced (s.advanced);
        setPlain (*p, ParamIDs::effect, (float) s.effect);
        p->serviceEffects();
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;
        for (int k = 0; k < 4; ++k) // past the effect-switch crossfade
        {
            buf.clear();
            p->processBlock (buf, midi);
        }
        p->serviceEffects();
        if (s.preset.isNotEmpty())
        {
            const auto entries = p->getPresets().getEntries (s.effect);
            const auto found = std::find_if (entries.begin(), entries.end(), [&] (auto& e) { return e.name == s.preset; });
            if (found != entries.end())
                p->getPresets().load (*found);
            else
                std::fprintf (stderr, "unknown preset %s\n", s.preset.toRawUTF8());
        }
        for (auto& [name, v] : s.values)
            if (auto* param = findParam (*p, s.effect, name))
                param->setValueNotifyingHost (param->convertTo0to1 (v));
        p->serviceEffects();
        return p;
    }

    /** A loop with a plugin already on it, as it might come from the studio. It goes round once before
        it counts, so the reverb of the last bar rings into the first. */
    static Stereo recordedThrough (const Stereo& loop, const Setting& s, const std::vector<Move>& moves = {})
    {
        auto p = makeProcessor (s);
        Stereo out (loop.size());
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;
        for (int round = 0; round < 2; ++round)
            for (int at = 0; at + frameSamples <= loop.size(); at += frameSamples)
            {
                readFrame (loop, at, buf);
                for (auto& m : moves)
                    if (auto* param = findParam (*p, s.effect, m.param))
                        param->setValueNotifyingHost (moveValue (m, *param, (float) at / (float) barSamples));
                p->processBlock (buf, midi);
                std::copy_n (buf.getReadPointer (0), frameSamples, out.l.begin() + at);
                std::copy_n (buf.getReadPointer (1), frameSamples, out.r.begin() + at);
            }
        return out;
    }

    static std::unique_ptr<AfaxProcessor> makeStack (const Scene& s)
    {
        auto p = std::make_unique<AfaxProcessor>();
        p->setNonRealtime (true);
        p->setPlayConfigDetails (2, 2, sr, frameSamples);
        p->getStack().load (stackOf (s));
        for (auto& [name, v] : s.fx.values)
            if (auto* param = findParam (*p, s.fx.effect, name))
                param->setValueNotifyingHost (param->convertTo0to1 (v));
        p->prepareToPlay (sr, frameSamples);
        for (int k = 0; k < 4; ++k)
            p->serviceEffects();
        p->prepareToPlay (sr, frameSamples); // now with everything the presets asked for in place
        return p;
    }

    static Chain makeChain (const Scene& s)
    {
        Chain chain;
        if (s.stack.isNotEmpty())
        {
            chain.push_back (makeStack (s));
            return chain;
        }
        chain.push_back (makeProcessor (s.fx));
        if (s.second)
            chain.push_back (makeProcessor (*s.second));
        return chain;
    }

    //==========================================================================
    void renderScene (const Scene& s, int number)
    {
        const Stereo in = sourceOf (s);
        Take take;
        {
            auto chain = makeChain (s);
            take = play (s, in, chain, {}, nullptr);
        }
        const std::vector<float> output = s.getsLouder ? std::vector<float>() : rideLevel (take, matched (s), s.rideBars);
        if (! s.getsLouder)
            applyLevel (take, output);

        auto chain = makeChain (s);
        Film film (*this, s, take, chain);
        Log log;
        log.scene = &s;
        log.start = framesWritten;
        log.wetStart = framesWritten + s.dryBars * barFrames;
        Take final = play (s, in, chain, output, [&] (const Moment& now) { film.shoot (now, number); });
        if (s.stack.isNotEmpty()) // its last effect has an Output of its own, so the level is matched after the plugin
            applyLevel (final, output);
        if (mode != Mode::film)
            framesWritten += (int) final.on.size();
        log.end = framesWritten;
        addAudio (final, s.tailBars > 0 ? barSamples * 3 / 4 : 480); // a tail fades over most of its last bar

        if (! output.empty())
            log.output = juce::Range<float>::emptyRange (output[(size_t) (s.dryBars * barFrames)]);
        for (int f = 0; f < (int) output.size(); ++f)
            if (matched (s) (f))
                log.output = log.output.getUnionWith (output[(size_t) f]);
        std::tie (log.levelGap, log.worstGap) = levelGaps (final, matched (s));
        log.fact = s.fact != nullptr ? s.fact (take) : juce::String();
        log.settings[0] = s.stack.isEmpty() ? describe (*chain[0], s.fx.effect) : describeStack (*chain[0], s);
        if (s.second)
            log.settings[1] = describe (*chain[1], s.second->effect);
        for (auto& m : s.moves)
            if (auto& unit = unitOf (s, chain, m.plugin); auto* p = findParam (unit, unit.getSelectedEffect(), m.param))
            {
                log.moves << "<br>**" << (m.plugin > 0 ? "Plugin " + juce::String (m.plugin + 1) + ", m" : juce::String ("M")) << "ove " << m.param << ":** ";
                for (size_t k = 0; k < m.at.size(); ++k)
                    log.moves << (k ? ", " : "") << p->getText (p->convertTo0to1 (m.at[k].second), 64) << " at " << juce::String (m.at[k].first, 2) << " bars";
            }
        savePresetFiles (chain, s, number);
        logs.push_back (log);
        std::fprintf (stderr, "%2d %-15s %-30s Output %+5.1f .. %+5.1f dB, on against off %+4.1f LU, worst bar %+4.1f LU   %s\n", number, s.section.toRawUTF8(), s.title.toRawUTF8(),
                      log.output.getStart(), log.output.getEnd(), log.levelGap, log.worstGap, log.fact.toRawUTF8());
        if (! s.getsLouder && std::abs (log.levelGap) > 1.0)
            std::fprintf (stderr, "   WARNING: misses the level match\n");
    }

    /** Adds a scene to the reel, with short fades at its edges so that cuts never click. */
    void addAudio (const Take& t, int fadeOut)
    {
        for (auto [from, to] : { std::pair { &t.after, &reel }, { &t.before, &untouched } })
            for (int i = 0; i < from->size(); ++i)
            {
                const float edge = std::min ({ 1.0f, (float) i / 48.0f, (float) (from->size() - i) / (float) fadeOut });
                to->l.push_back (from->l[(size_t) i] * edge);
                to->r.push_back (from->r[(size_t) i] * edge);
            }
    }

    struct Log
    {
        const Scene* scene = nullptr;
        int start = 0, wetStart = 0, end = 0;
        juce::Range<float> output;                 // dB, while the effect is on
        double levelGap = 0.0, worstGap = 0.0;     // LU, on against off
        juce::String fact, settings[2], moves;
    };

    //==========================================================================
    // Picture

    static constexpr int margin = 48, top = 84, laneHeight = 200, laneY = 852, laneWidth = videoW - 2 * margin;

    /** Around the window: the colour of its header band, flat, with the words in the plugin's own typeface. */
    struct Page
    {
        juce::Colour ground, ink, quiet, line, accent;
        /** A stack belongs to no effect: the near black of the strip with the chain. */
        Page() : ground (ChainBar::Colours::back), ink (ChainBar::Colours::ink), quiet (ChainBar::Colours::quiet), line (ground.interpolatedWith (ink, 0.26f)), accent (0xffff5a4f) {}
        explicit Page (EffectId id)
        {
            const Inks inks (getEffectInfo (id).palette, false);
            ground = inks.header;
            ink = inks.headerInk;
            quiet = ground.interpolatedWith (ink, 0.74f);
            line = ground.interpolatedWith (ink, 0.26f);
            // The colour that stands out from both the ground and the ink.
            float best = 0.0f;
            for (auto c : { inks.signal, inks.third, inks.second, inks.clip })
                if (const float apart = std::min (contrastRatio (c, ground), 1.3f * contrastRatio (c, ink)); apart > best)
                {
                    best = apart;
                    accent = c;
                }
        }
        SoundPicture::Colours lane() const { return { ground.interpolatedWith (ink, 0.07f), ground.interpolatedWith (ink, 0.45f), ink, accent }; }
    };

    // The film shows one effect at a time, so it leaves out the strip with the chain.
    static EditorView* viewOf (juce::AudioProcessorEditor& editor)
    {
        auto* whole = dynamic_cast<AfaxEditor*> (&editor);
        return whole != nullptr ? &whole->getView() : nullptr;
    }

    static juce::Component* findControl (juce::Component& root, const juce::String& id)
    {
        for (auto* child : root.getChildren())
        {
            if (! child->isVisible())
                continue;
            if (child->getProperties()[paramIdProperty].toString() == id && ! child->getBounds().isEmpty())
                return child;
            if (auto* found = findControl (*child, id))
                return found;
        }
        return nullptr;
    }

    static void text (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> area, const juce::Font& font, juce::Colour colour,
                      juce::Justification place = juce::Justification::centredLeft)
    {
        g.setColour (colour);
        g.setFont (font);
        g.drawFittedText (t, area, place, 1, 0.8f);
    }

    static void drawTop (juce::Graphics& g, const Page& page, const juce::String& beside)
    {
        g.fillAll (page.ground);
        text (g, afaxName, { margin, 22, 120, 48 }, type::semibold (40.0f), page.ink, juce::Justification::bottomLeft);
        text (g, beside, { margin + 116, 22, 1100, 45 }, type::regular (28.0f), page.quiet, juce::Justification::bottomLeft);
    }

    static void drawOnOff (juce::Graphics& g, const Page& page, juce::Rectangle<int> area, bool isOn, const juce::String& words)
    {
        for (bool on : { false, true })
        {
            auto block = area.removeFromLeft (112);
            area.removeFromLeft (4);
            const bool here = isOn == on;
            g.setColour (here ? page.ink : page.line);
            if (here) g.fillRect (block); else g.drawRect (block, 3);
            text (g, on ? "On" : "Off", block, type::semibold (36.0f), here ? page.ground : page.quiet, juce::Justification::centred);
        }
        area.removeFromLeft (20);
        text (g, words, area, type::regular (28.0f), page.quiet);
    }

    /** What the picture under the window shows, and its colours. */
    static void drawLaneHeading (juce::Graphics& g, const Page& page, SoundPicture::Kind kind)
    {
        using K = SoundPicture::Kind;
        const auto colours = page.lane();
        const char* heading = kind == K::waveform ? "The waveform, before and after"
                              : kind == K::spectrum ? "The sound over time, low notes at the bottom, highs at the top"
                              : kind == K::stereo ? "Where the sound sits: left at the top, right at the bottom"
                              : kind == K::melody ? "The note that is sung, on one line for every semitone"
                              : kind == K::balance ? "The balance of the mix, from low to high"
                              : "What the effect adds and takes away, from low to high";
        juce::Rectangle<int> line (margin, laneY - 36, laneWidth, 30);
        text (g, heading, line, type::regular (24.0f), page.quiet);
        using Legend = std::vector<std::pair<juce::Colour, const char*>>;
        const auto legend = kind == K::change ? Legend { { colours.accent, "Taken away" }, { colours.after, "Added" } }
                            : kind == K::balance ? Legend { { colours.accent, "Too much or too little" }, { colours.after, "The mix" }, { colours.pale(), "Where finished songs lie" } }
                            : kind == K::stereo || kind == K::melody ? Legend { { colours.after, "After" }, { colours.before, "Before" } }
                            : Legend { { colours.accent, "Taken away" }, { colours.after, "After" }, { colours.before, "Before" } };
        for (auto& [colour, name] : legend)
        {
            const auto font = type::regular (24.0f);
            text (g, name, line.removeFromRight (juce::roundToInt (type::width (font, name)) + 4), font, page.quiet);
            line.removeFromRight (8);
            g.setColour (colour);
            g.fillRect (line.removeFromRight (18).withSizeKeepingCentre (18, 18));
            line.removeFromRight (24);
        }
    }

    /** Films one scene: the plugin's window, the controls that move, and a picture of the sound. */
    struct Film
    {
        Film (Reel& r, const Scene& s, const Take& take, Chain& c) : reel (r), scene (s), chain (c), page (s.stack.isEmpty() ? Page (s.fx.effect) : Page())
        {
            if (reel.mode == Mode::audioOnly)
                return;
            for (auto& p : chain)
            {
                editors.emplace_back (p->createEditor());
                editors.back()->setSize (AfaxEditor::baseWidth, AfaxEditor::baseHeight);
            }
            picture = std::make_unique<SoundPicture> (s.picture, take.before, take.after, take.on, laneWidth, laneHeight, page.lane(), s.pictureRange);
            if (s.fact != nullptr)
                fact = s.fact (take);
            for (auto& m : s.moves) // the number is about where the controls end up, and takes a bar to read
                factFrom = std::max (factFrom, m.at.back().first);
            factFrom = std::min (factFrom, (float) s.wetBars - 1.0f);
        }

        void shoot (const Moment& now, int number)
        {
            if (reel.mode == Mode::audioOnly)
                return;
            for (auto& e : editors)
                if (auto* view = viewOf (*e))
                {
                    if (scene.stack.isNotEmpty()) // the chain first: it changes which effect the window shows
                    {
                        auto& whole = dynamic_cast<AfaxEditor&> (*e);
                        whole.getChainBar().refresh();
                        view = &whole.getView();
                    }
                    view->setClock ((double) (now.frame + barFrames) / fps); // instruments follow the film's clock
                    view->pollNow();
                }
            if (now.frame % 3 != 2) // twenty times a second, as the plugin's own timer does it: Maisteri's balance line listens then
                for (auto& p : chain)
                    p->serviceEffects();
            followMoves (now.frame);
            if (now.frame < 0 || (reel.mode == Mode::stills && now.frame % 30 != 20))
                return;

            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            drawTop (g, page, scene.section);
            if (scene.stack.isNotEmpty())
                drawStack (g, now);
            else if (scene.second)
                drawPair (g, now);
            else
                drawSingle (g, now);
            drawLane (g, now);
            if (scene.dryBars == 0) // the opening title
                if (const float a = juce::jlimit (0.0f, 1.0f, 1.8f - (float) now.frame / 40.0f); a > 0.0f)
                    drawTitle (g, page, a);
            if (reel.mode == Mode::film)
                reel.writeFrame (frame);
            const auto name = juce::String (number).paddedLeft ('0', 2) + "_" + (scene.stack.isEmpty() ? effectKey (scene.fx.effect) : juce::String ("stack"));
            if (reel.mode == Mode::stills)
                reel.saveStill (frame.rescaled (videoW / 2, videoH / 2), name + "_" + juce::String (now.frame / 30).paddedLeft ('0', 2));
            else if (now.frame == (scene.dryBars + 1) * barFrames + barFrames / 2)
                reel.saveStill (frame, name);
        }

    private:
        /** Remembers which controls have just moved, so that they can be pointed out. */
        void followMoves (int frame)
        {
            for (auto& m : scene.moves)
            {
                auto& unit = unitOf (scene, chain, m.plugin);
                const auto id = fullId (unit.getSelectedEffect(), m.param);
                const float now = unit.getState().getParameter (id)->getValue();
                auto& last = moved[{ m.plugin, id }];
                if (last.value >= 0.0f && std::abs (now - last.value) > 0.0005f)
                    last.until = frame + (m.jumps ? 20 : 5);
                last.value = now;
            }
            thisFrame = frame;
        }
        bool isMoving (int plugin, const juce::String& id) const
        {
            const auto it = moved.find ({ plugin, id });
            return it != moved.end() && thisFrame < it->second.until;
        }

        void drawWindow (juce::Graphics& g, size_t plugin, juce::Point<int> at, float scale) const
        {
            auto& editor = *viewOf (*editors[plugin]);
            g.drawImageAt (editor.createComponentSnapshot (editor.getLocalBounds(), true, scale), at.x, at.y);
            // A frame around every control that moves right now, with its name.
            const auto effect = chain[plugin]->getSelectedEffect();
            const Inks inks (getEffectInfo (effect).palette, false);
            for (auto& [key, state] : moved)
            {
                if (key.first != (int) plugin || thisFrame >= state.until)
                    continue;
                auto* c = findControl (editor, key.second);
                if (c == nullptr)
                    continue;
                auto area = editor.getLocalArea (c, c->getLocalBounds());
                if (dynamic_cast<ParamPanel*> (c->getParentComponent()) != nullptr || dynamic_cast<EditorView*> (c->getParentComponent()) != nullptr)
                    area = area.withTop (area.getY() - 18);
                if (! editor.getLocalBounds().contains (area))
                    continue;
                g.setColour (inks.ink);
                g.drawRect (area.toFloat().expanded (2.0f) * scale + at.toFloat(), 3.0f);
            }
        }

        struct Hand { int plugin; juce::String id, label; };

        Hand handFor (const juce::String& shown) const
        {
            const int plugin = shown.startsWith ("2:") ? 1 : 0;
            const auto name = plugin == 1 ? shown.substring (2) : shown;
            const auto effect = (plugin == 0 ? scene.fx : *scene.second).effect;
            const auto id = fullId (effect, name);
            juce::String label = chain[(size_t) plugin]->getState().getParameter (id)->getName (64);
            for (const auto& spec : chain[(size_t) plugin]->getEffectHost().get ((int) effect).getUiParams())
                if (spec.id == id)
                    label = spec.label;
            if (name == ParamIDs::outGain)
                label = "Output";
            return { plugin, id, sentenceCase (label) };
        }

        /** What the effect hears from a control: Amount and Motion included. */
        juce::String valueOf (const Hand& h) const
        {
            auto& p = *chain[(size_t) h.plugin];
            auto* param = p.getState().getParameter (h.id);
            float plain = param->convertFrom0to1 (param->getValue());
            const auto& effect = p.getEffectHost().get ((int) p.getSelectedEffect());
            for (int i = 0; i < effect.getNumControls(); ++i)
                if (effect.getControlId (i) == h.id)
                    if (float v = 0.0f; effect.getMovedValue (i, v))
                        plain = v;
            return param->getText (param->convertTo0to1 (plain), 64);
        }

        /** One control, large: the plugin's own knob, its name and its value. */
        void drawHand (juce::Graphics& g, juce::Rectangle<int> cell, const Hand& h, bool off) const
        {
            const auto effect = chain[(size_t) h.plugin]->getSelectedEffect();
            const Inks inks (getEffectInfo (effect).palette, off);
            g.setColour (inks.plate);
            g.fillRect (cell);
            if (isMoving (h.plugin, h.id))
            {
                g.setColour (inks.ink);
                g.drawRect (cell.toFloat().reduced (1.5f), 3.0f);
            }
            auto r = cell.reduced (12, 8);
            if (auto* s = dynamic_cast<juce::Slider*> (findControl (*editors[(size_t) h.plugin], h.id)))
            {
                const auto box = s->getLookAndFeel().getSliderLayout (*s).sliderBounds;
                const float size = std::min ({ (float) box.getWidth(), (float) box.getHeight(), (float) s->getProperties().getWithDefault (Theme::knobSize, 84.0f) }) + 5.0f;
                const auto part = juce::Rectangle<float> (size, size).withCentre (box.toFloat().getCentre()).getSmallestIntegerContainer().getIntersection (s->getLocalBounds());
                const auto space = r.removeFromLeft (r.getHeight()).toFloat();
                const float scale = space.getHeight() / (float) std::max (part.getWidth(), part.getHeight());
                const auto dial = s->createComponentSnapshot (part, true, scale);
                g.drawImageAt (dial, juce::roundToInt (space.getCentreX() - (float) dial.getWidth() * 0.5f), juce::roundToInt (space.getCentreY() - (float) dial.getHeight() * 0.5f));
                r.removeFromLeft (16);
            }
            const int middle = r.getCentreY();
            text (g, h.label, r.withTop (middle - 42).withHeight (34), type::regular (26.0f), inks.quiet);
            text (g, valueOf (h), r.withTop (middle - 8).withHeight (48), type::semibold (40.0f), inks.ink);
        }

        void drawSwitch (juce::Graphics& g, juce::Rectangle<int> area, const Moment& now) const
        {
            const bool tail = now.bars >= (float) scene.wetBars;
            drawOnOff (g, page, area, now.on, now.onlyChange && now.on ? "Only what it takes away" : tail ? "The music has stopped" : now.on ? (scene.stack.isEmpty() ? "With the effect" : "With the stack") : "The untouched sound");
        }

        void drawSingle (juce::Graphics& g, const Moment& now) const
        {
            constexpr float scale = 1.2f;
            drawWindow (g, 0, { margin, top }, scale);
            const int x = margin + (int) (EditorView::baseWidth * scale) + 44, w = videoW - margin - x, bottom = top + (int) (EditorView::baseHeight * scale);
            const auto& info = getEffectInfo (scene.fx.effect);
            int y = top;
            drawPictogram (g, juce::Rectangle<int> (x, y, 76, 76).toFloat(), info.id, page.ink, page.accent, page.ground);
            text (g, juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()), { x + 94, y - 4, w - 94, 46 }, type::semibold (38.0f), page.ink);
            text (g, juce::String::fromUTF8 (info.category.data(), (int) info.category.size()), { x + 94, y + 40, w - 94, 36 }, type::regular (26.0f), page.quiet);
            y += 76 + 22;
            g.setColour (page.line);
            g.fillRect (x, y, w, 2);
            y += 20;
            text (g, scene.title, { x, y, w, 64 }, type::semibold (52.0f), page.ink);
            y += 70;
            for (auto& line : scene.notes)
            {
                text (g, line, { x, y, w, 38 }, type::regular (28.0f), page.ink);
                y += 38;
            }
            y += 22;
            const int rows = (scene.show.size() + 1) / 2, h = 118;
            for (int i = 0; i < scene.show.size(); ++i)
                drawHand (g, { x + (i % 2) * (w / 2 + 3), y + (i / 2) * (h + 6), w / 2 - 3, h }, handFor (scene.show[i]), ! now.on);
            y += rows * (h + 6) + 14;
            if (fact.isNotEmpty() && now.bars >= factFrom)
            {
                text (g, "Measured", { x, y, w, 30 }, type::regular (24.0f), page.quiet);
                text (g, fact, { x, y + 28, w, 42 }, type::semibold (34.0f), page.ink);
            }
            drawSwitch (g, { x, bottom - 68, w, 68 }, now);
        }

        /** The whole window, with the chain along its top, and the effects in order beside it. */
        void drawStack (juce::Graphics& g, const Moment& now) const
        {
            const auto beside = drawWholeWindow (g, *editors[0]);
            const int x = beside.getX(), w = beside.getWidth(), bottom = beside.getBottom();
            int y = top;
            text (g, scene.title, { x, y - 6, w, 64 }, type::semibold (52.0f), page.ink);
            y += 70;
            for (auto& line : scene.notes)
            {
                text (g, line, { x, y, w, 38 }, type::regular (28.0f), page.ink);
                y += 38;
            }
            y += 22;
            const auto units = chain[0]->getStack().getLayout();
            const int h = std::min (80, (bottom - 68 - 24 - y) / (int) units.size());
            for (size_t i = 0; i < units.size(); ++i, y += h)
            {
                const auto& info = getEffectInfo (units[i]->getSelectedEffect());
                const Page own (info.id);
                const bool on = now.on && units[i]->isUnitOn();
                auto row = juce::Rectangle<int> (x, y, w, h - 6);
                g.setColour (on ? own.ground : page.line);
                if (on) g.fillRect (row); else g.drawRect (row, 2);
                const auto ink = on ? own.ink : page.quiet;
                row.reduce (16, 0);
                text (g, juce::String ((int) i + 1), row.removeFromLeft (34), type::semibold (30.0f), ink);
                const auto sign = row.removeFromLeft (h - 22).withSizeKeepingCentre (h - 22, h - 22).toFloat();
                drawPictogram (g, sign, info.id, ink, on ? own.accent : page.quiet, on ? own.ground : page.ground);
                row.removeFromLeft (18);
                text (g, juce::String::fromUTF8 (info.category.data(), (int) info.category.size()), row.removeFromRight (310), type::regular (26.0f), on ? own.quiet : page.quiet, juce::Justification::centredRight);
                text (g, juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()), row, type::semibold (34.0f), ink);
            }
            drawSwitch (g, { x, bottom - 68, w, 68 }, now);
        }

        /** Two plugins in a row, side by side. */
        void drawPair (juce::Graphics& g, const Moment& now) const
        {
            constexpr int gap = 56, w = (laneWidth - gap) / 2;
            const float scale = (float) w / (float) EditorView::baseWidth;
            const int h = juce::roundToInt ((float) EditorView::baseHeight * scale);
            drawWindow (g, 0, { margin, top }, scale);
            drawWindow (g, 1, { margin + w + gap, top }, scale);
            const float cx = (float) (margin + w) + gap * 0.5f, cy = (float) top + (float) h * 0.5f;
            juce::Path arrow;
            arrow.addArrow ({ cx - 20.0f, cy, cx + 20.0f, cy }, 5.0f, 26.0f, 18.0f);
            g.setColour (page.ink);
            g.fillPath (arrow);
            const int y = top + h + 14;
            text (g, scene.title, { margin, y, 640, 50 }, type::semibold (44.0f), page.ink);
            for (int i = 0; i < scene.notes.size(); ++i)
                text (g, scene.notes[i], { margin, y + 50 + i * 32, 640, 32 }, type::regular (25.0f), page.ink);
            const int left = margin + 660, cell = (videoW - margin - left) / scene.show.size();
            for (int i = 0; i < scene.show.size(); ++i)
                drawHand (g, { left + i * cell, y + 2, cell - 6, 110 }, handFor (scene.show[i]), ! now.on);
            drawSwitch (g, { videoW - margin - 560, 16, 560, 54 }, now);
        }

        void drawLane (juce::Graphics& g, const Moment& now) const
        {
            using K = SoundPicture::Kind;
            drawLaneHeading (g, page, scene.picture);
            picture->draw (g, margin, laneY, now.frame * frameSamples);
            if (scene.picture == K::stereo)
                for (bool right : { false, true })
                    text (g, right ? "R" : "L", { margin + 10, right ? laneY + laneHeight - 36 : laneY + 4, 30, 32 }, type::semibold (24.0f), page.ink);
        }

        struct Moved { float value = -1.0f; int until = -1000; };

        Reel& reel;
        const Scene& scene;
        Chain& chain;
        Page page;
        std::vector<std::unique_ptr<juce::AudioProcessorEditor>> editors;
        std::unique_ptr<SoundPicture> picture;
        juce::String fact;
        float factFrom = 0.0f; // in bars, like Moment::bars
        std::map<std::pair<int, juce::String>, Moved> moved;
        int thisFrame = 0;
    };

    /** The opening: the name, one line and the sign of every effect. */
    static void drawTitle (juce::Graphics& g, const Page& page, float opacity)
    {
        g.beginTransparencyLayer (opacity);
        g.fillAll (page.ground);
        text (g, afaxName, { margin, 170, laneWidth, 300 }, type::semibold (260.0f), page.ink);
        text (g, juce::String (numEffects) + " effects. One free plugin.", { margin + 10, 480, laneWidth - 10, 80 }, type::regular (60.0f), page.ink);
        const float size = 62.0f, step = ((float) laneWidth - 20.0f - size) / (float) (numEffects - 1);
        for (const auto& info : getAllEffects())
            drawPictogram (g, { (float) margin + 10.0f + step * (float) info.id, 850.0f, size, size }, info.id, page.ink, page.ink, page.ground);
        g.endTransparencyLayer();
    }

    /** The end: what it is, where to get it, and the whole family by name. */
    void drawEndCard (juce::Graphics& g, float opacity) const
    {
        const Page page (EffectId::loyly);
        g.beginTransparencyLayer (opacity);
        g.fillAll (page.ground);
        text (g, afaxName, { margin, 24, laneWidth, 160 }, type::semibold (150.0f), page.ink);
        text (g, juce::String (numEffects) + " effects and " + presetCount() + " presets, free", { margin + 8, 188, laneWidth, 66 }, type::regular (54.0f), page.ink);
        text (g, "Download at " + siteUrl, { margin + 8, 256, laneWidth, 66 }, type::semibold (54.0f), page.ink);
        text (g, "VST3, CLAP, AU and FL Studio, for Windows and Mac", { margin + 8, 330, laneWidth, 42 }, type::regular (32.0f), page.quiet);
        juce::StringArray players;
        for (const auto& c : credits)
            players.add (juce::String (c.work) + " (" + c.shortName + ")");
        text (g, "Guitars and singer: " + players.joinIntoString (", ") + ", " + creditLicence + ", shortened and retuned", { margin + 8, 380, laneWidth, 36 }, type::regular (24.0f), page.quiet);
        constexpr int columns = 6, rows = (numEffects + columns - 1) / columns, gap = 12, w = (laneWidth - (columns - 1) * gap) / columns, h = 140;
        for (const auto& info : getAllEffects())
        {
            const Page own (info.id);
            const juce::Rectangle<int> tile (margin + ((int) info.id % columns) * (w + gap), videoH - margin - rows * h - (rows - 1) * gap + ((int) info.id / columns) * (h + gap), w, h);
            g.setColour (own.ground);
            g.fillRect (tile);
            g.setColour (own.line); // some grounds are nearly as dark as the page
            g.drawRect (tile, 2);
            const auto inside = tile.reduced (16);
            drawPictogram (g, inside.withSize (64, 64).toFloat(), info.id, own.ink, own.accent, own.ground);
            text (g, juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()), inside.withTrimmedLeft (74).withHeight (64), type::semibold (34.0f), own.ink);
            text (g, juce::String::fromUTF8 (info.category.data(), (int) info.category.size()), inside.withTop (inside.getBottom() - 34), type::regular (27.0f), own.quiet);
        }
        g.endTransparencyLayer();
    }

    /** "1,357" */
    static juce::String presetCount()
    {
        AfaxProcessor p;
        size_t n = 0;
        for (const auto& info : getAllEffects())
            for (const auto& e : p.getPresets().getEntries (info.id))
                n += e.kind == PresetManager::Entry::Kind::factory ? 1 : 0;
        return juce::String (n / 1000) + "," + juce::String (n % 1000).paddedLeft ('0', 3);
    }

    void writeFrame (const juce::Image& img)
    {
        const juce::Image::BitmapData data (img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < videoH; ++y)
            std::fwrite (data.getLinePointer (y), 4, (size_t) videoW, video);
        ++framesWritten;
    }

    void saveStill (const juce::Image& img, const juce::String& name) const
    {
        const auto file = outDir.getChildFile ("stills").getChildFile (name + ".png");
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    //==========================================================================
    // The last scene: one song that uses every effect, then the end card over what still rings.

    static constexpr int dropBar = 10, songBars = 14, cardBars = 4;
    static constexpr float songFreeze = 9.42f; // on the last sung vowel before the silence

    struct Track
    {
        juce::String name;
        const Stereo* loop = nullptr; // none for the mix, which gets the sum of the others
        float level = 1.0f;
        std::array<int, 4> bars {};   // which bar of its loop plays in each bar of a four-bar phrase; -1 = none
        std::vector<Scene> players;   // its plugins, in order
    };

    std::vector<Track> songTracks()
    {
        using E = EffectId;
        auto l = [this] (const char* name) { return &loops[name]; };
        // One plugin of the song: it comes on at a bar and stays. Moves count from the start of the song.
        auto plugin = [] (Setting fx, float from, std::vector<Move> moves = {})
        {
            Scene s;
            s.fx = std::move (fx);
            s.dryBars = 0;
            s.wetBars = songBars;
            s.tailBars = cardBars;
            s.moves = std::move (moves);
            s.off = { { 0.0f, from } };
            return s;
        };
        auto target = [] (const char* control) { return (float) Movement::targetFor (control); };
        std::vector<Track> t;
        t.push_back ({ "Drums", l ("drums"), 0.8f, { 0, 1, 2, 3 }, {} });
        t.back().players.push_back (plugin ({ E::portsari, "Start Here: Drums, Tight and Dry", { { "threshold", -20 }, { "hysteresis", 2 } } }, 1.5f, { { "range", { { 1.5f, 0 }, { 2.3f, 30 } } } }));
        t.back().players.push_back (plugin ({ E::nakkimuki, "Start Here: Drums, Fat and Greasy", { { "high", 170 } } }, 2, { { "amount", { { 2, 0 }, { 3, 100 } } } }));
        t.back().players.push_back (plugin ({ E::presoori, "Start Here: Drums, Snap and Weight" }, 2.5f, { { "amount", { { 2.5f, 0 }, { 3.5f, 110 } } } }));
        t.back().players.push_back (plugin ({ E::takakontti, "Start Here: Kick, More Weight" }, 1, { { "boost", { { 1, 0 }, { 1.9f, 8 } } }, { "presence", { { 1, 0 }, { 1.9f, 30 } } } }));
        t.push_back ({ "Bass", l ("bass"), 0.4f, { 0, 1, 2, 3 }, {} });
        t.back().players.push_back (plugin ({ E::hella, "Start Here: Bass, Deep and Clear" }, 2, { { "low", { { 2, 0 }, { 2.8f, 7 } } }, { "mid", { { 2, 0 }, { 2.8f, 3 } } } }));
        t.back().players.push_back (plugin ({ E::dissari, "Start Here: Bass, Growl With a Clean Bottom" }, 3, { { "amount", { { 3, 0 }, { 4, 110 } } } }));
        t.push_back ({ "Vocal chops", l ("vocalchop"), 0.6f, { 0, 1, -1, -1 }, {} });
        t.back().players.push_back (plugin ({ E::bittikrassari, {}, { { "bits", 9 }, { "rate", 14000 }, { "beatslice", 3 }, { "beatwhen", 2 }, { "beat", 1 } } }, 3.5f,
                                            { { "beat", { { 3.5f, 1 }, { 7, 3 }, { 10, 1 } }, true }, { "rate", { { 3.5f, 48000 }, { 4, 14000 }, { 11, 14000 }, { 11.9f, 5000 } } } }));
        t.back().players.back().rideBars = 2.0f;
        t.push_back ({ "Vocal", l ("vocal"), 0.9f, { -1, -1, 0, 1 }, {} });
        t.back().players.push_back (plugin ({ E::viritys, "Start Here: Vocal, Third Above in Key", { { "key", 9 }, { "scale", 2 } } }, 1));
        // Peikko sings along an octave above, and holds the last vowel through the silence before the drop.
        t.back().players.push_back (plugin ({ E::peikko, "Pop: Vocal Sparkle an Octave Above" }, 1.5f,
                                            { { "mix", { { 1.5f, 0 }, { 1.8f, 45 }, { songFreeze, 45 }, { 9.6f, 100 }, { dropBar, 100 }, { dropBar + 0.1f, 45 } } },
                                              { "freeze", { { 0, 0 }, { songFreeze, 1 }, { dropBar, 0 } }, true },
                                              { "formant", { { 1.5f, 3 }, { songFreeze, 3 }, { dropBar, -12 }, { dropBar + 0.05f, 3 } } } }));
        t.back().players.back().heldFrom = songFreeze;
        t.back().players.push_back (plugin ({ E::diiassari, "Start Here: Vocal, Bright Pop Take" }, 4, { { "threshold", { { 4, 0 }, { 4.8f, -24 } } } }));
        t.back().players.push_back (plugin ({ E::tuiske, "Start Here: Vocal, Expensive Air" }, 3, { { "air", { { 3, 0 }, { 3.8f, 65 } } }, { "presence", { { 3, 0 }, { 3.8f, 25 } } } }));
        t.back().players.push_back (plugin ({ E::chorus, "Start Here: Vocal, Sung Twice" }, 4.5f, { { "level", { { 4.5f, 0 }, { 5.3f, 80 } } } }));
        t.back().players.push_back (plugin ({ E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "level", 32 }, { "duck", 20 } } }, 5,
                                            { { "level", { { 5, 0 }, { 5.8f, 32 }, { 13.8f, 32 }, { 15.2f, 100 } } }, { "decay", { { 12, 10 }, { 13.5f, 20 } } }, { "shimmer", { { 12.5f, 15 }, { 14, 45 } } } }));
        t.push_back ({ "Synth", l ("synth"), 0.6f, { 0, 1, 2, 3 }, {} });
        t.back().players.push_back (plugin ({ E::suodatin, {}, { { "type", 4 }, { "cutoff", 1200 }, { "resonance", 45 }, { "drive", 25 }, { "motion_target", target ("suodatin.cutoff") }, { "motion_note", 6 },
                                                                 { "motion_shape", 5 }, { "motion_depth", 45 }, { "motion", 1 } } },
                                            5.5f, { { "cutoff", { { 5.5f, 9000 }, { 6.2f, 700 }, { 8, 700 }, { 9.7f, 6000 }, { 10, 2600 }, { 13.8f, 9000 } } } }));
        t.back().players.push_back (plugin ({ E::flainsari, "Start Here: Synth, Rising Without End" }, 6, { { "amount", { { 6, 0 }, { 7, 100 } } } }));
        t.back().players.push_back (plugin ({ E::hanuri, "Start Here: Keys, Slightly Apart" }, 5, { { "level", { { 5, 0 }, { 5.8f, 65 } } } }));
        t.push_back ({ "Keys", l ("keys"), 0.55f, { 0, 1, 2, 3 }, {} });
        t.back().players.push_back (plugin ({ E::feisseri, "Start Here: Keys, Electric Piano Sway" }, 6.5f, { { "amount", { { 6.5f, 0 }, { 7.3f, 120 } } } }));
        t.back().players.push_back (plugin ({ E::majakka, "Start Here: Keys, Stage Piano Side to Side" }, 6, { { "depth", { { 6, 0 }, { 6.8f, 80 } } } }));
        t.back().players.push_back (plugin ({ E::diilei, "Keys: Ethereal, Piano Ripples" }, 7, { { "level", { { 7, 0 }, { 7.8f, 38 }, { 13.8f, 38 }, { 15.2f, 100 } } }, { "feedback", { { 12.5f, 60 }, { 14, 95 } } } }));
        t.push_back ({ "Whole mix", nullptr, 1.0f, {}, {} });
        t.back().players.push_back (plugin ({ E::iikuu, "Start Here: Mix, Smile Without Mud" }, 8, { { "b1freq", { { 8, 25 }, { 8.6f, 25 }, { 9.72f, 420 }, { 9.95f, 420 }, { 10, 25 } } } }));
        t.back().players.push_back (plugin ({ E::moltibandi, "Start Here: Mix, Gentle Glue" }, 8.5f, { { "amount", { { 8.5f, 0 }, { 9.3f, 110 } } } }));
        t.back().players.push_back (plugin ({ E::loyly, "Start Here: Mix, Console Glue" }, 7.5f, { { "amount", { { 7.5f, 0 }, { 8.3f, 100 } } } }));
        t.back().players.push_back (plugin ({ E::masteri, "Start Here: Streaming -14", { { "loudness", 5 }, { "b4freq", 9000 }, { "b2freq", 280 } } }, 9,
                                            { { "tone", { { 9, 0 }, { 9.7f, 40 } } }, { "width", { { 9, 100 }, { 9.7f, 170 } } }, { "b4gain", { { 9, 0 }, { 9.7f, 4 } } }, { "b2gain", { { 9, 0 }, { 9.7f, -2.5f } } } }));
        t.back().players.push_back (plugin ({ E::limitteri, {}, { { "gain", 0 }, { "ceiling", -1 }, { "style", 1 } } }, 9.5f, { { "gain", { { 9.5f, 0 }, { 9.75f, 0 }, { 10.4f, 5 } } } }));
        return t;
    }

    /** A track's bars, one bar early. The song's first two bars are the end of a phrase, so the
        eight bars that follow and the drop both start on a phrase of their own. */
    static Stereo songSource (const Track& t)
    {
        Stereo in ((1 + songBars + cardBars) * barSamples);
        const int loopBars = t.loop->size() / barSamples;
        int last = -2;
        for (int b = -1; b < songBars; ++b)
        {
            const int which = t.bars[(size_t) ((b + 6) % 4)], at = (b + 1) * barSamples;
            if (which >= 0)
                copyBar (*t.loop, which % loopBars, in, at);
            if (at > 0 && which != (last + 1) % loopBars && last != which)
                softenJoin (in, at, 480);
            last = which;
        }
        softenJoin (in, (1 + songBars) * barSamples, 1920);
        const int drop = (1 + dropBar) * barSamples, breath = barSamples / 4; // a beat of silence before the drop
        for (auto* ch : { &in.l, &in.r })
        {
            for (int i = 0; i < 960; ++i)
                (*ch)[(size_t) (drop - breath - 960 + i)] *= 1.0f - (float) i / 960.0f;
            std::fill (ch->begin() + drop - breath, ch->begin() + drop, 0.0f);
        }
        in.gain (t.level);
        return in;
    }

    void renderFinale()
    {
        auto tracks = songTracks();
        std::vector<Stereo> raw;
        Stereo rawSum ((1 + songBars + cardBars) * barSamples);
        for (auto& t : tracks)
            if (t.loop != nullptr)
            {
                raw.push_back (songSource (t));
                rawSum = mix ({ { &rawSum, 1.0f }, { &raw.back(), 1.0f } });
            }
        const auto level = (float) juce::Decibels::decibelsToGain (sourceLufs - loudness (rawSum, barSamples, (1 + songBars) * barSamples));
        rawSum.gain (level);
        for (auto& r : raw)
            r.gain (level);

        // First one plugin after another, to find each one's level: every one is matched by itself.
        std::vector<std::vector<float>> output;
        std::vector<int> latency;
        Stereo sum (rawSum.size());
        for (size_t i = 0; i < tracks.size(); ++i)
        {
            Stereo sound = tracks[i].loop != nullptr ? raw[i] : sum;
            latency.push_back (0);
            for (auto& s : tracks[i].players)
            {
                auto chain = makeChain (s);
                latency.back() += latencyOf (chain);
                Take take = play (s, sound, chain, {}, nullptr);
                output.push_back (rideLevel (take, matched (s), s.rideBars));
                applyLevel (take, output.back());
                std::copy (take.after.l.begin(), take.after.l.end(), sound.l.begin() + barSamples);
                std::copy (take.after.r.begin(), take.after.r.end(), sound.r.begin() + barSamples);
                const auto [lowest, highest] = std::minmax_element (output.back().begin(), output.back().end());
                std::fprintf (stderr, "   %-12s %-14s Output %+5.1f .. %+5.1f dB\n", tracks[i].name.toRawUTF8(), effectKey (s.fx.effect).toRawUTF8(), *lowest, *highest);
            }
            if (tracks[i].loop != nullptr)
                sum = mix ({ { &sum, 1.0f }, { &sound, 1.0f } });
        }

        // Then all of them at once, on camera.
        const int frames = (songBars + cardBars) * barFrames;
        Song song;
        std::vector<Player> players;
        for (size_t i = 0; i < tracks.size(); ++i)
            for (auto& s : tracks[i].players)
            {
                players.push_back ({ &s, tracks[i].name, makeChain (s) });
                players.back().chain[0]->setPlayHead (&song);
                if (mode != Mode::audioOnly)
                {
                    players.back().editor.reset (players.back().chain[0]->createEditor());
                    players.back().editor->setSize (AfaxEditor::baseWidth, AfaxEditor::baseHeight);
                }
            }
        Take take { Stereo (frames * frameSamples), Stereo (frames * frameSamples), std::vector<char> ((size_t) frames, 1) };
        juce::AudioBuffer<float> part (2, frameSamples), all (2, frameSamples);
        finale.start = framesWritten;
        float first = (float) songBars;
        for (auto& t : tracks)
            for (auto& s : t.players)
                first = std::min (first, s.off[0].second);
        finale.wet = finale.start + juce::roundToInt (first * (float) barFrames);
        for (int f = -barFrames; f < frames; ++f)
        {
            song.beats = 4.0 * f / barFrames;
            all.clear();
            size_t n = 0;
            for (size_t i = 0; i < tracks.size(); ++i)
            {
                const bool isMix = tracks[i].loop == nullptr;
                if (! isMix) // each track goes in as much earlier as its plugins and the mix's are late
                    readFrame (raw[i], (f + barFrames) * frameSamples + latency[i] + latency.back(), part);
                for (size_t k = 0; k < tracks[i].players.size(); ++k, ++n)
                    players[n].now = playFrame (*players[n].scene, players[n].chain, f, output[n], isMix ? all : part);
                if (! isMix)
                    for (int ch = 0; ch < 2; ++ch)
                        all.addFrom (ch, 0, part, ch, 0, frameSamples);
            }
            if (f >= 0)
            {
                std::copy_n (all.getReadPointer (0), frameSamples, take.after.l.begin() + f * frameSamples);
                std::copy_n (all.getReadPointer (1), frameSamples, take.after.r.begin() + f * frameSamples);
            }
            if (mode != Mode::audioOnly)
                shootFinale (players, f);
        }
        if (mode != Mode::film)
            framesWritten += frames;
        finale.card = finale.start + songBars * barFrames;
        finale.end = framesWritten;
        for (int i = 0; i < take.before.size(); ++i)
        {
            take.before.l[(size_t) i] = rawSum.l[(size_t) (barSamples + i)];
            take.before.r[(size_t) i] = rawSum.r[(size_t) (barSamples + i)];
        }
        addAudio (take, barSamples * 3 / 2);
        const auto gaps = levelGaps (take, [] (int f) { return f >= dropBar * barFrames && f < songBars * barFrames; });
        finale.levelGap = gaps.first;
        for (auto& p : players)
            finale.settings.add (p.track + ": **" + effectFull (p.scene->fx.effect) + "** " + (p.scene->fx.preset.isNotEmpty() ? presetShort (p.scene->fx.preset) + ". " : "")
                                 + describe (*p.chain[0], p.scene->fx.effect));
        std::fprintf (stderr, "%2d %-15s all %d against none %+4.1f LU, worst bar %+4.1f LU\n", kitNumber() + 1, "The song", numEffects, gaps.first, gaps.second);
        if (std::abs (gaps.first) > 1.0)
            std::fprintf (stderr, "   WARNING: misses the level match\n");
    }

    //==========================================================================
    // The kit: eight tracks of NiilBongo's Synthwave kit, each through the ready-made stack for it

    static constexpr int kitTracks = 8, kitIntro = 2, kitAll = kitIntro + kitTracks, kitBars = kitAll + 6;

    struct KitTrack
    {
        juce::String name;
        Scene scene {};
        Stereo in;
        Take take;
        float fader = 1.0f, match = 1.0f; // while it plays alone
        Chain chain {};
        std::unique_ptr<juce::AudioProcessorEditor> editor {};
        AfaxEditor& window() const { return dynamic_cast<AfaxEditor&> (*editor); }
    };

    /** First the dry kit, then a bar for each track by itself, half of it dry, and then the whole kit, off and on. */
    void renderKit()
    {
        std::vector<KitTrack> tracks;
        const juce::String prefix = juce::String ("Drums: NiilBongo ") + kitName + " ";
        for (const auto& preset : getStackPresets())
            if (const auto name = juce::String::fromUTF8 (preset.name); name.startsWith (prefix))
            {
                const int t = (int) tracks.size();
                tracks.emplace_back();
                tracks.back().name = name.fromFirstOccurrenceOf (", ", false, false);
                auto& s = tracks.back().scene;
                s.stack = name;
                s.fx.effect = preset.steps[0].effect;
                s.audio = [this, t] () -> const Stereo& { return loops["kit" + juce::String (t + 1)]; };
                s.dryBars = 0;
                s.wetBars = kitBars;
                s.bars = { 8, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11, 11 }; // off and on play the same bar
                const float alone = (float) (kitIntro + t), all = (float) kitAll;
                s.off = { { 0.0f, alone + 0.5f }, { alone + 1.0f, all }, { all + 2.0f, all + 3.0f }, { all + 4.0f, all + 5.0f } };
            }
        if ((int) tracks.size() != kitTracks)
        {
            std::fprintf (stderr, "the kit has %d stacks, not %d\n", (int) tracks.size(), kitTracks);
            return;
        }
        for (auto& t : tracks)
        {
            t.in = sourceOf (t.scene, false); // at NiilBongo's own level, which its stacks are made for
            auto chain = makeChain (t.scene);
            t.take = play (t.scene, t.in, chain, {}, nullptr);
        }

        // Alone, a track is as loud as every other scene, unless its hits would stand out. The stacks keep the
        // balance of the kit, so the whole kit gets one level for all of them.
        const int frames = kitBars * barFrames, half = barSamples / 2;
        const auto db = [] (double d) { return (float) juce::Decibels::decibelsToGain (d); };
        const auto wholeKit = [&tracks] (bool after)
        {
            Stereo sum (kitBars * barSamples);
            for (auto& t : tracks)
                sum = mix ({ { &sum, 1.0f }, { after ? &t.take.after : &t.take.before, 1.0f } });
            return sum;
        };
        for (int i = 0; i < kitTracks; ++i)
        {
            auto& t = tracks[(size_t) i];
            const int from = (kitIntro + i) * barSamples, wet = from + half, to = from + barSamples;
            t.match = db (loudness (t.take.before, wet, to) - loudness (t.take.after, wet, to));
            float peak = 0.0f;
            for (int k = from; k < to; ++k)
                for (const auto* ch : { &t.take.after.l, &t.take.after.r })
                    peak = std::max (peak, std::abs ((*ch)[(size_t) k]) * (k < wet ? 1.0f : t.match));
            t.fader = std::min (db (sourceLufs - loudness (t.take.before, from, to)), db (kitPeakDb) / peak);
            std::fprintf (stderr, "   %-20s Output %+5.1f dB, alone at %.1f LUFS\n", t.name.toRawUTF8(), juce::Decibels::gainToDecibels (t.match),
                          loudness (t.take.before, from, to) + juce::Decibels::gainToDecibels (t.fader));
        }
        const auto& on = tracks[0].take.on;
        const auto playsAll = [&on] (int f) { return f >= kitAll * barFrames && on[(size_t) f] != 0; };
        const Stereo dryKit = wholeKit (false), wetKit = wholeKit (true);
        const float kitMatch = db (integrated (framePowers (dryKit), playsAll) - integrated (framePowers (wetKit), playsAll));
        const auto peakOfAll = [] (const Stereo& kitSum)
        {
            float peak = 0.0f;
            for (const auto* ch : { &kitSum.l, &kitSum.r })
                for (int i = 0; i < kitSum.size(); ++i)
                    if (i < kitIntro * barSamples || i >= kitAll * barSamples)
                        peak = std::max (peak, std::abs ((*ch)[(size_t) i]));
            return peak;
        };
        // One gain sets the whole film by its loudest peak, so the hits of the kit must not be that peak.
        const float kitFader = std::min (db (sourceLufs - loudness (dryKit, kitAll * barSamples)), db (kitPeakDb) / std::max (peakOfAll (dryKit), kitMatch * peakOfAll (wetKit)));

        // How loud a track is in each half bar.
        const auto gainAt = [&] (int track, int halfBar, bool after)
        {
            const int bar = halfBar / 2;
            const auto& t = tracks[(size_t) track];
            const bool isOn = after && halfBar < kitBars * 2 && t.take.on[(size_t) (halfBar * barFrames / 2)] != 0;
            if (bar < kitIntro || bar >= kitAll)
                return kitFader * (isOn ? kitMatch : 1.0f);
            return bar - kitIntro == track ? t.fader * (isOn ? t.match : 1.0f) : 0.0f;
        };
        Take take { Stereo (frames * frameSamples), Stereo (frames * frameSamples), std::vector<char> ((size_t) frames) };
        for (int t = 0; t < kitTracks; ++t)
        {
            const auto& own = tracks[(size_t) t].take;
            for (bool after : { false, true })
            {
                const auto& from = after ? own.after : own.before;
                auto& to = after ? take.after : take.before;
                for (int i = 0; i < to.size(); ++i)
                {
                    constexpr int turn = 96; // the faders move just before the beat, so that no hit loses its start
                    const int h = i / half, left = half - i % half;
                    float g = gainAt (t, h, after);
                    if (left < turn && h + 1 < kitBars * 2)
                        g += (gainAt (t, h + 1, after) - g) * (1.0f - (float) left / (float) turn);
                    to.l[(size_t) i] += g * from.l[(size_t) i];
                    to.r[(size_t) i] += g * from.r[(size_t) i];
                }
            }
            for (int f = 0; f < frames; ++f)
                take.on[(size_t) f] = (char) (take.on[(size_t) f] != 0 || own.on[(size_t) f] != 0);
        }

        kit.start = framesWritten;
        kit.wet = framesWritten + kitIntro * barFrames + barFrames / 2;
        if (mode != Mode::audioOnly)
            filmKit (tracks, take);
        if (mode != Mode::film)
            framesWritten += frames;
        kit.end = framesWritten;
        addAudio (take, 480);
        const auto gaps = levelGaps (take, playsAll);
        kit.levelGap = gaps.first;
        for (auto& t : tracks)
        {
            auto chain = makeChain (t.scene);
            kit.settings.add ("**" + t.name + "**: " + describeStack (*chain[0], t.scene));
        }
        std::fprintf (stderr, "%2d %-15s all eight tracks against none %+4.1f LU, worst bar %+4.1f LU\n", kitNumber(), "The kit", gaps.first, gaps.second);
    }

    void filmKit (std::vector<KitTrack>& tracks, const Take& take)
    {
        const Page page;
        const SoundPicture picture (SoundPicture::Kind::spectrum, take.before, take.after, take.on, laneWidth, laneHeight, page.lane(), 12.0f);
        Song song;
        int effects = 0;
        for (auto& t : tracks)
        {
            t.chain = makeChain (t.scene);
            t.chain[0]->setPlayHead (&song);
            t.editor.reset (t.chain[0]->createEditor());
            t.editor->setSize (AfaxEditor::baseWidth, AfaxEditor::baseHeight);
            effects += t.chain[0]->getStack().size();
        }
        juce::AudioBuffer<float> buf (2, frameSamples);
        for (int f = -barFrames; f < kitBars * barFrames; ++f)
        {
            const float bars = (float) f / (float) barFrames;
            const int alone = f >= kitIntro * barFrames && f < kitAll * barFrames ? f / barFrames - kitIntro : -1; // the track that plays by itself
            song.beats = 4.0 * f / barFrames;
            for (int i = 0; i < kitTracks; ++i)
            {
                auto& t = tracks[(size_t) i];
                auto& stack = t.chain[0]->getStack();
                readFrame (t.in, (f + barFrames) * frameSamples + latencyOf (t.chain), buf);
                playFrame (t.scene, t.chain, f, {}, buf);
                // By itself a track shows all its effects within its bar; in the kit the windows turn a page every bar.
                stack.select (alone == i ? (int) ((bars - std::floor (bars)) * (float) stack.size()) : (std::max (0, f) / barFrames) % stack.size());
                t.window().getChainBar().refresh();
                t.window().getView().setClock ((double) (f + barFrames) / fps);
                t.window().getView().pollNow();
                if (f % 3 != 2)
                    t.chain[0]->serviceEffects();
            }
            if (f < 0 || (mode == Mode::stills && f % 30 != 20))
                continue;

            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            const bool isOn = take.on[(size_t) f] != 0;
            if (alone >= 0)
            {
                drawTop (g, page, "Stacks");
                drawKitTrack (g, page, tracks, alone, isOn);
            }
            else
            {
                drawTop (g, page, juce::String ("Stacks: NiilBongo's ") + kitName + " kit, " + juce::String (effects) + " effects on eight tracks");
                drawOnOff (g, page, { videoW - margin - 560, 16, 560, 54 }, isOn, isOn ? "All eight stacks" : "The dry kit");
                constexpr int columns = kitTracks / 2, gap = 12, w = (laneWidth - (columns - 1) * gap) / columns, h = (EditorView::baseHeight * 6 / 5 - gap) / 2;
                for (int i = 0; i < kitTracks; ++i)
                {
                    juce::Rectangle<int> area (margin + (i % columns) * (w + gap), top + (i / columns) * (h + gap), w, h);
                    auto caption = area.removeFromTop (36);
                    g.setColour (isOn ? page.ink : page.line);
                    g.fillRect (caption);
                    text (g, juce::String (i + 1) + "  " + tracks[(size_t) i].name, caption.reduced (10, 0), type::semibold (25.0f), isOn ? page.ground : page.ink);
                    const float scale = (float) w / (float) AfaxEditor::baseWidth;
                    g.drawImageAt (tracks[(size_t) i].editor->createComponentSnapshot ({ 0, 0, AfaxEditor::baseWidth, juce::roundToInt ((float) area.getHeight() / scale) }, true, scale), area.getX(), area.getY());
                }
            }
            drawLaneHeading (g, page, SoundPicture::Kind::spectrum);
            picture.draw (g, margin, laneY, f * frameSamples);
            if (mode == Mode::film)
                writeFrame (frame);
            if (mode == Mode::stills)
                saveStill (frame.rescaled (videoW / 2, videoH / 2), juce::String (kitNumber()) + "_kit_" + juce::String (f / 30).paddedLeft ('0', 2));
            else if (f == (kitIntro + 1) * barFrames + barFrames * 3 / 4 || f == (kitAll + 1) * barFrames)
                saveStill (frame, juce::String (kitNumber()) + "_kit_" + juce::String (f / barFrames));
        }
        for (auto& t : tracks)
            t.chain[0]->setPlayHead (nullptr);
    }

    /** One track's window, and beside it all eight tracks with the signs of their effects. */
    static void drawKitTrack (juce::Graphics& g, const Page& page, const std::vector<KitTrack>& tracks, int which, bool isOn)
    {
        const auto beside = drawWholeWindow (g, *tracks[(size_t) which].editor);
        const int x = beside.getX(), w = beside.getWidth(), bottom = beside.getBottom();
        int y = top;
        text (g, "Eight tracks, eight stacks", { x, y - 6, w, 64 }, type::semibold (52.0f), page.ink);
        y += 70;
        text (g, juce::String ("NiilBongo's ") + kitName + " kit. First dry, then through its stack", { x, y, w, 38 }, type::regular (28.0f), page.ink);
        y += 38 + 22;
        const int h = (bottom - 68 - 24 - y) / kitTracks;
        for (int i = 0; i < kitTracks; ++i, y += h)
        {
            const auto& t = tracks[(size_t) i];
            const bool here = i == which;
            juce::Rectangle<int> row (x, y, w, h - 6);
            g.setColour (here ? page.ink : page.line);
            if (here && isOn) g.fillRect (row); else g.drawRect (row, here ? 4 : 2);
            const auto ground = here && isOn ? page.ink : page.ground, ink = here && isOn ? page.ground : here ? page.ink : page.quiet;
            row.reduce (16, 0);
            text (g, juce::String (i + 1), row.removeFromLeft (34), type::semibold (30.0f), ink);
            const auto units = t.chain[0]->getStack().getLayout();
            auto signs = row.removeFromRight ((int) units.size() * 52);
            for (auto& u : units)
                drawPictogram (g, signs.removeFromLeft (52).withSizeKeepingCentre (38, 38).toFloat(), u->getSelectedEffect(), ink, ink, ground);
            text (g, t.name, row, type::semibold (32.0f), ink);
        }
        drawOnOff (g, page, { x, bottom - 68, w, 68 }, isOn, isOn ? "With its stack" : "The untouched sound");
    }

    /** A window with its chain, as tall as the window of any other scene. Returns the space beside it. */
    static juce::Rectangle<int> drawWholeWindow (juce::Graphics& g, juce::AudioProcessorEditor& editor)
    {
        constexpr int height = EditorView::baseHeight * 6 / 5;
        const float scale = (float) height / (float) AfaxEditor::baseHeight;
        g.drawImageAt (editor.createComponentSnapshot (editor.getLocalBounds(), true, scale), margin, top);
        const int x = margin + (int) (AfaxEditor::baseWidth * scale) + 44;
        return { x, top, videoW - margin - x, height };
    }

    struct Player
    {
        const Scene* scene;
        juce::String track;
        Chain chain;
        std::unique_ptr<juce::AudioProcessorEditor> editor {};
        Moment now {};
        int since = -1000; // the frame where it came on
    };

    /** Every instrument, five in a row, in the order they come on. */
    void shootFinale (std::vector<Player>& players, int f)
    {
        for (auto& p : players)
        {
            if (p.now.on && p.since < 0)
                p.since = f;
            if (auto* view = viewOf (*p.editor))
            {
                view->setClock ((double) (f + barFrames) / fps);
                view->pollNow();
            }
        }
        if (f < 0 || (mode == Mode::stills && f % 30 != 20))
            return;
        std::vector<Player*> order;
        for (auto& p : players)
            order.push_back (&p);
        std::sort (order.begin(), order.end(), [] (auto* a, auto* b) { return a->scene->off[0].second < b->scene->off[0].second; });

        juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
        juce::Graphics g (frame);
        const Page page (EffectId::loyly);
        const float card = juce::jlimit (0.0f, 1.0f, (float) (f - songBars * barFrames - barFrames / 4) / ((float) barFrames * 0.5f));
        if (card < 1.0f)
        {
            drawTop (g, page, "One song, all " + juce::String (numEffects));
            constexpr int columns = 5, rows = (numEffects + columns - 1) / columns, gap = 12, w = (laneWidth - (columns - 1) * gap) / columns, h = (videoH - top - margin - (rows - 1) * gap) / rows;
            for (int i = 0; i < (int) order.size(); ++i)
                drawTile (g, { margin + (i % columns) * (w + gap), top + (i / columns) * (h + gap), w, h }, *order[(size_t) i], f);
            // How many are on, where the last row ends.
            const auto on = std::count_if (players.begin(), players.end(), [] (auto& p) { return p.now.on; });
            auto rest = juce::Rectangle<int> (margin, top + (rows - 1) * (h + gap), laneWidth, h).withTrimmedLeft ((int) (order.size() - 1) % columns * (w + gap) + w + 48);
            const auto count = [] (int n) { return n == 0 ? juce::String ("The raw mix") : juce::String (n) + " of " + juce::String (numEffects) + " on"; };
            const float widest = std::max (type::width (type::semibold (100.0f), count (0)), type::width (type::semibold (100.0f), count (numEffects)));
            const float size = std::min (120.0f, 100.0f * (float) (rest.getWidth() - 12) / widest);
            text (g, count ((int) on), rest.withSizeKeepingCentre (rest.getWidth(), 130), type::semibold (size), page.ink);
        }
        if (card > 0.0f)
            drawEndCard (g, card);
        if (mode == Mode::film)
            writeFrame (frame);
        if (mode == Mode::stills)
            saveStill (frame.rescaled (videoW / 2, videoH / 2), juce::String (kitNumber() + 1) + "_finale_" + juce::String (f / 30).paddedLeft ('0', 2));
        else if (f == 5 * barFrames || f == 12 * barFrames || f == (songBars + 2) * barFrames)
            saveStill (frame, juce::String (kitNumber() + 1) + "_finale_" + juce::String (f / barFrames));
    }

    static void drawTile (juce::Graphics& g, juce::Rectangle<int> area, const Player& p, int f)
    {
        const auto& info = getEffectInfo (p.scene->fx.effect);
        const Inks inks (info.palette, ! p.now.on);
        auto r = area;
        auto caption = r.removeFromTop (36);
        g.setColour (inks.header);
        g.fillRect (caption);
        caption.reduce (8, 0);
        drawPictogram (g, caption.removeFromLeft (28).withSizeKeepingCentre (28, 28).toFloat(), info.id, inks.headerInk, inks.headerInk, inks.header);
        caption.removeFromLeft (10);
        text (g, p.track, caption, type::regular (22.0f), inks.headerInk, juce::Justification::centredRight);
        text (g, juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()), caption, type::semibold (26.0f), inks.headerInk);
        // Of the window, the part with the instrument and the controls.
        const float scale = (float) r.getWidth() / (float) EditorView::baseWidth;
        const juce::Rectangle<int> middle (0, 96, EditorView::baseWidth, juce::roundToInt ((float) r.getHeight() / scale));
        g.drawImageAt (viewOf (*p.editor)->createComponentSnapshot (middle, true, scale), r.getX(), r.getY());
        if (p.since >= 0 && f - p.since < barFrames / 2)
        {
            g.setColour (inks.headerInk);
            g.drawRect (area, 4);
        }
    }

    //==========================================================================
    // Files
public:
    /** The reel's sound, and the same reel without any effect, moment for moment. */
    void writeAudio() const
    {
        float peak = 1.0e-6f;
        for (const auto* ch : { &reel.l, &reel.r })
            for (float v : *ch)
                peak = std::max (peak, std::abs (v));
        const float gain = juce::Decibels::decibelsToGain (-1.0f) / peak; // one gain for all of it: nothing limits the reel but Kuri-Kalle
        writeWav ("afax-demo-reel.wav", reel, gain);
        writeWav ("untouched.wav", untouched, gain);
    }

    /** 24-bit PCM, written by hand (the plugin target doesn't link the audio-format readers). */
    void writeWav (const juce::String& name, const Stereo& s, float gain) const
    {
        const auto file = outDir.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream os (file);
        const auto frames = (juce::uint32) s.size();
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
        std::vector<char> bytes;
        bytes.reserve (dataBytes);
        for (juce::uint32 i = 0; i < frames; ++i)
            for (const auto* ch : { &s.l, &s.r })
            {
                const auto v = (int) std::lround (juce::jlimit (-1.0f, 1.0f, (*ch)[i] * gain) * 8388607.0f);
                bytes.push_back ((char) (v & 0xff));
                bytes.push_back ((char) ((v >> 8) & 0xff));
                bytes.push_back ((char) ((v >> 16) & 0xff));
            }
        os.write (bytes.data(), bytes.size());
    }

    /** Clip and section timings for the website (timings.json, chapters.vtt), YouTube-style
        chapters (timings.txt), the chapters muxed into the MP4 (chapters.ffmeta), and the
        cue sheet that rebuilds the reel in a DAW (cue-sheet.md). */
    void writeTimings() const
    {
        auto secs = [] (int frame) { return (double) frame / fps; };
        auto num = [&] (int frame) { return juce::String (secs (frame), 2); };
        auto clock = [&] (int frame, bool millis)
        {
            const double t = secs (frame);
            const int whole = (int) t, m = whole / 60, s = whole % 60, ms = (int) std::lround ((t - whole) * 1000.0) % 1000;
            auto two = [] (int v) { return juce::String (v).paddedLeft ('0', 2); };
            return millis ? "00:" + two (m) + ":" + two (s) + "." + juce::String (ms).paddedLeft ('0', 3) : juce::String (m) + ":" + two (s);
        };
        auto esc = [] (juce::String s) { return s.replace ("\\", "\\\\").replace ("\"", "\\\""); };

        struct Clip { juce::String section, title, effect, preset, effect2, preset2; int start, wetStart, end; };
        std::vector<Clip> clips;
        for (auto& l : logs)
        {
            if (l.scene->stack.isNotEmpty())
                clips.push_back ({ l.scene->section, l.scene->title, juce::String ((int) stackOf (*l.scene).steps.size()) + " effects in a stack", l.scene->stack, {}, {}, l.start, l.wetStart, l.end });
            else
                clips.push_back ({ l.scene->section, l.scene->title, effectFull (l.scene->fx.effect), presetShort (l.scene->fx.preset), {}, {}, l.start, l.wetStart, l.end });
            if (l.scene->second)
            {
                clips.back().effect2 = effectFull (l.scene->second->effect);
                clips.back().preset2 = presetShort (l.scene->second->preset);
            }
        }
        if (kit.end > 0)
            clips.push_back ({ "Stacks", "Eight tracks, eight stacks", "a stack on every track", juce::String ("NiilBongo ") + kitName + " 1 to 8", {}, {}, kit.start, kit.wet, kit.end });
        if (finale.end > 0)
        {
            const juce::String all = "all " + juce::String (numEffects);
            clips.push_back ({ "One song, " + all, "The raw mix, then two or three more plugins in every bar", {}, {}, {}, {}, finale.start, finale.wet, finale.card });
            clips.push_back ({ "Outro", "A" + all.substring (1) + " effects, download", {}, {}, {}, {}, finale.card, finale.card, finale.end });
        }
        struct Section { juce::String name; int start, end; };
        std::vector<Section> sections;
        for (auto& c : clips)
        {
            if (sections.empty() || sections.back().name != c.section)
                sections.push_back ({ c.section, c.start, c.end });
            sections.back().end = c.end;
        }

        const auto title = afaxName + " demo reel";
        juce::String json = "{\n  \"title\": \"" + title + "\",\n  \"duration\": " + num (framesWritten) + ",\n  \"bpm\": 120,\n"
                            "  \"note\": \"Times are in seconds. wetStart marks the effect switching on; before it, a clip plays its source untouched. While an effect is on, it is as loud as the untouched source, within 1 LU, except the limiter, which gets louder on purpose.\",\n"
                            "  \"sections\": [\n";
        for (size_t i = 0; i < sections.size(); ++i)
            json << "    { \"name\": \"" << sections[i].name << "\", \"start\": " << num (sections[i].start) << ", \"end\": " << num (sections[i].end) << " }"
                 << (i + 1 < sections.size() ? "," : "") << "\n";
        json << "  ],\n  \"clips\": [\n";
        juce::String vtt = "WEBVTT\n\n", meta = ";FFMETADATA1\ntitle=" + title + "\n";
        for (size_t i = 0; i < clips.size(); ++i)
        {
            const auto& c = clips[i];
            json << "    { \"section\": \"" << c.section << "\", \"title\": \"" << esc (c.title) << "\"";
            for (auto& [key, value] : { std::pair { "effect", c.effect }, { "preset", c.preset }, { "effect2", c.effect2 }, { "preset2", c.preset2 } })
                if (value.isNotEmpty())
                    json << ", \"" << key << "\": \"" << esc (value) << "\"";
            json << ", \"start\": " << num (c.start) << ", \"wetStart\": " << num (c.wetStart) << ", \"end\": " << num (c.end) << " }" << (i + 1 < clips.size() ? "," : "") << "\n";
            vtt << (int) i + 1 << "\n" << clock (c.start, true) << " --> " << clock (c.end, true) << "\n" << c.section << ": " << c.title;
            if (c.effect.isNotEmpty())
                vtt << " \xe2\x80\x93 " << c.effect;
            if (c.effect2.isNotEmpty())
                vtt << " into " << c.effect2;
            vtt << "\n\n";
        }
        json << "  ],\n  \"credits\": [\n";
        for (const auto& c : credits)
            json << "    { \"heard\": \"" << c.heard << "\", \"work\": \"" << c.work << "\", \"by\": \"" << c.people << "\", \"source\": \"" << c.source << "\", \"licence\": \"" << creditLicence
                 << "\", \"licenceUrl\": \"" << creditLicenceUrl << "\", \"changes\": \"" << c.changes << "\" }" << (&c != std::end (credits) - 1 ? "," : "") << "\n";
        json << "  ]\n}\n";
        for (auto& s : sections)
            meta << "[CHAPTER]\nTIMEBASE=1/1000\nSTART=" << juce::roundToInt (secs (s.start) * 1000.0) << "\nEND="
                 << juce::roundToInt (secs (s.end) * 1000.0) << "\ntitle=" << s.name << "\n";

        // YouTube wants the first chapter at 0:00 and none shorter than 10 s: shorter sections join the next one.
        juce::String txt;
        for (size_t i = 0; i < sections.size(); ++i)
        {
            const auto [name, start, end] = sections[i];
            juce::String heading = name;
            while (i + 1 < sections.size() && (sections[i].end - start < 10 * fps || sections[i + 1].end - sections[i + 1].start < 10 * fps))
                heading << ", " << sections[++i].name.toLowerCase();
            txt << clock (start, false) << " " << heading << "\n";
        }

        outDir.getChildFile ("timings.json").replaceWithText (json, false, false, "\n");
        outDir.getChildFile ("chapters.vtt").replaceWithText (vtt, false, false, "\n");
        outDir.getChildFile ("timings.txt").replaceWithText (txt, false, false, "\n");
        outDir.getChildFile ("chapters.ffmeta").replaceWithText (meta, false, false, "\n");

        juce::String md;
        md << "# " << title << ": cue sheet\n\n120 BPM, 4/4, one bar = 2 seconds. Each source is played at " << juce::String (sourceLufs, 0)
           << " LUFS. While an effect is on, its Output rides along so that the result stays as loud as the untouched source, within 1 LU; the range it moved in is listed. "
              "Every control of the effect that differs from its default is listed as it stood at the end of the clip, so loading the clip's preset file from presets/ "
              "(or setting these values) reproduces that moment. Moves count bars from where the effect comes on. Sources are the loops in the loops folder.\n\n";
        md << "| Time | Bars | Section | Clip | Source | Effect | Settings | Output | On against off |\n| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (auto& l : logs)
        {
            const auto& s = *l.scene;
            juce::String settings = l.settings[0], effect = effectFull (s.fx.effect);
            if (s.fx.preset.isNotEmpty())
                settings = "Preset " + s.fx.preset + ". " + settings;
            if (s.second)
            {
                settings << "<br>**Then plugin 2:** " << (s.second->preset.isNotEmpty() ? "Preset " + s.second->preset + ". " : juce::String()) << l.settings[1];
                effect << " into " << effectFull (s.second->effect);
            }
            if (s.stack.isNotEmpty())
                effect = "Stack: " + s.stack;
            for (size_t i = 0; i < s.comesOn.size(); ++i)
                settings << (i == 0 ? "<br>**Switched on** at " : ", ") << juce::String (s.comesOn[i], 0) << (i + 1 == s.comesOn.size() ? " bars" : "");
            settings << l.moves;
            for (auto& [word, stretches] : { std::pair { "Off again", &s.off }, { "Delta on", &s.delta } })
                for (auto& [from, to] : *stretches)
                    settings << "<br>**" << word << "** from " << juce::String (from, 2) << " to " << juce::String (to, 2) << " bars";
            if (l.fact.isNotEmpty())
                settings << "<br>**Measured:** " << l.fact;
            const auto bars = juce::String (s.dryBars) + " without, " + juce::String (s.wetBars) + " with" + (s.tailBars ? ", " + juce::String (s.tailBars) + " of tail" : juce::String());
            md << "| " << clock (l.start, false) << " | " << bars << " | " << s.section << " | " << s.title << " | " << s.source << " | " << effect << " | " << settings << " | "
               << (s.getsLouder ? juce::String ("moves, see settings") : juce::String (l.output.getStart(), 1) + " to " + juce::String (l.output.getEnd(), 1) + " dB") << " | "
               << (s.getsLouder ? juce::String ("louder on purpose") : juce::String (l.levelGap, 1) + " LU") << " |\n";
        }
        if (kit.end > 0)
            md << "| " << clock (kit.start, false) << " | " << kitIntro << " dry, 8 with one track each, half dry and half through its stack, 6 with all: two on, then off and on twice | Stacks | Eight tracks, eight stacks | NiilBongo's "
               << kitName << " kit | Stacks: Drums: NiilBongo " << kitName << " 1 to 8 | " << kit.settings.joinIntoString ("<br>") << " | one level for the whole kit, one for each track alone | " << juce::String (kit.levelGap, 1) << " LU |\n";
        if (finale.end > 0)
            md << "| " << clock (finale.start, false) << " | 1 raw, 9 with two or three more plugins in each, 4 with all | One song, all " << numEffects << " | The raw mix, then two or three more plugins in every bar | drums, bass, vocal chops, vocal, synth, keys | all " << numEffects << " | "
               << finale.settings.joinIntoString ("<br>") << " | each matched by itself | " << juce::String (finale.levelGap, 1) << " LU |\n";
        md << "\n## Credits\n\n";
        for (const auto& c : credits)
            md << "- The " << c.heard << ": [" << c.work << "](" << c.source << ") by " << c.people << ", [" << creditLicence << "](" << creditLicenceUrl << "), " << c.changes << ".\n";
        outDir.getChildFile ("cue-sheet.md").replaceWithText (md, false, false, "\n");
    }

private:
    /** The effects of a stack, in order, each with its controls. */
    static juce::String describeStack (AfaxProcessor& p, const Scene& s)
    {
        juce::StringArray parts;
        const auto units = p.getStack().getLayout();
        for (size_t i = 0; i < units.size(); ++i)
            parts.add ("**" + effectFull (units[i]->getSelectedEffect()) + "** " + juce::String::fromUTF8 (stackOf (s).steps[i].preset) + ". "
                       + describe (*units[i], units[i]->getSelectedEffect()));
        return parts.joinIntoString ("<br>");
    }

    /** Every control of the effect that differs from its default, and the shared ones in use. */
    static juce::String describe (AfaxProcessor& p, EffectId id)
    {
        const auto prefix = effectKey (id) + ".";
        const auto& info = getEffectInfo (id);
        const auto namePrefix = juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size()) + " ";
        juce::StringArray parts;
        for (auto* param : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                if (r->getParameterID().startsWith (prefix) && std::abs (r->getValue() - r->getDefaultValue()) > 1.0e-4f)
                {
                    auto name = r->getName (64);
                    if (name.startsWith (namePrefix))
                        name = name.substring (namePrefix.length());
                    parts.add (name + " " + r->getCurrentValueAsText());
                }
        auto add = [&] (const char* shared) { auto* r = p.getState().getParameter (shared); parts.add (r->getName (64) + " " + r->getCurrentValueAsText()); };
        auto isOn = [&] (const char* shared) { return p.getState().getParameter (shared)->getValue() > 0.5f; };
        add (ParamIDs::mix);
        add (ParamIDs::amount);
        if (isOn (ParamIDs::motion))
            for (const auto* shared : { ParamIDs::motionTarget, ParamIDs::motionSource, ParamIDs::motionDepth, ParamIDs::motionNote, ParamIDs::motionShape, ParamIDs::motionSpeed })
                add (shared);
        if (isOn (ParamIDs::focus))
            for (const auto* shared : { ParamIDs::focus, ParamIDs::focusLow, ParamIDs::focusHigh })
                add (shared);
        return parts.joinIntoString (", ");
    }

    /** Saves each scene's settings as a user preset file, so it loads in any DAW. */
    void savePresetFiles (Chain& chain, const Scene& scene, int number) const
    {
        if (scene.stack.isNotEmpty())
        {
            auto& stack = chain[0]->getStack();
            stack.setUserFolder (outDir.getChildFile ("presets").getChildFile ("Stacks"));
            stack.saveFile (juce::String (number).paddedLeft ('0', 2) + " " + scene.title + " (" + presetShort (scene.stack) + ")");
            return;
        }
        for (size_t i = 0; i < chain.size(); ++i)
        {
            const auto& s = i == 0 ? scene.fx : *scene.second;
            auto& pm = chain[i]->getPresets();
            pm.setUserRoot (outDir.getChildFile ("presets"));
            pm.saveUser (s.effect, juce::String (number).paddedLeft ('0', 2) + " " + scene.title + (chain.size() > 1 ? " " + juce::String ((int) i + 1) : juce::String())
                                       + (s.preset.isNotEmpty() ? " (" + presetShort (s.preset) + ")" : juce::String()));
        }
    }

    juce::File outDir;
    Mode mode;
    std::set<int> only;
    std::map<juce::String, Stereo> loops;
    Stereo hook, beatLoop, club, melody, rawMix, badMix, thinLoop, lowEnd, hallKit, ampedRiff, pianoInHall, guitarInHall;
    static constexpr int fogBars = 9; // of guitarInHall: two bars, four more, and three where only the hall rings
    FILE* video = nullptr;
    int framesWritten = 0;
    std::vector<Log> logs;
    struct
    {
        int start = 0, wet = 0, card = 0, end = 0;
        double levelGap = 0.0;
        juce::StringArray settings;
    } finale;
    struct
    {
        int start = 0, wet = 0, end = 0;
        double levelGap = 0.0;
        juce::StringArray settings;
    } kit;
    Stereo reel, untouched;
};
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    juce::File outDir = cwd.getChildFile ("demo-reel"), loopDir;
    auto mode = Reel::Mode::film;
    std::set<int> only;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--audio-only")
            mode = Reel::Mode::audioOnly;
        else if (a == "--stills")
            mode = Reel::Mode::stills;
        else if (a == "--only" && i + 1 < argc)
            for (auto& n : juce::StringArray::fromTokens (argv[++i], ",", {}))
                only.insert (n.getIntValue());
        else if (a == "--loops" && i + 1 < argc)
            loopDir = cwd.getChildFile (argv[++i]);
        else
            outDir = cwd.getChildFile (a);
    }
    if (loopDir == juce::File())
    {
        std::fprintf (stderr, "usage: afax_demo_reel <output-dir> --loops <folder> [--audio-only | --stills] [--only 3,7]\n");
        return 2;
    }
    outDir.createDirectory();
    for (auto* folder : { "presets", "stills" })
        outDir.getChildFile (folder).deleteRecursively();

    Reel reel (outDir, loopDir, mode, only);
    if (! reel.missing.isEmpty())
    {
        std::fprintf (stderr, "missing or too short loops:\n  %s\n", reel.missing.joinIntoString ("\n  ").toRawUTF8());
        return 1;
    }
    if (! reel.openVideo())
    {
        std::fprintf (stderr, "could not start ffmpeg\n");
        return 1;
    }
    reel.writeScript();
    reel.renderScenes();
    reel.closeVideo();
    reel.writeAudio();
    reel.writeTimings();

    const auto a = outDir.getChildFile ("afax-demo-reel.wav").getFullPathName();
    const auto mp3 = outDir.getChildFile ("afax-demo-reel-audio.mp3").getFullPathName();
    int rc = std::system (("ffmpeg -loglevel error -y -i \"" + a + "\" -codec:a libmp3lame -b:a 192k \"" + mp3 + "\"").toRawUTF8());
    if (mode == Reel::Mode::film)
    {
        const auto v = outDir.getChildFile ("video-only.mp4").getFullPathName();
        const auto o = outDir.getChildFile ("afax-demo-reel.mp4").getFullPathName();
        const auto meta = outDir.getChildFile ("chapters.ffmeta").getFullPathName();
        const auto cmd = "ffmpeg -loglevel error -y -i \"" + v + "\" -i \"" + a + "\" -i \"" + meta
                         + "\" -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c:v copy -c:a aac -b:a 256k -movflags +faststart -shortest \""
                         + o + "\"";
        rc |= std::system (cmd.toRawUTF8());
        if (rc == 0)
            outDir.getChildFile ("video-only.mp4").deleteFile();
        std::printf ("%s\n", o.toRawUTF8());
    }
    outDir.getChildFile ("chapters.ffmeta").deleteFile();
    std::printf ("%s\n", mp3.toRawUTF8());
    return rc == 0 ? 0 : 1;
}
