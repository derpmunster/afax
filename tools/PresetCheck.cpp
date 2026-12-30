// The preset test: plays every factory preset over the dry sources it is meant for and checks
// that it is dependable. Not part of a normal build:
//   python3 tools/reel/make_standin_loops.py loops      (or a folder with your own recordings)
//   cmake --build build --target afax_preset_check
//   afax_preset_check loops [--all] [--jobs i/n] [--amount 50] [effect key ...]
//   afax_preset_check loops --stacks [--all] ["Kick" ...] (the ready-made stacks instead, or those that begin so; they need the
//                                                         loops of tools/reel/make_drum_loops.py and make_dnb_bass_loops.py too)
//   afax_preset_check wide --wide [--all] [--jobs i/n] ["Kick" ...]   (every stack on every loop of its kind)
//   afax_preset_check wide --wide --presets [--all] [--jobs i/n] [effect key or part of a name ...]   (every preset on
//                                                         every loop of its kind)
//
//   afax_preset_check in.wav --play out.wav "Rock: Drum Room"   (a recording through one stack, for clips: 6 dB down, starts together
//                                                         with the input and has four seconds of tail; 5.level=30 after the name
//                                                         changes a setting of the fifth effect, and 5=off leaves it out)
//   --bpm 174 plays the song at that tempo from bar one, for stacks that move in time (without it: 120, and no song)
//
// Rules (docs/prompts/LONG_RUN.md): loudness within 1.5 dB of the input, peaks never above
// 0 dBFS when the input peaks at -6 dBFS, no more than 3 dB lost in mono, an audible change,
// and no near-copies. With Amount at another setting than 100 %, the level may move by 3 dB,
// peaks may reach +3 dBFS, 4 dB may go missing in mono, and copies are not looked for. Prints
// one line per preset and source that breaks a rule (--all: every line) and returns how many did.
#include "PluginProcessor.h"
#include "PresetTags.h"
#include "Presets.h"
#include "SetLevel.h"
#include "StackPresets.h"
#include "effects/EffectRegistry.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>
#include <iostream>
#include <juce_dsp/juce_dsp.h>
#include <map>
#include <set>

using namespace afax;
using Buffer = juce::AudioBuffer<float>;

