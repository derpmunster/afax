// Renders the ÄfÄX demo reel: a three-minute trailer at 120 BPM, cut on bar lines, that
// plays real source loops through the real plugin code while the editor is filmed at 30 fps.
// The script (hook, core idea, five sources, ethereal space, three tricks, before/after, outro)
// follows the reel plan of 2026-12-21; since v0.7.0 it shows Amount, Motion and the new sounds. Every reel shows long, ethereal reverb, also with delay,
// and lets it ring out after the music stops (Eetu, 2026-12-22). Every clip after the hook plays one bar dry first, and the wet
// part is level-matched to the dry source within 1 LU (ITU-R BS.1770, K-weighted).
//
// Usage: afax_demo_reel <output-dir> --loops <folder> [--audio-only]
//   <folder> holds drums.wav, vocal.wav, vocalchop.wav, pad.wav, keys.wav, bass.wav and
//   fullmix.wav at 120 BPM in A minor, cut on bar lines (any rate or format ffmpeg reads).
//   tools/reel/make_standin_loops.py writes stand-ins until real recordings replace them.
//   Writes afax-demo-reel.mp4 (with chapters), afax-demo-reel.wav, afax-demo-reel-audio.mp3,
//   timings.json, chapters.vtt, timings.txt, cue-sheet.md, a presets/ folder with one
//   .afaxpreset file per clip, and a few stills. Needs ffmpeg on the PATH.
//   --audio-only skips the pictures (about 15 seconds instead of several minutes).
#include "Movement.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "dsp/DspCore.h"
#include "ui/Pictograms.h"
#include "ui/Type.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>

namespace
{
using namespace afax;

constexpr double sr = 48000.0;
constexpr int fps = 30;
constexpr int frameSamples = (int) sr / fps;   // 1600
constexpr double bpm = 120.0;
constexpr double beat = 60.0 / bpm;            // 0.5 s
constexpr double bar = 4.0 * beat;             // 2 s = 60 frames
constexpr int barFrames = (int) (bar * fps);
constexpr int barSamples = barFrames * frameSamples;
constexpr int videoW = 1920, videoH = 1080;
constexpr float editorScale = 1.25f;
constexpr double sourceLufs = -18.0;           // every source is played at this loudness

const juce::String afaxName = juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X");
const juce::String siteUrl = "eetusalin.fi/projects/afax/";

//==============================================================================
struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n = 0) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    int size() const { return (int) l.size(); }
};

/** Reads any audio file ffmpeg understands as 48 kHz stereo float. */
Stereo loadAudio (const juce::File& f)
{
    const auto cmd = "ffmpeg -loglevel error -i \"" + f.getFullPathName() + "\" -f f32le -ac 2 -ar 48000 -";
    FILE* pipe = popen (cmd.toRawUTF8(), "r");
    Stereo s;
    if (pipe == nullptr)
        return s;
    float frame[2];
    while (std::fread (frame, sizeof (float), 2, pipe) == 2)
    {
        s.l.push_back (frame[0]);
        s.r.push_back (frame[1]);
    }
    pclose (pipe);
    return s;
}

Stereo mix (std::initializer_list<std::pair<const Stereo*, float>> parts)
{
    int n = 0;
    for (auto& [s, g] : parts)
        n = std::max (n, s->size());
    Stereo out (n);
    for (auto& [s, g] : parts)
        for (int i = 0; i < n; ++i) // shorter loops repeat
        {
            out.l[(size_t) i] += g * s->l[(size_t) (i % s->size())];
            out.r[(size_t) i] += g * s->r[(size_t) (i % s->size())];
        }
    return out;
}

/** Integrated loudness without gating (BS.1770 K-weighting at 48 kHz), in LUFS. */
double loudness (const float* l, const float* r, int n)
{
    if (n <= 0)
        return -100.0;
    double sum = 0.0;
    for (const float* ch : { l, r })
    {
        // Stage 1: high shelf. Stage 2: RLB high-pass. Coefficients for 48 kHz from the standard.
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const double x = ch[i];
            const double y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2
                             + 1.69065929318241 * y1 - 0.73248077421585 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            const double z = y - 2.0 * u1 + u2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
            u2 = u1; u1 = y; z2 = z1; z1 = z;
            sum += z * z;
        }
    }
    return -0.691 + 10.0 * std::log10 (std::max (1.0e-12, sum / n));
}

//==============================================================================
/** The reel's song position, so that whatever follows the song lands on its bars. Every clip
    starts on bar 9, which begins a new group for every pattern (they last up to four bars). */
struct Song : juce::AudioPlayHead
{
    int clipSample = 0; // < 0 = pre-roll
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeSignature (TimeSignature { 4, 4 });
        info.setPpqPosition (32.0 + (double) clipSample / (beat * sr));
        info.setIsPlaying (true);
        return info;
    }
};

struct Move
{
    juce::String param;                         // name inside the effect, e.g. "bits", or one of the shared ones, e.g. "amount"
    std::vector<std::pair<float, float>> keys;  // (position 0..1 through the wet bars, plain value)
};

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
            return juce::jmap (t, norm (k[i - 1].second), norm (k[i].second));
        }
    return norm (k.back().second);
}

/** One effect setting: a factory preset and/or plain values (by parameter name inside the effect). */
struct Setting
{
    EffectId effect;
    juce::String preset;                                    // factory preset name, may be empty
    std::vector<std::pair<juce::String, float>> values {};  // applied after the preset; Amount and Motion by their own names
    float mix = -1.0f;                                      // global Mix, -1 = what the preset says
};

struct Clip
{
    juce::String section, title, label;  // label: the lower-third line, e.g. "VOCAL"
    juce::String source;                 // name of the source loop (for the cue sheet)
    std::function<const Stereo& ()> audio;
    Setting fx;
    std::optional<Setting> second;       // stacked second instance
    int dryBars = 1, wetBars = 2, dropBars = 0; // drop: bars played bypassed after the wet part
    int secondFrom = 1;                  // wet bars before the picture changes to the second instance
    int tailBars = 0;                    // bars after the wet part where the source is silent and the effect rings out
    std::vector<Move> moves;
    double deltaFrom = -1.0, deltaTo = -1.0;     // seconds into the wet part with Delta on
    juce::StringArray notes;                     // controls shown on screen
};

