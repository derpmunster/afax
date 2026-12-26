#pragma once

#include "EffectBase.h"
#include "dsp/BarRepeat.h"
#include "dsp/Grains.h"

namespace afax
{

/** Peikko: moves the pitch of a sound and the size of whoever makes it, each without the other, by taking
    the sound apart into grains (dsp::GrainShifter).

    A singer an octave up is still the same person, and Formant alone makes a goblin or a giant of them.
    The grains can also be held, come from further back, or stand still altogether: Freeze.

    Behind all that, Repeat plays the last beat or bar once more, just as it came out (dsp::BarRepeat). There
    a host that is late to automate it has the latency to catch up, and nothing in what comes again is left to chance. */
class Peikko final : public EffectBase
{
public:
    Peikko() : EffectBase (EffectId::peikko) {}

    enum P { mode, formant, pitch, fine, grain, scatter, spread, freeze, melody, note, glide,
             repeat, repeatWhen, // v1.2.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (4); // v0.8.0
        setGroup ("Pitch and size");
        addChoice (g, "mode", "Mode", { "Voice", "Drums", "Texture" }, 0, true);
        addFloat (g, "formant", "Formant", -12.0f, 12.0f, 0.0f, Unit::interval, true);
        addFloat (g, "pitch", "Pitch", -24.0f, 24.0f, 0.0f, Unit::interval, true, 0.0f, 1.0f);
        addFloat (g, "fine", "Fine", -100.0f, 100.0f, 0.0f, Unit::cents, false);
        setGroup ("Grains");
        addFloat (g, "grain", "Grain", 10.0f, 400.0f, 10.0f, Unit::msOrAuto, true, 80.0f);
        addFloat (g, "scatter", "Scatter", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "spread", "Spread", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addBool (g, "freeze", "Freeze", false, true);
        setGroup ("Voice only");
        addChoice (g, "melody", "Melody", { "Own", "Nearest Note", "One Note" }, 0, false);
        addFloat (g, "note", "Note", 24.0f, 84.0f, 57.0f, Unit::note, false, 0.0f, 1.0f);
        addFloat (g, "glide", "Glide", 0.0f, 500.0f, 30.0f, Unit::ms, false, 80.0f);
        // v1.2.0 (appended).
        setVersionHint (6);
        setGroup ("Repeat");
        addChoice (g, "repeat", "Repeat", dsp::BarRepeat::lengthNames(), 0, true);
        addChoice (g, "repeatwhen", "Repeat When", dsp::BarRepeat::whenNames(), dsp::BarRepeat::untilOff, true);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        shifter.prepare (sr);
        repeater.prepare (sr);
        latency.store (shifter.getLatencySamples());
    }

    void release() override
    {
        shifter.release();
        repeater.release();
    }
    void reset() override
    {
        shifter.reset();
        repeater.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const bool stereo = b.getNumChannels() > 1;
        const auto s = settings (stereo);
        shifter.setBeat (c.bpm, c.beats);
        auto* left = b.getWritePointer (0);
        if (stereo)
            shifter.process (left, b.getWritePointer (1), b.getNumSamples(), s);
        else
            for (int done = 0; done < b.getNumSamples();)
            {
                std::array<float, 256> right;
                const int n = std::min ((int) right.size(), b.getNumSamples() - done);
                std::copy_n (left + done, n, right.begin());
                shifter.process (left + done, right.data(), n, s);
                done += n;
            }

        repeater.process (left, stereo ? b.getWritePointer (1) : nullptr, b.getNumSamples(), repeats (c));

        noteIn.store (shifter.getNoteIn());
        noteOut.store (shifter.getNoteOut());
        frozen.store (shifter.isFrozen());
    }

    bool changedSinceV1() const noexcept override { return true; } // D103
    bool canRest() const noexcept override { return ! shifter.isFrozen() && repeater.isSilent (pi (repeat)); }
    void rest (const ProcessContext& c) noexcept override
    {
        shifter.rest (c.main.getNumSamples(), settings (c.main.getNumChannels() > 1));
        repeater.rest (c.main.getNumSamples(), repeats (c));
    }

    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return pb (freeze) || (pi (repeat) != dsp::BarRepeat::off && pi (repeatWhen) == dsp::BarRepeat::untilOff) ? 120.0 : pi (repeat) != dsp::BarRepeat::off ? 2.0 * dsp::BarRepeat::longest : 0.2; }

    float getBlendGain (float mix) const noexcept override
    {
        const float likeness = (repeater.isRepeating() ? 0.5f : 1.0f) * shifter.getLikeness(); // a bar ago may have been the same, or not
        return 1.0f / std::sqrt (juce::square (1.0f - mix) + juce::square (mix) + 2.0f * mix * (1.0f - mix) * likeness);
    }