namespace
{
constexpr double sr = 48000.0;
constexpr int block = 256;
constexpr int warm = 375 * block, measured = 750 * block; // 2 and 4 seconds

double tempo = 0.0; // --bpm
double levelLimit = 1.5, amount = 100.0;
double monoLimit = 3.0, peakLimit = 0.05, changeLimit = -36.0; // a peak that prints as 0.0 dBFS is not above it
constexpr double copyLimit = -35.0;

/** Presets that break a rule on purpose, and why. */
struct Exception { const char* effect; const char* text; const char* rule; const char* why; };
#include "PresetExceptions.inc"

juce::String keyOf (EffectId id) { const auto k = getEffectInfo (id).key; return juce::String (k.data(), k.size()); }

bool isKey (const juce::String& text)
{
    for (int e = 0; e < numEffects; ++e)
        if (keyOf ((EffectId) e) == text)
            return true;
    return false;
}

const char* exceptionFor (EffectId id, const juce::String& name, const char* rule)
{
    for (const auto& e : exceptions)
        if ((juce::String (e.effect) == "*" || keyOf (id) == e.effect) && juce::String (e.rule).contains (rule)
            && name.contains (juce::String::fromUTF8 (e.text)))
            return e.why;
    return nullptr;
}

/** The dry sources a preset is meant for, from its category and name. */
juce::StringArray sourcesFor (EffectId id, const juce::String& name)
{
    const auto category = name.upToFirstOccurrenceOf (": ", false, false);
    auto has = [&name] (std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (name.containsIgnoreCase (w))
                return true;
        return false;
    };
    if (category == "Start Here" && id != EffectId::masteri && id != EffectId::limitteri)
    {
        static const std::pair<const char*, const char*> named[] {
            { "Mix", "fullmix" }, { "Vocal", "vocal" }, { "Kick", "kick" }, { "Snare", "snare" }, { "Hats", "hats" },
            { "Drums", "drums" }, { "Room Mic", "drums" }, { "Bass", "bass" }, { "Guitar", "guitar" }, { "Keys", "keys" }, { "Synth", "keys" }, { "Pad", "pad" } };
        for (const auto& [word, source] : named)
            if (name.fromFirstOccurrenceOf (": ", false, false).startsWith (word))
                return { source };
        return { "fullmix" };
    }
    if (id == EffectId::takakontti && category != "Start Here") // every one is for the lows, whatever the genre
        return { has ({ "Kick" }) ? "kick" : "bass" };
    if (id == EffectId::viritys) // sings one note at a time
        return { category == "Bass" ? "bass" : category == "Guitar" ? "guitar" : category == "Synth" ? "keys" : "vocal" };
    if (id == EffectId::portsari && (category == "Fix" || category == "FX" || category == "House" || category == "Sidechain"))
        return { has ({ "Vocal", "Speech" }) ? "vocal" : has ({ "Amp" }) ? "guitar" : has ({ "Synth" }) ? "keys" : has ({ "Music" }) ? "fullmix"
                 : has ({ "Sub Tone", "Bass" }) ? "bass" : has ({ "Pad", "Reverb", "Pump" }) ? "pad" : "drums" };
    if (category == "Kick" || (category == "Drums" && has ({ "Kick" }) && ! has ({ "Room for Kick", "Make Room" })))
        return { "kick" };
    if (category == "Snare" || (category == "Drums" && has ({ "Snare", "Clap" })))
        return { "snare" };
    if (category == "Hats" || category == "Cymbals" || (category == "Drums" && has ({ "Hat", "Cymbal", "Overhead" })))
        return { "hats" };
    if (category == "Percussion" || (category == "Drums" && has ({ "Percussion", "Tom", "Conga" })))
        return { "drums" };
    if (category == "Drums" || category == "Sampler" || category == "Console")
        return { "drums" };
    if (category == "Bass")
        return { "bass" };
    if (category == "Drum and Bass")
        return { has ({ "Reese", "Bass Wub" }) ? "bass" : "drums" };
    if (category == "Trance" && has ({ "Lead" }))
        return { "keys" };
    if (category == "Synth" || category == "Strings" || category == "Brass & Winds")
        return { has ({ "Pad", "Strings", "Drone", "String" }) || category != "Synth" ? "pad" : "keys" };
    if (category == "Vocal" || category == "Voice" || has ({ "Vocal", "Voice" }))
        return { "vocal" };
    if (has ({ "Bass", "808", "Reese", "Rumble Carver" }) && ! has ({ "Future Bass", "Bass Music", "Drum and Bass" }))
        return { "bass" };
    if (category == "Guitar" || category == "Pedal" || category == "Amp" || has ({ "Guitar" }))
        return { "guitar" };
    if (category == "Keys" || has ({ "Piano", "Organ" }))
        return { "keys" };
    if (id == EffectId::dissari && (category == "Rock" || category == "Metal" || category == "Blues"))
        return { "guitar" }; // amplifiers
    const bool wholeMix = id == EffectId::iikuu || id == EffectId::moltibandi || id == EffectId::masteri || id == EffectId::presoori
                          || id == EffectId::limitteri || id == EffectId::loyly || category == "Mix Bus" || category == "Master";
    if (id == EffectId::diiassari)
        return { category == "Mix Bus" ? "fullmix" : "vocal" };
    if (category == "Start Here" || category == "Basic" || category == "Classic")
        return id == EffectId::masteri || id == EffectId::limitteri ? juce::StringArray { "fullmix" }
                                                                    : juce::StringArray { "drums", "vocal", "guitar", "keys" };
    if (wholeMix)
        return { "fullmix" };
    return { "keys", "guitar" }; // genres, rhythms, spaces: something harmonic
}

/** The same for the wide test, which has cymbals and percussion too. */
juce::StringArray wideKindsFor (EffectId id, const juce::String& name)
{
    auto kinds = sourcesFor (id, name);
    if (kinds == juce::StringArray { "hats" } && (name.containsIgnoreCase ("Cymbal") || name.containsIgnoreCase ("Overhead")))
        return { "cymbals" };
    if (kinds == juce::StringArray { "drums" } && (name.contains ("Percussion") || name.contains ("Tom") || name.contains ("Conga")))
        return { "perc" };
    return kinds;
}

double power (const Buffer& b, bool mono)
{
    double s = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double l = b.getSample (0, i), r = b.getSample (1, i);
        s += mono ? 0.25 * (l + r) * (l + r) : 0.5 * (l * l + r * r);
    }
    return s / b.getNumSamples() + 1.0e-20;
}
double toDb (double p) { return 10.0 * std::log10 (p + 1.0e-20); }

double loudness (const Buffer& b)
{
    dsp::LoudnessMeter m;
    m.prepare (sr);
    for (int pos = 0; pos + 4800 <= b.getNumSamples(); pos += 4800)
    {
        Buffer part (2, 4800);
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, pos, 4800);
        m.process (part, 4800);
    }
    return m.integrated;
}