//==============================================================================
class Reel
{
public:
    Reel (const juce::File& outDirIn, const juce::File& loopDir, bool audioOnlyIn)
        : outDir (outDirIn), audioOnly (audioOnlyIn)
    {
        for (auto name : { "drums", "vocal", "vocalchop", "pad", "keys", "bass", "fullmix" })
        {
            const auto f = loopDir.getChildFile (juce::String (name) + ".wav");
            loops[name] = f.existsAsFile() ? loadAudio (f) : Stereo();
            if (loops[name].size() < barSamples)
                missing.add (f.getFullPathName());
        }
        beatLoop = mix ({ { &loops["drums"], 1.0f }, { &loops["keys"], 0.55f }, { &loops["vocalchop"], 0.5f } });
        hookLoop = mix ({ { &loops["drums"], 1.0f }, { &loops["vocalchop"], 0.8f } });
    }

    juce::StringArray missing;

    bool openVideo()
    {
        if (audioOnly)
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

    //==========================================================================
    std::vector<Clip> script()
    {
        using E = EffectId;
        auto src = [this] (const char* name) { return [this, name] () -> const Stereo& { return loops[name]; }; };
        auto beatSrc = [this] () -> const Stereo& { return beatLoop; };
        std::vector<Clip> c;

        auto target = [] (const char* control) { return (float) Movement::targetFor (control); };
        // A control that jumps from one value to the next instead of gliding there.
        auto jumps = [] (std::vector<std::pair<float, float>> at)
        {
            std::vector<std::pair<float, float>> keys;
            for (auto& [when, value] : at)
            {
                if (! keys.empty())
                    keys.push_back ({ when - 0.0001f, keys.back().second });
                keys.push_back ({ when, value });
            }
            return keys;
        };

        { Clip k; k.section = "Hook"; k.title = "Cut up on the beat"; k.label = "HOOK"; k.source = "drums + vocal chop";
          k.audio = [this] () -> const Stereo& { return hookLoop; };
          k.fx = { E::bittikrassari, {}, { { "bits", 16.0f }, { "rate", 48000.0f }, { "beatwhen", 3.0f }, { "beatslice", 3.0f } }, 100.0f };
          k.dryBars = 0; k.wetBars = 4;
          k.moves = { { "beat", jumps ({ { 0.0f, 1.0f }, { 0.25f, 3.0f }, { 0.5f, 4.0f }, { 0.75f, 2.0f } }) },
                      { "beatwhen", jumps ({ { 0.0f, 3.0f }, { 0.5f, 0.0f }, { 0.75f, 3.0f } }) },
                      { "gatepattern", { { 0.0f, 3.0f } } } };
          k.notes = { "Beat Glitch: Stutter, Reverse, Gate,", "then Tape Stop into the next part", "In time with the song, every time" };
          c.push_back (k); }

        auto amount = [&] (const char* title, const char* label, float from, float to, juce::StringArray notes, int dry)
        {
            Clip k; k.section = "Core idea"; k.title = title; k.label = label; k.source = "beat: drums + keys + vocal chop";
            k.audio = beatSrc; k.fx = { E::loyly, "Start Here: Mix, Barely Working", { { "amount", from } } };
            k.dryBars = dry; k.wetBars = 3; k.notes = notes;
            k.moves = { { "amount", { { 0.0f, from }, { 0.1f, to } } } }; // the knob turns to its new place in half a second
            c.push_back (k);
        };
        amount ("One knob: Amount", "1  SUBTLE", 25.0f, 25.0f, { "Amount 25%", "Preset: Mix, Barely Working", "One knob turns the whole preset", "Your settings stay as they are" }, 1);
        amount ("As designed", "2  AMOUNT 100%", 25.0f, 100.0f, { "Amount 100%: the preset itself", "Worn 85%, Wobble 40%", "Tape, Warmth 60%" }, 0);
        amount ("Extreme", "3  AMOUNT 150%", 100.0f, 150.0f, { "Amount 150%", "The same preset, past its limits", "Works on all 1,357 presets" }, 0);

        auto source = [&] (const char* title, const char* label, const char* srcName, std::function<const Stereo& ()> a, Setting s, juce::StringArray notes)
        {
            Clip k; k.section = "Sources"; k.title = title; k.label = label; k.source = srcName; k.audio = a; k.fx = s; k.wetBars = 3; k.notes = notes;
            c.push_back (k);
        };
        source ("Fatter on every hit", "DRUMS", "drum loop", src ("drums"), { E::nakkimuki, "Drums: Fatter on Every Hit" },
                { "Preset: Fatter on Every Hit", "Motion moves Fat with the drums", "The bead on the knob shows it" });
        source ("Sung twice", "VOCAL", "dry vocal phrase", src ("vocal"), { E::chorus, "Start Here: Vocal, Sung Twice" },
                { "Preset: Vocal, Sung Twice", "Style Double: a second take", "The original stays in the middle" });
        source ("Rising without end", "PAD", "warm pad", src ("pad"), { E::flainsari, "Start Here: Synth, Rising Without End" },
                { "Preset: Rising Without End", "Sweep: Endless Up", "It never reaches the top" });
        source ("Bites when you dig in", "BASS", "bass line", src ("bass"), { E::dissari, "Bass: Bites When You Dig In" },
                { "Preset: Bites When You Dig In", "Motion: Drive follows the playing", "Clean Low 130 Hz: the sub stays clean" });
        source ("Answers your touch", "KEYS", "keys", src ("keys"), { E::feisseri, "Keys: Touch and Answer" },
                { "Preset: Touch and Answer", "Follow 40%: play harder,", "and the sweep opens further" });

        auto ethereal = [&] (const char* title, const char* label, const char* srcName, Setting s, std::optional<Setting> second, juce::StringArray notes)
        {
            Clip k; k.section = "Ethereal space"; k.title = title; k.label = label; k.source = srcName;
            k.audio = src (juce::String (srcName).contains ("pad") ? "pad" : juce::String (srcName).contains ("vocal") ? "vocal" : "keys");
            k.fx = s; k.second = second; k.wetBars = 3; k.tailBars = 3; k.notes = notes;
            c.push_back (k);
        };
        ethereal ("Four times the distance", "PAD  LONG REVERB", "warm pad", { E::riiverbi, "Ambient: Ethereal, Four Times the Distance", { { "level", 55.0f } } }, {},
                  { "Preset: Four Times the Distance", "Hall, Size 100%, Decay 48 s (Long)", "Tone 15 kHz, Bloom 65%, Level 55%", "Then the music stops" });
        ethereal ("Echoes into heaven", "VOCAL  ECHO INTO REVERB", "dry vocal phrase", { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "level", 65.0f }, { "decay", 18.0f } } }, {},
                  { "Preset: Ethereal, Echoes Into Heaven", "Decay 18 s, Tone 18 kHz, Level 65%", "Shimmer 15%, Echo In 70% at 1/8 dotted", "Duck keeps the words clear" });
        ethereal ("A tide of light", "KEYS  DELAY + REVERB", "keys", { E::diilei, "Keys: Ethereal, Piano Ripples" },
                  Setting { E::riiverbi, "Keys: Ethereal, Single Notes Forever",
                            { { "level", 62.0f }, { "damping", 14000.0f }, { "shimmer", 35.0f }, { "motion", 1.0f }, { "motion_target", target ("riiverbi.shimmer") },
                              { "motion_depth", 70.0f }, { "motion_note", 15.0f }, { "motion_shape", 0.0f } } },
                  { "Instance 1: Piano Ripples", "Echoes in dotted pairs, Smear 70%", "Instance 2: Decay 20 s, Tone 14 kHz", "Motion moves Shimmer, up and down" });

