#pragma once

#include "ControlHelp.h"
#include "Effect.h"
#include "dsp/DspCore.h"
#include "GrownChoice.h"
#include <algorithm>
#include <atomic>
#include <bit>

namespace afax
{

/** Common plumbing for real effects: parameter registration with stable IDs
    ("<key>.<name>"), raw parameter access by index, and the UI control list.

    Usage: declare an enum of parameter indices, then register parameters in
    exactly that order in addParameters(). Read them on the audio thread with p(i). */
class EffectBase : public Effect
{
public:
    using Effect::Effect;

    void attach (juce::AudioProcessorValueTreeState& state) final
    {
        raw.clear();
        for (const auto& paramId : ids)
        {
            raw.push_back (state.getRawParameterValue (paramId));
            jassert (raw.back() != nullptr);
        }
        movedValue = std::vector<std::atomic<float>> (raw.size());
        controlSource = std::vector<std::atomic<std::atomic<float>*>> (raw.size());
        for (size_t i = 0; i < raw.size(); ++i)
            controlSource[i].store (raw[i]);
        onAttach (state);
    }

    int getNumControls() const noexcept final { return (int) ids.size(); }
    const juce::String& getControlId (int control) const final { return ids[(size_t) control]; }
    void moveControl (int control, float plainValue) noexcept final
    {
        movedValue[(size_t) control].store (plainValue, std::memory_order_relaxed);
        controlSource[(size_t) control].store (&movedValue[(size_t) control], std::memory_order_release);
    }
    void releaseControl (int control) noexcept final { controlSource[(size_t) control].store (raw[(size_t) control], std::memory_order_release); }
    bool getMovedValue (int control, float& plainValue) const noexcept final
    {
        const auto* s = controlSource[(size_t) control].load (std::memory_order_acquire);
        plainValue = s->load (std::memory_order_relaxed);
        return s != raw[(size_t) control];
    }

    const std::vector<ParamSpec>& getUiParams() const final { return ui; }

    std::uint64_t getControlsState() const noexcept final { return stateOf (raw, (std::uint64_t) getSound()); }
    /** Sums up what parameters are set to in one number that is another one when any of them has moved. */
    static std::uint64_t stateOf (const std::vector<std::atomic<float>*>& params, std::uint64_t start) noexcept
    {
        std::uint64_t sum = 14695981039346656037u ^ start; // FNV-1a
        for (const auto* param : params)
            sum = (sum ^ std::bit_cast<std::uint32_t> (param->load (std::memory_order_relaxed))) * 1099511628211u;
        return sum;
    }

    /** Loudness for the status line: "--" until there is signal to measure. */
    static juce::String lufsText (float lufs) { return lufs > -69.0f ? juce::String (lufs, 1) : juce::String ("--"); }

    enum class Unit { none, dB, Hz, HzOrOff, ms, msOrAuto, percent, ratio, seconds, semitones, interval, cents, note, bits, x, degrees };