/** What is left of `a` after taking out as much of `b` as possible, against `a` (dB). */
double residue (const Buffer& a, const Buffer& b)
{
    double ab = 0.0, bb = 1.0e-20, aa = 1.0e-20;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
        {
            const double x = a.getSample (ch, i), y = b.getSample (ch, i);
            ab += x * y;
            bb += y * y;
            aa += x * x;
        }
    return toDb (std::max (0.0, 1.0 - ab * ab / (aa * bb)));
}

/** What is below 120 Hz. */
Buffer lowEnd (Buffer b)
{
    const auto low = juce::IIRCoefficients::makeLowPass (sr, 120.0);
    for (int ch = 0; ch < 2; ++ch)
    {
        juce::IIRFilter f;
        f.setCoefficients (low);
        f.processSamples (b.getWritePointer (ch), b.getNumSamples());
    }
    return b;
}

/** Only what the effect did: `out` without the part that is still the dry sound. */
Buffer added (Buffer out, const Buffer& dry)
{
    double ab = 0.0, bb = 1.0e-20;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            ab += (double) out.getSample (ch, i) * dry.getSample (ch, i);
            bb += (double) dry.getSample (ch, i) * dry.getSample (ch, i);
        }
    for (int ch = 0; ch < 2; ++ch)
        out.addFrom (ch, 0, dry, ch, 0, out.getNumSamples(), (float) (-ab / bb));
    return out;
}

Buffer slice (const Buffer& loop, int start, int length, float gain)
{
    Buffer out (2, length);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < length; ++i)
            out.setSample (ch, i, gain * loop.getSample (ch, (start + i) % loop.getNumSamples()));
    return out;
}

/** The gain a click on Set Level gives this sound. */
float setLevelGain (const Buffer& loop)
{
    SetLevel listener;
    listener.prepare (sr);
    listener.start();
    listener.add (loop.getArrayOfReadPointers(), 2, loop.getNumSamples());
    float db = 0.0f;
    for (int k = 0; k < 40 && ! listener.finished (db); ++k) {}
    return juce::Decibels::decibelsToGain (db);
}

/** A song that plays from bar one at --bpm. */
struct Song final : juce::AudioPlayHead
{
    juce::int64 sample = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo at;
        const double beats = (double) sample / sr * tempo / 60.0;
        at.setIsPlaying (true);
        at.setBpm (tempo);
        at.setTimeInSamples (sample);
        at.setPpqPosition (beats);
        at.setPpqPositionOfLastBarStart (std::floor (beats / 4.0) * 4.0);
        at.setTimeSignature (TimeSignature { 4, 4 });
        return at;
    }
};

struct Player
{
    Song song;
    AfaxProcessor p;
    bool keyed, oneShot = false;

    Player (EffectId id, const PresetManager::Entry& preset, bool withKey) : keyed (withKey)
    {
        if (keyed)
        {
            auto layout = p.getBusesLayout();
            layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
            p.setBusesLayout (layout);
        }
        else
            p.setPlayConfigDetails (2, 2, sr, block);
        auto* fx = p.getState().getParameter (ParamIDs::effect);
        fx->setValueNotifyingHost (fx->convertTo0to1 ((float) id));
        p.getPresets().load (preset);
        set (ParamIDs::amount, (float) amount);
        oneShot = id == EffectId::flainsari && *p.getState().getRawParameterValue ("flainsari.sweep") > 2.5f;
        p.prepareToPlay (sr, block);
        for (int k = 0; k < 4; ++k)
            p.serviceEffects();
        p.prepareToPlay (sr, block); // now with everything the preset asked for in place
    }

    explicit Player (const StackPreset& stack) : keyed (false)
    {
        p.setPlayConfigDetails (2, 2, sr, block);
        p.getStack().load (stack);
        p.prepareToPlay (sr, block);
        for (int k = 0; k < 4; ++k)
            p.serviceEffects();
        p.prepareToPlay (sr, block);
    }

    void set (const juce::String& id, float plain)
    {
        auto* prm = p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    }

    Buffer play (const Buffer& in, const Buffer& key)
    {
        if (oneShot)
            set ("flainsari.start", 0.0f);
        if (tempo > 0.0)
            p.setPlayHead (&song);
        p.reset();
        Buffer out (2, in.getNumSamples()), buf (keyed ? 4 : 2, block);
        juce::MidiBuffer midi;
        out.clear();
        for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
        {
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                buf.copyFrom (ch, 0, ch < 2 ? in : key, ch % 2, pos % (ch < 2 ? in : key).getNumSamples(), block);
            song.sample = pos;
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, block);
            if ((pos / block) % 16 == 0)
                p.serviceEffects();
            if (oneShot && pos / block == warm / block / 2) // the sweep has to be started
                set ("flainsari.start", 1.0f);
        }
        return out;
    }
};