        { Clip k; k.section = "Tricks"; k.title = "Riser into the drop"; k.label = "TRICK 1  RISER"; k.source = "full mix";
          k.audio = src ("fullmix"); k.fx = { E::flainsari, "FX: Riser, Four Bars to the Drop" };
          k.dryBars = 0; k.wetBars = 4; k.dropBars = 1;
          k.moves = { { "start", { { 0.0f, 1.0f } } } };
          k.notes = { "Preset: Riser, Four Bars to the Drop", "Automate one switch: Start", "It ends on the drop, in any tempo" };
          c.push_back (k); }
        { Clip k; k.section = "Tricks"; k.title = "Move any knob"; k.label = "TRICK 2  MOTION"; k.source = "beat: drums + keys + vocal chop";
          k.audio = beatSrc;
          k.fx = { E::suodatin, {}, { { "type", 0.0f }, { "cutoff", 1400.0f }, { "resonance", 45.0f }, { "drive", 20.0f }, { "motion", 1.0f },
                                      { "motion_target", target ("suodatin.cutoff") }, { "motion_depth", 60.0f }, { "motion_note", 12.0f }, { "motion_shape", 0.0f } }, 100.0f };
          k.wetBars = 3;
          k.moves = { { "motion_shape", jumps ({ { 0.0f, 0.0f }, { 1.0f / 3.0f, 5.0f }, { 2.0f / 3.0f, 3.0f } }) },
                      { "motion_note", jumps ({ { 0.0f, 12.0f }, { 1.0f / 3.0f, 6.0f }, { 2.0f / 3.0f, 9.0f } }) } };
          k.notes = { "Motion moves Cutoff", "Sine, then Steps, then Falling", "Synced to the song", "Your automation stays yours" };
          c.push_back (k); }
        { Clip k; k.section = "Tricks"; k.title = "Stop the tape, keep the tail"; k.label = "TRICK 3  STACK"; k.source = "beat: drums + keys + vocal chop";
          k.audio = beatSrc; k.fx = { E::bittikrassari, "FX: Tape Stop Before the Drop", { { "beat", 0.0f } } };
          k.second = Setting { E::riiverbi, "FX: Ethereal, Transition Into Nothing", { { "damping", 14000.0f }, { "level", 45.0f } }, 100.0f };
          k.wetBars = 3; k.tailBars = 2; k.secondFrom = 3;
          k.moves = { { "beat", jumps ({ { 0.0f, 0.0f }, { 2.0f / 3.0f, 2.0f } }) } };
          k.notes = { "Instance 1: Tape Stop", "Instance 2: Transition Into Nothing", "Decay 20 s, Tone 14 kHz, Shimmer 30%", "The beat dies, the space stays" };
          c.push_back (k); }