    /** `v` with a fixed number of decimals. juce::String (v, 0) would print every digit
        ("12.7857"), so whole numbers are rounded here instead. */
    static juce::String fixed (float v, int decimals)
    {
        return decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v));
    }

    static juce::String format (float v, Unit u)
    {
        if (std::abs (v) < 0.005f)
            v = 0.0f; // never show "-0.0"
        switch (u)
        {
            case Unit::dB:        return fixed (v, std::abs (v) < 10.0f ? 1 : 0) + " dB";
            case Unit::Hz:        return v >= 999.5f ? fixed (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                                                      : fixed (v, v < 100.0f ? 1 : 0) + " Hz";
            case Unit::HzOrOff:   return v <= 20.05f ? juce::String ("Off") : format (v, Unit::Hz);
            case Unit::ms:        return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s"
                                                      : fixed (v, v < 10.0f ? 2 : (v < 100.0f ? 1 : 0)) + " ms";
            case Unit::msOrAuto:  return v <= autoMs ? juce::String ("Auto") : format (v, Unit::ms);
            case Unit::percent:   return juce::String (juce::roundToInt (v)) + " %";
            case Unit::ratio:     return v >= 20.0f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e")) + ":1"
                                                    : fixed (v, v < 10.0f ? 1 : 0) + ":1";
            case Unit::seconds:   return juce::String (v, v < 10.0f ? 2 : 1) + " s";
            case Unit::semitones: return juce::String (v, 1) + " st";
            case Unit::interval:  return (v > 0.05f ? "+" : "") + fixed (v, std::abs (v - std::round (v)) < 0.05f ? 0 : 1) + " st";
            case Unit::cents:     return (v >= 0.5f ? "+" : "") + fixed (v, 0) + " ct";
            case Unit::note:      return noteName (juce::roundToInt (v));
            case Unit::bits:      return juce::String (v, 1) + " bit";
            case Unit::x:         return juce::String (v, 2) + "x";
            case Unit::degrees:   return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 (" \xc2\xb0");
            case Unit::none:      break;
        }
        return juce::String (v, 2);
    }

    static constexpr float autoMs = 10.05f; // controls that start at 10 ms with "Auto"

    /** The name of a MIDI note, with C4 for middle C. */
    static juce::String noteName (int midi)
    {
        static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[midi % 12] + juce::String (midi / 12 - 1);
    }

    /** Reads a typed value the way people write it: "2k", "2.5 kHz", "-3 dB", "0,5", "1.2 s",
        "4:1", "50%", "F#3". Text with no number in it gives `fallback`. */
    static float parse (const juce::String& text, Unit u, float fallback)
    {
        const auto t = text.trim().toLowerCase().replaceCharacter (',', '.');
        if (u == Unit::ratio && (t.startsWith ("inf") || t.startsWith (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e")))))
            return 1.0e6f; // the range limits it
        if ((u == Unit::HzOrOff && t.startsWith ("off")) || (u == Unit::msOrAuto && t.startsWith ("auto")))
            return 0.0f; // the range limits it
        if (u == Unit::note && t.isNotEmpty())
            if (const int letter = juce::String ("c d ef g a b").indexOfChar (t[0]); letter >= 0) // C is 0, C# 1, D 2 ...
            {
                const bool sharp = t[1] == '#', flat = t[1] == 'b';
                const auto octave = t.substring (sharp || flat ? 2 : 1).trim();
                return (float) (12 * (octave.isEmpty() ? 5 : octave.getIntValue() + 1) + letter + (sharp ? 1 : 0) - (flat ? 1 : 0));
            }
        const auto digits = t.initialSectionContainingOnly ("0123456789.+- ");
        if (! digits.containsAnyOf ("0123456789"))
            return fallback;
        const float v = digits.removeCharacters (" ").getFloatValue();
        const auto suffix = t.substring (digits.length()).trim();
        if ((u == Unit::Hz || u == Unit::HzOrOff) && suffix.startsWithChar ('k'))
            return v * 1000.0f;
        if ((u == Unit::ms || u == Unit::msOrAuto) && (suffix == "s" || suffix.startsWith ("sec")))
            return v * 1000.0f;
        if (u == Unit::seconds && suffix.startsWith ("ms"))
            return v * 0.001f;
        return v;
    }

protected:
    virtual void onAttach (juce::AudioProcessorValueTreeState&) {}

    juce::String key() const { return juce::String (getInfo().key.data(), getInfo().key.size()); }
    juce::String pid (const juce::String& name) const { return key() + "." + name; }
    juce::String hostName (const juce::String& label) const
    {
        return juce::String::fromUTF8 (getInfo().displayName.data(), (int) getInfo().displayName.size()) + " " + label;
    }

    /** What control `index` is worth right now: the parameter, or what Amount and Motion make of it. */
    float p (int index) const noexcept { return controlSource[(size_t) index].load (std::memory_order_acquire)->load (std::memory_order_relaxed); }
    /** What the parameter itself says, whatever moves the control. For what must stand still, like latency. */
    float set (int index) const noexcept { return raw[(size_t) index]->load (std::memory_order_relaxed); }
    int pi (int index) const noexcept { return juce::roundToInt (p (index)); }
    bool pb (int index) const noexcept { return p (index) > 0.5f; }

    /** How many parts take the samples in turns (dsp::InTurns), so that an effect sounds as it does at 48 kHz, where its
        presets were made: 1 at 44.1 and 48 kHz, 2 at 88.2 and 96 kHz, 4 at 176.4 and 192 kHz. Always 1 in what v1.0.0
        saved, which keeps its sound. */
    int turnsAt (double sampleRate) const noexcept { return isFromV1() ? 1 : juce::jlimit (1, dsp::InTurns<int>::most, juce::roundToInt (sampleRate / 48000.0)); }

    /** `step`: a knob turned by hand moves in steps this large. Automation and Motion may go in between. */
    void addFloat (juce::AudioProcessorParameterGroup& g, const juce::String& name, const juce::String& label,
                   float min, float max, float def, Unit unit, bool simple, float skewCentre = 0.0f, float step = 0.0f)
    {
        juce::NormalisableRange<float> range (min, max, step);
        if (skewCentre > min && skewCentre < max)
            range.setSkewForCentre (skewCentre);
        g.addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { pid (name), versionHint }, hostName (label), range, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [unit] (float v, int) { return format (v, unit); }).withValueFromStringFunction (
                [unit, def] (const juce::String& text) { return parse (text, unit, def); })));
        registerSpec (name, label, simple);
    }

    void addChoice (juce::AudioProcessorParameterGroup& g, const juce::String& name, const juce::String& label,
                    const juce::StringArray& choices, int def, bool simple, int releasedChoices = 0)
    {
        const juce::ParameterID paramId { pid (name), versionHint };
        if (releasedChoices > 0) // the list has grown since: keep old automation where it was
            g.addChild (std::make_unique<GrownChoice> (paramId, hostName (label), choices, def, releasedChoices));
        else
            g.addChild (std::make_unique<juce::AudioParameterChoice> (paramId, hostName (label), choices, def));
        registerSpec (name, label, simple);
    }

    void addBool (juce::AudioProcessorParameterGroup& g, const juce::String& name, const juce::String& label,
                  bool def, bool simple)
    {
        g.addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pid (name), versionHint },
                                                                hostName (label), def));
        registerSpec (name, label, simple);
    }

    /** Call before registering parameters added in v0.6.0 or later: Audio Unit hosts number
        parameters by this hint first, so older ones keep their place. */
    void setVersionHint (int v) { versionHint = v; }

    /** Group for the parameters registered next (Advanced view row label). */
    void setGroup (const juce::String& g) { currentGroup = g; }

    /** Reorders the editor's rows so the groups appear in `order` (parameter IDs and
        their registration order are untouched). Groups not listed keep their place after. */
    void orderUiGroups (const juce::StringArray& order)
    {
        auto rank = [&order] (const ParamSpec& s) { const int r = order.indexOf (s.group); return r < 0 ? order.size() : r; };
        std::stable_sort (ui.begin(), ui.end(), [&rank] (const ParamSpec& a, const ParamSpec& b) { return rank (a) < rank (b); });
    }

    /** Shows a control in the editor right behind another one, wherever it was registered. */
    void showBehind (const juce::String& name, const juce::String& other)
    {
        auto find = [this] (const juce::String& n) { return std::find_if (ui.begin(), ui.end(), [id = pid (n)] (const ParamSpec& s) { return s.id == id; }); };
        const auto moved = *find (name);
        ui.erase (find (name));
        ui.insert (find (other) + 1, moved);
    }

    /** Set one of this effect's parameters from the message thread. */
    void setParam (juce::AudioProcessorValueTreeState& state, const juce::String& name, float plainValue)
    {
        if (auto* param = state.getParameter (pid (name)))
            param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
    }

private:
    void registerSpec (const juce::String& name, const juce::String& label, bool simple)
    {
        ids.push_back (pid (name));
        ui.push_back ({ pid (name), label, simple, currentGroup, controlHelp (pid (name)) });
    }

    juce::String currentGroup;
    int versionHint = 1;

    std::vector<juce::String> ids;
    std::vector<ParamSpec> ui;
    std::vector<std::atomic<float>*> raw;
    std::vector<std::atomic<float>> movedValue;
    std::vector<std::atomic<std::atomic<float>*>> controlSource; // raw, or movedValue while something moves the control
};

/** Tempo-synced note lengths shared by delay and modulation effects. */
inline const juce::StringArray& noteDivisionNames()
{
    static const juce::StringArray names { "1/64", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                           "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1/1", "2/1", "4/1" };
    return names;
}

/** Length of a note division in beats (quarter notes). */
inline double noteDivisionBeats (int index)
{
    static const double beats[] { 1.0 / 16, 1.0 / 8, 1.0 / 6, 1.0 / 4, 3.0 / 8, 1.0 / 3, 1.0 / 2, 3.0 / 4,
                                  2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0, 4.0, 8.0, 16.0 };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, index)];
}

} // namespace afax