Buffer part (const Buffer& b, int start, int length)
{
    Buffer out (2, length);
    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom (ch, 0, b, ch, start, length);
    return out;
}
/** 6 dB down, so the hits a compressor lets through don't clip the file. */
void writeWav (const juce::File& f, Buffer b)
{
    b.applyGain (0.5f);
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> out = f.createOutputStream();
    if (auto writer = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

/** Before and after, for listening: the presets new in this version on their first source, at
    the level Set Level gives. Echoes and reverbs get four seconds of sound and eight of tail. */
void writeAudio (const juce::File& folder, std::map<juce::String, Buffer>& loops, const juce::StringArray& wanted)
{
    folder.createDirectory();
    AfaxProcessor lister;
    for (int e = 0; e < numEffects; ++e)
    {
        const auto id = (EffectId) e;
        if (! wanted.isEmpty() && ! wanted.contains (keyOf (id)))
            continue;
        for (const auto& entry : lister.getPresets().getEntries (id))
        {
            if (entry.kind != PresetManager::Entry::Kind::factory || entry.factoryIndex >= (int) (getStartHerePresets().size() + getFinishPresets().size() + getPeikkoPresets().size() + getTakakonttiPresets().size() + getViritysPresets().size() + getClassicPresets().size() + getHallPresets().size() + getLampPresets().size() + getEchoMachinePresets().size() + getTuiskePresets().size() + getPortsariPresets().size() + getHanuriPresets().size() + getMajakkaPresets().size()))
                continue;
            const bool tail = id == EffectId::riiverbi || id == EffectId::diilei || id == EffectId::hanuri;
            const auto source = sourcesFor (id, entry.name)[0];
            const auto& loop = loops[source];
            const int length = (tail ? 12 : 8) * 48000, lead = 2 * 48000; // the lead-in lets levels settle
            auto in = slice (loop, loop.getNumSamples() - lead % loop.getNumSamples(), lead + length + 48000, setLevelGain (loop));
            if (tail)
            {
                in.applyGainRamp (lead + 4 * 48000 - 960, 960, 1.0f, 0.0f);
                in.clear (lead + 4 * 48000, length + 48000 - 4 * 48000);
                in.clear (0, lead);
            }
            Player player (id, entry, false);
            const auto name = keyOf (id) + "-" + juce::String (entry.factoryIndex) + ".wav";
            const auto dryName = "dry-" + source + (tail ? "-tail" : "") + ".wav";
            writeWav (folder.getChildFile (name), part (player.play (in, in), lead + player.p.getLatencySamples(), length));
            writeWav (folder.getChildFile (dryName), part (in, lead, length));
            std::cout << keyOf (id) << "\t" << entry.name << "\t" << purposeName (entry.purpose) << "\t" << source << "\t" << name << "\t" << dryName << "\n";
        }
    }
}

/** Whether the stack's name begins with one of the names asked for. */
bool isWanted (const StackPreset& stack, const juce::StringArray& wanted)
{
    const juce::String name (juce::CharPointer_UTF8 (stack.name));
    return wanted.isEmpty() || std::any_of (wanted.begin(), wanted.end(), [&] (const juce::String& w) { return name.startsWithIgnoreCase (w); });
}

/** The same rules for the ready-made stacks, each on the source it is made for. A stack that says why
    its level is free only has to stay below 0 dBFS. With a folder it also writes them, and the dry loops, for listening. */
int checkStacks (std::map<juce::String, Buffer>& loops, bool all, const juce::File& folder, const juce::StringArray& wanted)
{
    if (folder != juce::File())
        folder.createDirectory();
    int broken = 0;
    std::cout << "stack\tsource\tlevel\tpeak\tmono\tchange\tlows\tverdict\n" << std::fixed;
    std::cout.precision (2);
    for (const auto& stack : getStackPresets())
    {
        if (! isWanted (stack, wanted))
            continue;
        Player player (stack);
        const auto& loop = loops[stack.source];
        constexpr int settle = 1125 * block; // six seconds: long echoes and reverbs build up slowly
        const auto in = slice (loop, 0, settle + measured, setLevelGain (loop));
        const auto out = part (player.play (in, in), settle, measured);
        const auto dry = part (in, settle, measured);
        if (folder != juce::File())
        {
            writeWav (folder.getChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (stack.name).replace (": ", " - ")) + ".wav"), out);
            writeWav (folder.getChildFile ("dry-" + juce::String (stack.source) + ".wav"), dry);
        }
        const double level = loudness (out) - loudness (dry);
        const double mono = (toDb (power (dry, true)) - toDb (power (dry, false))) - (toDb (power (out, true)) - toDb (power (out, false)));
        const double change = residue (out, part (in, settle - player.p.getLatencySamples(), measured));
        const auto hot = player.play (slice (loop, 0, warm + measured, 0.5012f / loop.getMagnitude (0, loop.getNumSamples())), in);
        const double peak = juce::Decibels::gainToDecibels (hot.getMagnitude (0, hot.getNumSamples()), -100.0f);

        const double lows = toDb (power (lowEnd (out), false)) - toDb (power (lowEnd (dry), false)); // what a kick may not lose

        juce::StringArray faults;
        if (juce::String (stack.name).startsWith ("Kick: ") && lows < -3.0)
            faults.add ("LOWS");
        if (stack.freeLevel == nullptr && ! (std::abs (level) <= levelLimit))
            faults.add ("LEVEL");
        if (! (peak <= peakLimit))
            faults.add ("PEAK");
        if (! (mono <= monoLimit))
            faults.add ("MONO");
        if (! (change >= changeLimit))
            faults.add ("CHANGE");
        broken += faults.isEmpty() ? 0 : 1;
        if (all || ! faults.isEmpty())
            std::cout << stack.name << "\t" << stack.source << "\t" << level << "\t" << peak << "\t" << mono << "\t" << change << "\t" << lows << "\t"
                      << (faults.isEmpty() ? juce::String (stack.freeLevel != nullptr ? stack.freeLevel : "ok") : faults.joinIntoString (" ")) << "\n";
    }
    std::cout << getStackPresets().size() << " stacks, " << broken << " broken\n";
    return broken > 0 ? 1 : 0;
}