        auto ab = [&] (const char* title, const char* srcName, std::function<const Stereo& ()> a, Setting s, juce::StringArray notes)
        {
            Clip k; k.section = "Before and after"; k.title = title; k.label = "BEFORE / AFTER"; k.source = srcName; k.audio = a; k.fx = s;
            k.wetBars = 2; k.notes = notes;
            c.push_back (k);
        };
        ab ("Medium", "keys", src ("keys"), { E::diilei, "Rhythmic: Echoes That Breathe" },
            { "Preset: Echoes That Breathe", "Ping-pong at 1/8, Feedback 55%", "Motion moves Echo Level over two bars" });
        ab ("Extreme", "dry vocal phrase", src ("vocal"), { E::suodatin, "FX: Robot on the Radio" },
            { "Preset: Robot on the Radio", "Type Ring Mod at 440 Hz", "Mix 85%" });
        return c;
    }

    //==========================================================================
    /** Plays one clip through fresh plugin instances. With `outGainDb` set, films it and
        appends it to the reel; without, only returns the wet part's loudness. */
    double renderClip (const Clip& clip, std::optional<float> outGainDb)
    {
        const Stereo& loop = clip.audio();
        const int totalBars = clip.dryBars + clip.wetBars + clip.tailBars + clip.dropBars;
        const int n = totalBars * barSamples;
        const bool film = outGainDb.has_value();

        // The source, levelled to the common loudness over the clip's bars.
        Stereo in (n + barSamples);
        for (int i = 0; i < n + barSamples; ++i) // one bar of pre-roll first
        {
            const int src = (i - barSamples + loop.size() * 8) % loop.size();
            in.l[(size_t) i] = loop.l[(size_t) src];
            in.r[(size_t) i] = loop.r[(size_t) src];
        }
        const int playedBars = totalBars - clip.tailBars;
        const double srcLufs = loudness (in.l.data() + barSamples, in.r.data() + barSamples, playedBars * barSamples);
        const float srcGain = (float) juce::Decibels::decibelsToGain (sourceLufs - srcLufs);
        for (auto* ch : { &in.l, &in.r })
            for (auto& v : *ch)
                v *= srcGain;

        if (clip.tailBars > 0) // the music stops with a short fade, and only the effect is left
            for (int i = 0, start = (1 + clip.dryBars + clip.wetBars) * barSamples - 1920; start + i < in.size(); ++i)
            {
                const float g = std::max (0.0f, 1.0f - (float) i / 1920.0f);
                in.l[(size_t) (start + i)] *= g;
                in.r[(size_t) (start + i)] *= g;
            }

        Song song;
        std::vector<std::unique_ptr<AfaxProcessor>> chain;
        chain.push_back (makeProcessor (clip.fx));
        if (clip.second)
            chain.push_back (makeProcessor (*clip.second));
        for (auto& p : chain)
            p->setPlayHead (&song);
        auto& last = *chain.back();
        if (film)
            setPlain (last, ParamIDs::outGain, *outGainDb);

        std::unique_ptr<juce::AudioProcessorEditor> editors[2];
        if (film && ! audioOnly)
            for (size_t e = 0; e < chain.size(); ++e)
            {
                editors[e].reset (chain[e]->createEditor());
                editors[e]->setSize (EditorView::baseWidth, EditorView::baseHeight);
            }

        const int wetStart = clip.dryBars * barSamples, wetEnd = wetStart + clip.wetBars * barSamples,
                  onEnd = wetEnd + clip.tailBars * barSamples;
        // Delta plays only what the effect adds, so the level match ignores everything from it on.
        const int matchEnd = clip.deltaFrom >= 0.0 ? wetStart + (int) (clip.deltaFrom * sr) : wetEnd;
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;
        std::vector<float> outL, outR;
        const int firstFrame = framesWritten;
        const int frames = (n + barSamples) / frameSamples;
        for (int f = 0; f < frames; ++f)
        {
            const int pos = f * frameSamples - barSamples; // position in the clip; < 0 = pre-roll
            song.clipSample = pos;
            const bool wet = pos >= wetStart && pos < onEnd;
            const double wetT = (double) (pos - wetStart) / sr;
            for (auto& p : chain)
            {
                setPlain (*p, ParamIDs::bypass, wet ? 0.0f : 1.0f);
                setPlain (*p, ParamIDs::delta, wet && wetT >= clip.deltaFrom && wetT < clip.deltaTo ? 1.0f : 0.0f);
            }
            if (! clip.moves.empty() && pos >= 0)
            {
                const float u = juce::jlimit (0.0f, 1.0f, (float) (pos - wetStart) / (float) (wetEnd - wetStart));
                for (auto& m : clip.moves)
                    if (auto* p = findParam (*chain[0], clip.fx.effect, m.param))
                        p->setValueNotifyingHost (moveValue (m, *p, u));
            }
            for (int i = 0; i < frameSamples; ++i)
            {
                buf.setSample (0, i, in.l[(size_t) (f * frameSamples + i)]);
                buf.setSample (1, i, in.r[(size_t) (f * frameSamples + i)]);
            }
            for (auto& p : chain)
                p->processBlock (buf, midi);
            for (auto& e : editors) // the instruments follow the film's clock, also before the first frame
                if (e != nullptr)
                    if (auto* view = dynamic_cast<EditorView*> (e->getChildComponent (0)))
                    {
                        view->setClock ((double) f / fps);
                        view->pollNow();
                    }
            if (pos < 0)
                continue;
            for (int i = 0; i < frameSamples; ++i)
            {
                outL.push_back (buf.getSample (0, i));
                outR.push_back (buf.getSample (1, i));
            }
            if (! film)
                continue;

            // Short fades at the clip's edges so cuts never click.
            const int fadeIn = 96, fadeOut = clip.tailBars > 0 ? barSamples * 3 / 4 : 480, base = (int) outL.size() - frameSamples;
            for (int i = 0; i < frameSamples; ++i)
            {
                const int k = base + i;
                const float out = std::min (1.0f, (float) (n - k) / (float) fadeOut);
                const float g = std::min (1.0f, (float) k / fadeIn) * out;
                audioL.push_back (outL[(size_t) k] * g);
                audioR.push_back (outR[(size_t) k] * g);
            }
            if (audioOnly)
            {
                ++framesWritten;
                continue;
            }
            const int shown = clip.second && pos >= wetStart + clip.secondFrom * barSamples ? 1 : 0;
            const auto shot = editors[shown]->createComponentSnapshot (editors[shown]->getLocalBounds(), true, editorScale);
            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            const int barIndex = pos / barSamples;
            const juce::String state = barIndex < clip.dryBars ? "DRY" : barIndex >= clip.dryBars + clip.wetBars && barIndex < clip.dryBars + clip.wetBars + clip.tailBars ? "TAIL"
                                       : barIndex < clip.dryBars + clip.wetBars ? (wet && wetT >= clip.deltaFrom && wetT < clip.deltaTo ? "DELTA" : "WET") : "DRY";
            drawClipFrame (g, clip, shown == 1 ? *clip.second : clip.fx, shot, state, (float) pos / (float) n);
            writeFrame (frame);
            if (pos == wetStart + barSamples / 2)
                saveStill (frame, juce::String (clipIndex + 1).paddedLeft ('0', 2) + "_" + effectKey (clip.fx.effect));
        }

        if (film)
        {
            ClipLog log;
            log.clip = &clip;
            log.start = firstFrame;
            log.wetStart = firstFrame + clip.dryBars * barFrames;
            log.end = framesWritten;
            log.outGain = *outGainDb;
            log.dryLufs = sourceLufs;
            log.wetLufs = loudness (outL.data() + wetStart, outR.data() + wetStart, matchEnd - wetStart);
            log.settings[0] = describe (*chain[0], clip.fx.effect);
            if (clip.second)
                log.settings[1] = describe (*chain[1], clip.second->effect);
            for (auto& m : clip.moves)
                if (auto* p = findParam (*chain[0], clip.fx.effect, m.param))
                {
                    log.moves << "<br>**Automate " << m.param << ":** ";
                    for (size_t k = 0; k < m.keys.size(); ++k)
                    {
                        if (k + 1 < m.keys.size() && m.keys[k + 1].first - m.keys[k].first < 0.001f)
                            continue; // the end of a held value, just before a jump
                        log.moves << (k ? ", " : "") << p->getText (p->convertTo0to1 (m.keys[k].second), 64) << " at " << juce::String (m.keys[k].first * clip.wetBars, 2) << " bars";
                    }
                }
            savePresetFiles (chain, clip);
            logs.push_back (log);
            ++clipIndex;
        }
        return loudness (outL.data() + wetStart, outR.data() + wetStart, matchEnd - wetStart);
    }

    /** Level-matches and renders every clip. */
    void renderScript()
    {
        for (auto& clip : clips)
        {
            const double wet = renderClip (clip, std::nullopt);
            float gain = (float) juce::jlimit (-24.0, 24.0, sourceLufs - wet);
            std::fprintf (stderr, "%-18s %-22s wet %+.1f LU, Output %+.1f dB\n", clip.section.toRawUTF8(), clip.title.toRawUTF8(), wet - sourceLufs, gain);
            renderClip (clip, gain);
            const auto& log = logs.back();
            if (std::abs (log.wetLufs - log.dryLufs) > 1.0)
                std::fprintf (stderr, "  WARNING: %s misses the level match by %.1f LU\n", clip.title.toRawUTF8(), log.wetLufs - log.dryLufs);
        }
    }

    /** Fifteen bars: the beat through Subtle Fax while the 16 effect screens show for
        1.5 s each (12 bars), then the download card (3 bars). */
    void outro()
    {
        const Stereo& loop = beatLoop;
        auto fx = makeProcessor ({ EffectId::loyly, "Mix Bus: Subtle Fax" });
        const int n = 15 * barSamples;
        Stereo in (n);
        for (int i = 0; i < n; ++i)
        {
            in.l[(size_t) i] = loop.l[(size_t) (i % loop.size())];
            in.r[(size_t) i] = loop.r[(size_t) (i % loop.size())];
        }
        const float g0 = (float) juce::Decibels::decibelsToGain (sourceLufs - loudness (in.l.data(), in.r.data(), n));

        // The screens play the outro's own music, so that every meter and instrument is alive.
        std::vector<juce::Image> screens;
        if (! audioOnly)
        {
            AfaxProcessor vis;
            vis.setPlayConfigDetails (2, 2, sr, frameSamples);
            vis.prepareToPlay (sr, frameSamples);
            juce::AudioBuffer<float> buf (2, frameSamples);
            juce::MidiBuffer midi;
            constexpr int preRoll = 180; // frames; fills the level history
            for (const auto& info : getAllEffects())
            {
                selectEffect (vis, info.id);
                std::unique_ptr<juce::AudioProcessorEditor> ed (vis.createEditor());
                ed->setSize (EditorView::baseWidth, EditorView::baseHeight);
                auto* v = dynamic_cast<EditorView*> (ed->getChildComponent (0));
                for (int f = 0; f < preRoll + montageFrames; ++f)
                {
                    const int from = ((f + (int) info.id * montageFrames) * frameSamples) % (n - frameSamples);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < frameSamples; ++i)
                            buf.setSample (ch, i, (ch == 0 ? in.l : in.r)[(size_t) (from + i)] * g0);
                    vis.processBlock (buf, midi);
                    v->setClock ((double) f / fps);
                    v->pollNow();
                    if (f >= preRoll)
                        screens.push_back (ed->createComponentSnapshot (ed->getLocalBounds(), true, editorScale));
                }
            }
        }

        ClipLog log;
        log.start = log.wetStart = framesWritten;
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;
        const int frames = n / frameSamples, montage = 16 * montageFrames;
        for (int f = 0; f < frames; ++f)
        {
            for (int i = 0; i < frameSamples; ++i)
            {
                buf.setSample (0, i, in.l[(size_t) (f * frameSamples + i)] * g0);
                buf.setSample (1, i, in.r[(size_t) (f * frameSamples + i)] * g0);
            }
            fx->processBlock (buf, midi);
            for (int i = 0; i < frameSamples; ++i)
            {
                const int k = f * frameSamples + i;
                const float g = std::min ({ 1.0f, (float) k / 96.0f, (float) (n - k) / (0.6f * (float) sr) });
                audioL.push_back (buf.getSample (0, i) * g);
                audioR.push_back (buf.getSample (1, i) * g);
            }
            if (audioOnly)
            {
                ++framesWritten;
                continue;
            }
            juce::Image frame (juce::Image::ARGB, videoW, videoH, true);
            juce::Graphics g (frame);
            if (f < montage)
            {
                const int idx = f / montageFrames, into = f % montageFrames;
                drawMontageFrame (g, screens[(size_t) f], getAllEffects()[(size_t) idx], idx);
                if (idx > 0 && into < montageFade)
                {
                    // Short crossfade from the previous screen so the cuts don't jump.
                    juce::Image prev (juce::Image::ARGB, videoW, videoH, true);
                    juce::Graphics pg (prev);
                    drawMontageFrame (pg, screens[(size_t) (idx * montageFrames - 1)], getAllEffects()[(size_t) idx - 1], idx - 1);
                    g.setOpacity (1.0f - (float) (into + 1) / (float) (montageFade + 1));
                    g.drawImageAt (prev, 0, 0);
                    g.setOpacity (1.0f);
                }
            }
            else
            {
                drawEndCard (g);
            }
            writeFrame (frame);
            if (f == frames - 10)
                saveStill (frame, "99_end_card");
        }
        log.end = framesWritten;
        outroLog = log;
    }

    static constexpr int montageFrames = 45, montageFade = 8; // 1.5 s per effect screen
    std::vector<Clip> clips;

    //==========================================================================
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
        const int total = outroLog.end;

        // Sections, in order.
        struct Section { juce::String name; int start, end; };
        std::vector<Section> sections;
        for (auto& l : logs)
        {
            if (sections.empty() || sections.back().name != l.clip->section)
                sections.push_back ({ l.clip->section, l.start, l.end });
            sections.back().end = l.end;
        }
        sections.push_back ({ "Outro", outroLog.start, outroLog.end });

        const auto title = afaxName + " demo reel";
        juce::String json = "{\n  \"title\": \"" + title + "\",\n  \"duration\": " + num (total) + ",\n  \"bpm\": 120,\n"
                            "  \"note\": \"Times are in seconds. Each clip after the hook plays one bar dry (wetStart marks the effect switching on); wet parts are level-matched to the dry source within 1 LU.\",\n"
                            "  \"sections\": [\n";
        for (size_t i = 0; i < sections.size(); ++i)
            json << "    { \"name\": \"" << sections[i].name << "\", \"start\": " << num (sections[i].start) << ", \"end\": " << num (sections[i].end) << " }"
                 << (i + 1 < sections.size() ? "," : "") << "\n";
        json << "  ],\n  \"clips\": [\n";
        juce::String vtt = "WEBVTT\n\n", meta = ";FFMETADATA1\ntitle=" + title + "\n";
        int cue = 1;
        for (size_t i = 0; i < logs.size(); ++i)
        {
            const auto& l = logs[i];
            const auto& c = *l.clip;
            json << "    { \"section\": \"" << c.section << "\", \"title\": \"" << esc (c.title) << "\", \"effect\": \"" << effectFull (c.fx.effect)
                 << "\", \"preset\": \"" << esc (presetShort (c.fx.preset)) << "\"";
            if (c.second)
                json << ", \"effect2\": \"" << effectFull (c.second->effect) << "\", \"preset2\": \"" << esc (presetShort (c.second->preset)) << "\"";
            json << ", \"start\": " << num (l.start) << ", \"wetStart\": " << num (l.wetStart) << ", \"end\": " << num (l.end) << " },\n";
            vtt << cue++ << "\n" << clock (l.start, true) << " --> " << clock (l.end, true) << "\n" << c.section << ": " << c.title << " \xe2\x80\x93 " << effectFull (c.fx.effect) << "\n\n";
        }
        json << "    { \"section\": \"Outro\", \"title\": \"All 16 effects, download\", \"start\": " << num (outroLog.start) << ", \"end\": " << num (outroLog.end) << " }\n  ]\n}\n";
        vtt << cue << "\n" << clock (outroLog.start, true) << " --> " << clock (outroLog.end, true) << "\nOutro: all 16 effects, download\n\n";
        for (auto& s : sections)
            meta << "[CHAPTER]\nTIMEBASE=1/1000\nSTART=" << juce::roundToInt (secs (s.start) * 1000.0) << "\nEND="
                 << juce::roundToInt (secs (s.end) * 1000.0) << "\ntitle=" << s.name << "\n";

        // YouTube wants the first chapter at 0:00 and none shorter than 10 s, so short sections
        // are folded into their neighbours here.
        juce::String txt;
        txt << "0:00 Hook and the core idea\n" << clock (sectionStart (sections, "Sources"), false) << " Drums, vocal, pad, bass, keys\n"
            << clock (sectionStart (sections, "Ethereal space"), false) << " Ethereal reverb and delay\n"
            << clock (sectionStart (sections, "Tricks"), false) << " Three tricks\n"
            << clock (sectionStart (sections, "Before and after"), false) << " Before and after, download\n";

        outDir.getChildFile ("timings.json").replaceWithText (json, false, false, "\n");
        outDir.getChildFile ("chapters.vtt").replaceWithText (vtt, false, false, "\n");
        outDir.getChildFile ("timings.txt").replaceWithText (txt, false, false, "\n");
        outDir.getChildFile ("chapters.ffmeta").replaceWithText (meta, false, false, "\n");

        // Cue sheet.
        juce::String md;
        md << "# " << title << ": cue sheet\n\n120 BPM, 4/4, one bar = 2 seconds. Each source is played at " << juce::String (sourceLufs, 0)
           << " LUFS; the Output value on each clip level-matches its wet part to that within 1 LU. "
              "Every control of the effect that differs from its default is listed, so loading the clip's preset file from presets/ "
              "(or setting these values) reproduces the clip. Sources are the loops in the loops folder.\n\n";
        md << "| Time | Bars | Section | Clip | Source | Effect | Settings | Output | Wet vs dry |\n| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (auto& l : logs)
        {
            const auto& c = *l.clip;
            juce::String settings = l.settings[0];
            juce::String eff = effectFull (c.fx.effect);
            if (c.second)
            {
                settings << "<br>**Then instance 2:** " << l.settings[1];
                eff << " into " << effectFull (c.second->effect);
            }
            settings << l.moves;
            if (c.deltaFrom >= 0)
                settings << "<br>**Delta on** from " << juce::String (c.deltaFrom / bar, 2) << " to " << juce::String (c.deltaTo / bar, 2) << " bars into the wet part";
            juce::String bars = juce::String (c.dryBars) + " dry, " + juce::String (c.wetBars) + " wet" + (c.tailBars ? ", " + juce::String (c.tailBars) + " of tail" : juce::String()) + (c.dropBars ? ", " + juce::String (c.dropBars) + " bypassed" : juce::String());
            md << "| " << clock (l.start, false) << " | " << bars << " | " << c.section << " | " << c.title << " | " << c.source << " | " << eff
               << " | " << settings << " | " << juce::String (l.outGain, 1) << " dB | " << juce::String (l.wetLufs - l.dryLufs, 1) << " LU |\n";
        }
        md << "| " << clock (outroLog.start, false) << " | 15 | Outro | All 16 effects, download | beat | " << effectFull (EffectId::loyly)
           << " | Preset Mix Bus: Subtle Fax | 0.0 dB | not matched |\n";
        outDir.getChildFile ("cue-sheet.md").replaceWithText (md, false, false, "\n");
    }