    std::pair<float, float> getNotes() const override { return { noteIn.load(), noteOut.load() }; }

    /** The pieces that Drums and Texture were put together from, and the clock they are timed by. */
    const dsp::GrainShifter& getPieces() const noexcept { return shifter; }

    /** Freeze holds a sound right now. When it is switched on in silence it waits for the next one. */
    bool isFrozen() const noexcept { return frozen.load(); }

    juce::String getStatusText() const override
    {
        if (pb (freeze))
            return isFrozen() ? "Turned to stone" : "Freeze waits for a sound to hold";
        juce::StringArray says { distance (p (pitch) + 0.01f * p (fine)), size (p (formant)) };
        if (pi (mode) == (int) Shifter::Mode::voice && pi (melody) > 0)
            says.insert (0, pi (melody) == 1 ? juce::String ("On the nearest note") : "All on " + noteName (juce::roundToInt (p (note))));
        if (p (scatter) >= 1.0f)
            says.add (pi (mode) == (int) Shifter::Mode::drums ? "hits in a new order" : "in loose pieces");
        says.add (repeatText());
        says.removeEmptyStrings();
        const auto text = says.joinIntoString (", ");
        return text.substring (0, 1).toUpperCase() + text.substring (1);
    }

    /** "up 7 semitones", "down an octave"; nothing at 0. */
    static juce::String distance (float semitones)
    {
        const int cents = juce::roundToInt (100.0f * std::abs (semitones));
        if (cents == 0)
            return {};
        const auto length = cents == 1200 ? juce::String ("an octave") : cents == 2400 ? juce::String ("two octaves") : cents == 100 ? juce::String ("a semitone")
                          : cents < 100   ? juce::String (cents) + " cents"
                                          : (cents % 100 == 0 ? juce::String (cents / 100) : juce::String (0.01f * (float) cents, cents % 10 == 0 ? 1 : 2)) + " semitones";
        return (semitones > 0.0f ? "up " : "down ") + length;
    }

    /** How big Formant makes whoever is singing; nothing at 0. */
    static juce::String size (float semitones)
    {
        if (std::abs (semitones) < 0.05f)
            return {};
        return semitones > 8.0f  ? "sized like a goblin"
             : semitones > 2.0f  ? "sized like a gnome"
             : semitones > 0.0f  ? "a little smaller"
             : semitones > -2.0f ? "a little bigger"
             : semitones > -8.0f ? "sized like a troll"
                                 : "sized like a giant";
    }

    dsp::BarRepeat::State getRepeatState() const noexcept { return repeater.getState(); }

private:
    /** "Repeats the last bar"; nothing while Repeat is off. */
    juce::String repeatText() const
    {
        using R = dsp::BarRepeat;
        if (pi (repeat) == R::off)
            return {};
        const auto length = repeater.getLength() == R::off ? pi (repeat) : (int) repeater.getLength(); // a slow song may have room for less
        const auto what = R::lengthNames()[length].toLowerCase();
        switch (repeater.getState())
        {
            case R::State::repeating: return "repeats the " + what;
            case R::State::waiting:   return "waits for something to repeat";
            case R::State::idle:      break;
        }
        return "will repeat the " + what;
    }

    dsp::BarRepeat::Settings repeats (const ProcessContext& c) const noexcept
    {
        return { pi (repeat), pi (repeatWhen), c.bpm, c.beats - shifter.getLatencySamples() * c.bpm / (60.0 * sr), c.meter };
    }

    using Shifter = dsp::GrainShifter;

    Shifter::Settings settings (bool stereo) const noexcept
    {
        Shifter::Settings s;
        s.mode = static_cast<Shifter::Mode> (pi (mode));
        s.pitch = p (pitch) + 0.01f * p (fine);
        s.size = p (formant);
        s.grainMs = p (grain) > autoMs ? p (grain) : 0.0f;
        s.scatter = 0.01f * p (scatter);
        s.keepsBeat = ! isFromV1();
        s.spread = stereo ? 0.01f * p (spread) : 0.0f; // it lives on the sides
        s.freeze = pb (freeze);
        s.melody = static_cast<Shifter::Melody> (pi (melody));
        s.note = std::round (p (note)); // Motion plays it like keys, not like a siren
        s.glideMs = p (glide);
        return s;
    }

    double sr = 48000.0;
    Shifter shifter;
    dsp::BarRepeat repeater;
    std::atomic<int> latency { 0 };
    std::atomic<float> noteIn { 0.0f }, noteOut { 0.0f };
    std::atomic<bool> frozen { false };
};

} // namespace afax