/** How much more of the sound sits in one third of an octave than before, in dB: a stack that howls or rings puts
    nearly everything into one tone. Below 150 Hz one tone is what a kick or a bass is made of. */
double ringing (const Buffer& out, const Buffer& dry, double& hz)
{
    constexpr int order = 17, size = 1 << order; // 2.7 seconds
    juce::dsp::FFT fft (order);
    auto loudestBand = [&] (const Buffer& b)
    {
        std::vector<float> data ((size_t) size * 2, 0.0f);
        for (int i = 0; i < juce::jmin (size, b.getNumSamples()); ++i)
            data[(size_t) i] = 0.5f * (b.getSample (0, i) + b.getSample (1, i)) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));
        fft.performFrequencyOnlyForwardTransform (data.data(), true);
        double whole = 1.0e-12, most = 0.0, at = 0.0;
        for (double f = 20.0; f < 18000.0; f *= std::cbrt (2.0))
        {
            double sum = 0.0;
            for (int k = (int) (f * size / sr); k < (int) (f * std::cbrt (2.0) * size / sr); ++k)
                sum += (double) data[(size_t) k] * data[(size_t) k];
            whole += sum;
            if (f >= 150.0 && sum > most)
            {
                most = sum;
                at = f * std::pow (2.0, 1.0 / 6.0);
            }
        }
        return std::pair { toDb (most / whole), at };
    };
    const auto [share, at] = loudestBand (out);
    hz = at;
    return share > -3.0 ? share - loudestBand (dry).first : 0.0; // less than half of the sound is not a howl
}

using Loops = std::vector<std::pair<juce::String, Buffer>>;

/** The loops of a folder by kind, the first word of the file's name: kick_808.wav is a kick. */
std::map<juce::String, Loops> loopsByKind (const juce::File& folder, juce::AudioFormatManager& formats)
{
    std::map<juce::String, Loops> kinds;
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.wav");
    files.sort();
    for (const auto& f : files)
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f)); reader != nullptr && reader->lengthInSamples > 4800 && reader->lengthInSamples < 60 * 192000)
        {
            Buffer raw (2, (int) reader->lengthInSamples);
            reader->read (&raw, 0, raw.getNumSamples(), 0, true, true);
            const double ratio = reader->sampleRate / sr;
            Buffer b (2, (int) (raw.getNumSamples() / ratio));
            for (int ch = 0; ch < 2; ++ch)
                juce::LagrangeInterpolator().process (ratio, raw.getReadPointer (ch), b.getWritePointer (ch), b.getNumSamples(), raw.getNumSamples(), 0);
            const auto name = f.getFileNameWithoutExtension();
            kinds[name.upToFirstOccurrenceOf ("_", false, false)].push_back ({ name, std::move (b) });
        }
    return kinds;
}

/** One sound on one loop at the level Set Level gives, hot (peaks at -1 dBFS) and quiet (peaks at -18 dBFS). The
    limits are wider than for the sound it was made for: here it only has to stay usable. A compressor gives a quiet
    sound more and a hot one less, by as much as its ratio says, so those two may move further. `excused` says why a
    fault is meant to be, or nothing. Counts the checks and those that broke. */