private:
    struct ClipLog
    {
        const Clip* clip = nullptr;
        int start = 0, wetStart = 0, end = 0;
        float outGain = 0.0f;
        double dryLufs = 0.0, wetLufs = 0.0;
        juce::String settings[2], moves;
    };

    template <typename S>
    static int sectionStart (const std::vector<S>& sections, const char* name)
    {
        for (auto& s : sections)
            if (s.name == name)
                return s.start;
        return 0;
    }

    static juce::String effectKey (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }
    static juce::String effectFull (EffectId id) { return juce::String::fromUTF8 (getFullDisplayName (id).c_str()); }
    static juce::String presetShort (const juce::String& p) { return p.fromFirstOccurrenceOf (": ", false, false).isEmpty() ? p : p.fromFirstOccurrenceOf (": ", false, false); }

    static void setPlain (AfaxProcessor& p, const juce::String& id, float plain)
    {
        if (auto* param = p.getState().getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (plain));
    }

    /** A control by its name in the script: the effect's own, or one that every effect has. */
    static juce::RangedAudioParameter* findParam (AfaxProcessor& p, EffectId id, const juce::String& name)
    {
        const bool shared = name == ParamIDs::mix || name == ParamIDs::amount || name.startsWith (ParamIDs::motion);
        auto* param = p.getState().getParameter (shared ? name : effectKey (id) + "." + name);
        if (param == nullptr)
            std::fprintf (stderr, "unknown parameter %s of %s\n", name.toRawUTF8(), effectKey (id).toRawUTF8());
        return param;
    }

    static void selectEffect (AfaxProcessor& p, EffectId id)
    {
        setPlain (p, ParamIDs::effect, (float) id);
        p.serviceEffects();
        juce::AudioBuffer<float> buf (2, frameSamples);
        juce::MidiBuffer midi;
        for (int k = 0; k < 4; ++k) // past the effect-switch crossfade
        {
            buf.clear();
            p.processBlock (buf, midi);
        }
        p.serviceEffects();
    }

    std::unique_ptr<AfaxProcessor> makeProcessor (const Setting& s)
    {
        auto p = std::make_unique<AfaxProcessor>();
        p->setNonRealtime (true);
        p->setPlayConfigDetails (2, 2, sr, frameSamples);
        p->prepareToPlay (sr, frameSamples);
        selectEffect (*p, s.effect);
        if (s.preset.isNotEmpty())
        {
            bool found = false;
            for (auto& e : p->getPresets().getEntries (s.effect))
                if (e.name == s.preset)
                {
                    p->getPresets().load (e);
                    found = true;
                    break;
                }
            if (! found)
                std::fprintf (stderr, "unknown preset %s\n", s.preset.toRawUTF8());
        }
        for (auto& [name, v] : s.values)
            if (auto* param = findParam (*p, s.effect, name))
                param->setValueNotifyingHost (param->convertTo0to1 (v));
        if (s.mix >= 0.0f)
            setPlain (*p, ParamIDs::mix, s.mix);
        p->serviceEffects();
        return p;
    }

    /** Every control of the effect that differs from its default, plus Mix. */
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
        add (ParamIDs::mix);
        add (ParamIDs::amount);
        if (auto* motion = p.getState().getParameter (ParamIDs::motion); motion->getValue() > 0.5f)
            for (const auto* shared : { ParamIDs::motionTarget, ParamIDs::motionSource, ParamIDs::motionDepth, ParamIDs::motionNote, ParamIDs::motionShape, ParamIDs::motionSpeed })
                add (shared);
        juce::String s = parts.joinIntoString (", ");
        return s.isEmpty() ? "defaults" : s;
    }

    /** Saves each clip's settings as a user preset file, so it loads in any DAW. */
    void savePresetFiles (std::vector<std::unique_ptr<AfaxProcessor>>& chain, const Clip& clip)
    {
        const auto root = outDir.getChildFile ("presets");
        for (size_t i = 0; i < chain.size(); ++i)
        {
            const auto& s = i == 0 ? clip.fx : *clip.second;
            auto& pm = chain[i]->getPresets();
            pm.setUserRoot (root);
            const auto name = juce::String (clipIndex + 1).paddedLeft ('0', 2) + " " + clip.title + (chain.size() > 1 ? " " + juce::String ((int) i + 1) : juce::String())
                              + (s.preset.isNotEmpty() ? " (" + presetShort (s.preset) + ")" : juce::String());
            pm.saveUser (s.effect, name);
        }
    }

    //==========================================================================
    void writeFrame (const juce::Image& img)
    {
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

    /** Around the editor: the colour of its header band, flat, with the words in the same typeface as the plugin. */
    struct Page
    {
        juce::Colour ground, ink, quiet, line, block, onBlock;
        explicit Page (EffectId id)
        {
            const Inks inks (getEffectInfo (id).palette, false);
            ground = inks.header;
            ink = inks.headerInk;
            quiet = ground.interpolatedWith (ink, 0.74f);
            line = ground.interpolatedWith (ink, 0.26f);
            block = ink;
            onBlock = ground;
        }
    };

    static constexpr int pageMargin = 64;

    static void drawMark (juce::Graphics& g, const Page& page, const juce::String& beside)
    {
        g.fillAll (page.ground);
        g.setColour (page.ink);
        g.setFont (type::semibold (42.0f));
        g.drawText (afaxName, pageMargin, 34, 150, 50, juce::Justification::bottomLeft);
        g.setColour (page.quiet);
        g.setFont (type::regular (28.0f));
        g.drawText (beside, pageMargin + 126, 34, 700, 47, juce::Justification::bottomLeft);
    }

    /** "TRICK 1  RISER" in the clip list reads "Trick 1, riser" on screen. */
    static juce::String spoken (const juce::String& label)
    {
        const bool numbered = juce::CharacterFunctions::isDigit (label[0]); // "2  SIGNATURE"
        const auto t = (numbered ? label.fromFirstOccurrenceOf ("  ", false, false) : label).toLowerCase().replace ("  ", ", ");
        return t.substring (0, 1).toUpperCase() + t.substring (1);
    }

    void drawClipFrame (juce::Graphics& g, const Clip& clip, const Setting& shown, const juce::Image& shot, const juce::String& state, float progress)
    {
        const auto& info = getEffectInfo (shown.effect);
        const Page page (shown.effect);
        drawMark (g, page, clip.section);

        // Editor on the left.
        const int ex = pageMargin, ey = 120;
        g.drawImageAt (shot, ex, ey);

        // Right column, from the top: what this clip is. From the bottom: is the effect on?
        const int rx = ex + shot.getWidth() + 56, rw = videoW - rx - pageMargin, bottom = ey + shot.getHeight();
        int y = ey;
        drawPictogram (g, juce::Rectangle<int> (rx, y, 88, 88).toFloat(), info.id, page.ink, Theme::colourOnHeader (Inks (info.palette, false)), page.ground);
        const juce::String name = juce::String::fromUTF8 (info.displayName.data(), (int) info.displayName.size());
        const juce::String kind = juce::String::fromUTF8 (info.category.data(), (int) info.category.size());
        g.setColour (page.ink);
        g.setFont (type::semibold (38.0f));
        g.drawText (name, rx + 108, y, rw - 108, 48, juce::Justification::bottomLeft);
        g.setColour (page.quiet);
        g.setFont (type::regular (26.0f));
        g.drawText (kind, rx + 108, y + 50, rw - 108, 34, juce::Justification::topLeft);
        y += 88 + 44;
        g.setColour (page.line);
        g.fillRect (rx, y, rw, 2);
        y += 30;
        if (const auto label = spoken (clip.label); ! label.equalsIgnoreCase (clip.section) && ! label.equalsIgnoreCase (clip.title))
        {
            g.setColour (page.quiet);
            g.setFont (type::regular (26.0f));
            g.drawText (label, rx, y, rw, 34, juce::Justification::centredLeft);
            y += 38;
        }
        g.setColour (page.ink);
        g.setFont (type::semibold (52.0f));
        g.drawFittedText (clip.title, rx, y, rw, 66, juce::Justification::centredLeft, 1, 0.8f);
        y += 88;
        g.setFont (type::regular (28.0f));
        for (auto& line : clip.notes)
        {
            g.drawFittedText (line, rx, y, rw, 40, juce::Justification::centredLeft, 1, 0.85f);
            y += 44;
        }

        // Dry or wet: an outline while the effect is off, a solid block while it is on.
        const juce::Rectangle<int> block (rx, bottom - 72, 170, 72);
        const bool dry = state == "DRY";
        g.setColour (dry ? page.line : page.block);
        if (dry) g.drawRect (block, 3); else g.fillRect (block);
        g.setColour (dry ? page.ink : page.onBlock);
        g.setFont (type::semibold (36.0f));
        g.drawText (spoken (state), block, juce::Justification::centred);
        g.setColour (page.quiet);
        g.setFont (type::regular (26.0f));
        g.drawText (dry ? "Bypassed" : state == "DELTA" ? "Only what the effect adds" : state == "TAIL" ? "The music has stopped" : "Effect on",
                    block.translated (194, 0).withWidth (rw - 194), juce::Justification::centredLeft);

        // Title over the first bar and a half.
        if (clip.section == "Hook")
        {
            const float a = juce::jlimit (0.0f, 1.0f, 1.0f - (progress * 3.0f - 0.4f) * 2.0f);
            if (a > 0.0f)
                drawTitle (g, page, a, "16 effects. One free plugin.");
        }

        // Progress through the clip.
        g.setColour (page.line);
        g.fillRect (0, videoH - 8, videoW, 8);
        g.setColour (page.ink);
        g.fillRect (0.0f, (float) videoH - 8.0f, (float) videoW * juce::jlimit (0.0f, 1.0f, progress), 8.0f);
    }

    /** The name, large, at the left margin; the last icons in a row under it show how much is in the box. */
    static void drawTitle (juce::Graphics& g, const Page& page, float opacity, const juce::String& line)
    {
        g.setColour (page.ground.withAlpha (opacity));
        g.fillRect (0, 0, videoW, videoH);
        g.setColour (page.ink.withAlpha (opacity));
        g.setFont (type::semibold (260.0f));
        g.drawText (afaxName, pageMargin - 10, 170, videoW, 300, juce::Justification::centredLeft);
        g.setFont (type::regular (60.0f));
        g.drawText (line, pageMargin, 480, videoW - 2 * pageMargin, 80, juce::Justification::centredLeft);
        if (opacity >= 1.0f)
        {
            const float size = 84.0f, step = ((float) (videoW - 2 * pageMargin) - size) / 15.0f;
            for (const auto& info : getAllEffects())
                drawPictogram (g, { (float) pageMargin + step * (float) info.id, 800.0f, size, size }, info.id, page.ink, page.ink, page.ground);
        }
    }

    void drawMontageFrame (juce::Graphics& g, const juce::Image& shot, const EffectInfo& info, int index)
    {
        const Page page (info.id);
        drawMark (g, page, "All 16 effects");
        const int ex = (videoW - shot.getWidth()) / 2, ey = 100;
        g.drawImageAt (shot, ex, ey);
        g.setColour (page.ink);
        g.setFont (type::semibold (38.0f));
        g.drawText (effectFull (info.id), ex, ey + shot.getHeight() + 26, shot.getWidth() - 160, 50, juce::Justification::centredLeft);
        g.setColour (page.quiet);
        g.setFont (type::regular (28.0f));
        g.drawText (juce::String (index + 1) + " of 16", ex + shot.getWidth() - 160, ey + shot.getHeight() + 26, 160, 50, juce::Justification::centredRight);
    }

    void drawEndCard (juce::Graphics& g)
    {
        const Page page (EffectId::loyly);
        drawTitle (g, page, 1.0f, "Free. 16 effects. VST3, CLAP, AU, FL Studio.");
        g.setColour (page.ink);
        g.setFont (type::semibold (60.0f));
        g.drawText ("Download at " + siteUrl, pageMargin, 590, videoW - 2 * pageMargin, 80, juce::Justification::centredLeft);
    }

    juce::File outDir;
    bool audioOnly = false;
    std::map<juce::String, Stereo> loops;
    Stereo beatLoop, hookLoop;
    FILE* video = nullptr;
    int framesWritten = 0, clipIndex = 0;
    std::vector<ClipLog> logs;
    ClipLog outroLog;
    std::vector<float> audioL, audioR;
};
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    juce::File outDir = cwd.getChildFile ("demo-reel"), loopDir;
    bool audioOnly = false;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--audio-only")
            audioOnly = true;
        else if (a == "--loops" && i + 1 < argc)
            loopDir = cwd.getChildFile (argv[++i]);
        else
            outDir = cwd.getChildFile (a);
    }
    if (loopDir == juce::File())
    {
        std::fprintf (stderr, "usage: afax_demo_reel <output-dir> --loops <folder> [--audio-only]\n");
        return 2;
    }
    outDir.createDirectory();
    outDir.getChildFile ("presets").deleteRecursively();

    Reel reel (outDir, loopDir, audioOnly);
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
    reel.clips = reel.script();
    reel.renderScript();
    reel.outro();
    reel.closeVideo();
    reel.writeAudio();
    reel.writeTimings();

    const auto a = outDir.getChildFile ("afax-demo-reel.wav").getFullPathName();
    const auto mp3 = outDir.getChildFile ("afax-demo-reel-audio.mp3").getFullPathName();
    int rc = std::system (("ffmpeg -loglevel error -y -i \"" + a + "\" -codec:a libmp3lame -b:a 192k \"" + mp3 + "\"").toRawUTF8());
    if (! audioOnly)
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