void checkOn (Player& player, const juce::String& name, const juce::String& loopName, const Buffer& loop, bool all,
              const std::function<const char* (const juce::String&)>& excused, int& checks, int& broken)
{
    const float top = juce::jmax (1.0e-6f, loop.getMagnitude (0, loop.getNumSamples()));
    for (const auto& [input, gain] : { std::pair { "set", setLevelGain (loop) }, std::pair { "hot", 0.891f / top }, std::pair { "quiet", 0.126f / top } })
    {
        const auto in = slice (loop, 0, warm + measured, gain);
        const auto whole = player.play (in, in);
        const auto out = part (whole, warm, measured), dry = part (in, warm, measured);
        const double level = loudness (out) - loudness (dry);
        const double peak = juce::Decibels::gainToDecibels (whole.getMagnitude (0, whole.getNumSamples()), -100.0f);
        const double mono = (toDb (power (dry, true)) - toDb (power (dry, false))) - (toDb (power (out, true)) - toDb (power (out, false)));
        const double lows = toDb (power (lowEnd (out), false)) - toDb (power (lowEnd (dry), false));
        double hz = 0.0;
        const double ring = ringing (out, dry, hz);

        juce::StringArray faults;
        int bad = 0;
        auto check = [&] (bool wrong, const char* rule)
        {
            if (! wrong)
                return;
            const auto* why = excused (rule);
            bad += why == nullptr ? 1 : 0;
            faults.add (why == nullptr ? juce::String (rule).toUpperCase() : juce::String ("(") + rule + ": " + why + ")");
        };
        const juce::String kind (input);
        const double least = kind == "hot" ? -10.0 : -5.0, most = kind == "quiet" ? 15.0 : 5.0;
        // A gate has one threshold: a much quieter track stays outside until Find Threshold has listened to it.
        const bool shut = kind == "quiet" && player.p.getEffectHost().get ((int) player.p.getSelectedEffect()).isGate();
        check (! (level >= least && level <= most) && ! shut, "level");
        check (! (peak <= (kind == "hot" ? 6.0 : 3.0)), "peak");
        check (! (mono <= 5.0), "mono");
        check (name.startsWith ("Kick: ") && lows - level < -5.0 && lows < -5.0, "lows");
        check (! (ring <= 6.0), "ring");
        ++checks;
        broken += bad > 0 ? 1 : 0;
        if (all || bad > 0)
            std::cout << name << "\t" << loopName << "\t" << input << "\t" << level << "\t" << peak << "\t" << mono << "\t" << lows << "\t" << ring << "\t"
                      << juce::roundToInt (hz) << "\t" << (faults.isEmpty() ? juce::String ("ok") : faults.joinIntoString (" ")) << "\n";
    }
}

/** A recording, as it is, through one ready-made stack. */
int playStack (const juce::File& input, const juce::File& output, juce::AudioFormatManager& formats, juce::StringArray wanted)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (input));
    if (reader == nullptr || reader->sampleRate != sr)
    {
        std::cout << input.getFullPathName() << " has to be a 48 kHz recording\n";
        return 1;
    }
    for (auto stack : getStackPresets())
        if (juce::String::fromUTF8 (stack.name) == wanted[0])
        {
            for (int k = wanted.size(); --k > 0;) // from the last effect, so that leaving one out moves none of the others
            {
                const auto step = (size_t) (wanted[k].getIntValue() - 1);
                const auto to = wanted[k].fromFirstOccurrenceOf ("=", false, false);
                if (step >= stack.steps.size())
                    continue;
                if (to == "off")
                    stack.steps.erase (stack.steps.begin() + (std::ptrdiff_t) step);
                else
                {
                    wanted.set (k, wanted[k].fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf ("=", false, false));
                    stack.steps[step].changes.push_back ({ wanted[k].toRawUTF8(), to.getFloatValue() });
                }
            }
            Player player (stack);
            const int late = player.p.getLatencySamples(), length = (int) reader->lengthInSamples + (int) (4.0 * sr);
            Buffer in (2, length + late + block);
            in.clear();
            reader->read (&in, 0, (int) reader->lengthInSamples, 0, true, true);
            writeWav (output, part (player.play (in, in), late, length));
            return 0;
        }
    std::cout << "no stack is called " << wanted[0] << "\n";
    return 1;
}

/** Every stack, or every preset, on every loop of its kind in the folder (tools/reel/make_wide_loops.py). */
int checkWide (const juce::File& folder, juce::AudioFormatManager& formats, bool presets, bool all, int job, int jobs, const juce::StringArray& wanted)
{
    auto kinds = loopsByKind (folder, formats);
    int broken = 0, checks = 0, index = 0;
    std::cout << "sound\tloop\tinput\tlevel\tpeak\tmono\tlows\tring\tat Hz\tverdict\n" << std::fixed;
    std::cout.precision (1);
    if (! presets)
        for (const auto& stack : getStackPresets())
        {
            const juce::String name (juce::CharPointer_UTF8 (stack.name));
            if (index++ % jobs != job || ! isWanted (stack, wanted))
                continue;
            Player player (stack);
            for (const auto& [loopName, loop] : kinds[juce::String (stack.source).upToFirstOccurrenceOf ("_", false, false)])
                checkOn (player, name, loopName, loop, all, [&] (const juce::String& rule) { return rule == "level" ? stack.freeLevel : nullptr; }, checks, broken);
        }
    AfaxProcessor lister;
    for (int e = 0; presets && e < numEffects; ++e)
    {
        const auto id = (EffectId) e;
        for (const auto& entry : lister.getPresets().getEntries (id))
        {
            const auto name = entry.name;
            if (entry.kind != PresetManager::Entry::Kind::factory || name.contains ("key input"))
                continue;
            if (! wanted.isEmpty() && ! wanted.contains (keyOf (id)) && std::none_of (wanted.begin(), wanted.end(), [&] (const juce::String& w) { return ! isKey (w) && name.containsIgnoreCase (w); }))
                continue;
            if (index++ % jobs != job)
                continue;
            Player player (id, entry, false);
            for (const auto& kind : wideKindsFor (id, name))
                for (const auto& [loopName, loop] : kinds[kind])
                    checkOn (player, keyOf (id) + ": " + name, loopName, loop, all, [&] (const juce::String& rule) { return exceptionFor (id, name, rule.toRawUTF8()); }, checks, broken);
        }
    }
    std::cout << checks << " checks, " << broken << " broken\n";
    return broken > 0 ? 1 : 0;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2)
    {
        std::cout << "usage: afax_preset_check <loop folder> [--all] [--jobs i/n] [--amount percent] [--wav <out folder>] [effect key ...]\n";
        return 1;
    }
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    bool all = false, stacks = false, wide = false, presets = false;
    int job = 0, jobs = 1;
    juce::StringArray wanted;
    juce::String wavFolder, playTo;
    for (int k = 2; k < argc; ++k)
    {
        const juce::String a (argv[k]);
        if (a == "--all")
            all = true;
        else if (a == "--stacks")
            stacks = true;
        else if (a == "--wide")
            wide = true;
        else if (a == "--presets")
            presets = true;
        else if (a == "--wav" && k + 1 < argc)
            wavFolder = argv[++k];
        else if (a == "--play" && k + 1 < argc)
            playTo = argv[++k];
        else if (a == "--bpm" && k + 1 < argc)
            tempo = juce::jlimit (20.0, 300.0, juce::String (argv[++k]).getDoubleValue());
        else if (a == "--amount" && k + 1 < argc)
        {
            amount = juce::String (argv[++k]).getDoubleValue();
            levelLimit = peakLimit = 3.0;
            monoLimit = 4.0;
            changeLimit = amount < 100.0 ? -200.0 : changeLimit; // half of a gentle preset may be hard to hear
        }
        else if (a == "--jobs" && k + 1 < argc)
        {
            const juce::String v (argv[++k]);
            job = v.upToFirstOccurrenceOf ("/", false, false).getIntValue();
            jobs = juce::jmax (1, v.fromFirstOccurrenceOf ("/", false, false).getIntValue());
        }
        else
            wanted.add (a);
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    if (playTo.isNotEmpty())
        return playStack (folder, juce::File::getCurrentWorkingDirectory().getChildFile (playTo), formats, wanted);
    if (wide)
        return checkWide (folder, formats, presets, all, job % jobs, jobs, wanted);
    std::map<juce::String, Buffer> loops;
    std::set<juce::String> needed { "drums", "kick", "snare", "hats", "bass", "vocal", "guitar", "keys", "pad", "fullmix" };
    if (stacks)
    {
        needed.clear();
        for (const auto& stack : getStackPresets())
            if (isWanted (stack, wanted))
                needed.insert (stack.source);
    }
    for (const auto& name : needed)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (folder.getChildFile (name + ".wav")));
        if (reader == nullptr)
        {
            std::cout << "missing " << name << ".wav\n";
            return 1;
        }
        Buffer b (2, (int) reader->lengthInSamples);
        reader->read (&b, 0, b.getNumSamples(), 0, true, true);
        loops[name] = std::move (b);
    }
    if (stacks)
        return checkStacks (loops, all, wavFolder.isNotEmpty() ? juce::File::getCurrentWorkingDirectory().getChildFile (wavFolder) : juce::File(), wanted);
    if (wavFolder.isNotEmpty())
    {
        writeAudio (juce::File::getCurrentWorkingDirectory().getChildFile (wavFolder), loops, wanted);
        return 0;
    }
    const Buffer key = slice (loops["kick"], 0, 8 * 48000, 1.0f);
    const Buffer& mix = loops["fullmix"];

    std::cout << "effect\tpreset\tsource\tlevel\tpeak\tmono\tchange\tverdict\n" << std::fixed;
    std::cout.precision (1);
    int broken = 0, checked = 0, index = 0;
    for (int e = 0; e < numEffects; ++e)
    {
        const auto id = (EffectId) e;
        if (! wanted.isEmpty() && ! wanted.contains (keyOf (id)))
            continue;
        std::vector<std::pair<juce::String, Buffer>> prints;
        AfaxProcessor lister;
        for (const auto& entry : lister.getPresets().getEntries (id))
        {
            if (entry.kind != PresetManager::Entry::Kind::factory)
                continue;
            if (index++ % jobs != job)
                continue;
            const auto name = entry.name;
            const bool keyed = name.contains ("key input");
            Player player (id, entry, keyed);
            for (const auto& source : sourcesFor (id, name))
            {
                const auto& loop = loops[source];
                const float atLevel = setLevelGain (loop);
                const auto in = slice (loop, 0, warm + measured, atLevel);
                const auto out = part (player.play (in, key), warm, measured);
                const auto dry = part (in, warm, measured);
                const double level = loudness (out) - loudness (dry);
                const double mono = (toDb (power (dry, true)) - toDb (power (dry, false))) - (toDb (power (out, true)) - toDb (power (out, false)));
                const int late = player.p.getLatencySamples();
                const double change = residue (out, part (in, warm - late, measured));

                const float peakIn = loop.getMagnitude (0, loop.getNumSamples());
                const auto hot = player.play (slice (loop, 0, warm + measured, 0.5012f / peakIn), key);
                const double peak = juce::Decibels::gainToDecibels (hot.getMagnitude (0, hot.getNumSamples()), -100.0f);

                juce::StringArray faults;
                auto check = [&] (bool bad, const char* rule)
                {
                    if (! bad)
                        return;
                    if (auto* why = exceptionFor (id, name, rule))
                        faults.add (juce::String ("(") + rule + ": " + why + ")");
                    else
                        faults.add (juce::String (rule).toUpperCase());
                };
                check (! (std::abs (level) <= levelLimit), juce::approximatelyEqual (amount, 100.0) || exceptionFor (id, name, "level") != nullptr ? "level" : "amount");
                check (! (peak <= peakLimit), "peak");
                check (! (mono <= monoLimit), "mono");
                check (! (change >= changeLimit || std::abs (level) > 1.0), "change");
                ++checked;
                const bool bad = faults.joinIntoString (" ").removeCharacters ("(").containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZ")
                                 && std::any_of (faults.begin(), faults.end(), [] (const juce::String& f) { return ! f.startsWithChar ('('); });
                broken += bad ? 1 : 0;
                if (all || bad)
                    std::cout << keyOf (id) << "\t" << name << "\t" << source << "\t" << level << "\t" << peak << "\t" << mono << "\t" << change
                              << "\t" << (faults.isEmpty() ? juce::String ("ok") : faults.joinIntoString (" ")) << "\n";
            }
            // The same two seconds of music through every preset, to find near-copies.
            const auto music = slice (mix, 0, 563 * block, 1.0f);
            prints.emplace_back (name, added (part (player.play (music, key), 48000, 96000),
                                              part (music, 48000 - player.p.getLatencySamples(), 96000)));
        }
        if (jobs == 1 && juce::exactlyEqual (amount, 100.0))
            for (size_t a = 0; a < prints.size(); ++a)
                for (size_t b = 0; b < a; ++b)
                {
                    const double levelGap = std::abs (toDb (power (prints[a].second, false)) - toDb (power (prints[b].second, false)));
                    const double r = residue (prints[a].second, prints[b].second);
                    if (r < copyLimit && levelGap < 0.5 && exceptionFor (id, prints[a].first, "copy") == nullptr)
                    {
                        ++broken;
                        std::cout << keyOf (id) << "\t" << prints[a].first << "\tfullmix\t-\t-\t-\t" << r << "\tCOPY of " << prints[b].first << "\n";
                    }
                }
    }
    std::cout << checked << " checks, " << broken << " broken\n";
    return broken > 0 ? 1 : 0;
}
