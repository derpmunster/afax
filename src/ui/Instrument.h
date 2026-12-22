#pragma once

#include "Theme.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** The last few seconds of level and note, about 30 readings a second, oldest first. */
struct LevelHistory
{
    static constexpr int size = 180;
    struct Moment { float in = -100.0f, out = -100.0f, reduction = 0.0f, noteIn = 0.0f, noteOut = 0.0f; }; // notes in Hz, 0 for none

    void push (Moment m) { moments[(size_t) next] = m; next = (next + 1) % size; }
    const Moment& operator[] (int k) const { return moments[(size_t) ((next + k) % size)]; }

private:
    std::array<Moment, size> moments {};
    int next = 0;
};

/** Everything an instrument may show. All of it is measured or set by the user; nothing is made up. */
struct Reading
{
    const Effect& effect;
    const juce::AudioProcessorValueTreeState& state;
    juce::String status;          // the effect's own status line
    float gauge = -1.0f;          // Effect::getGaugePosition
    float reductionDb = 0.0f;     // gain reduction, falling back slowly
    const std::vector<float>& bandReductionDb;
    const LevelHistory& history;
    const std::vector<float>& scope; // the newest output samples, mono
    double sampleRate = 48000.0;
    double time = 0.0;            // seconds, for things that move by themselves
    bool on = true;               // false when bypassed: instruments rest

    /** What the effect hears from a control, in its own unit: the knob, or what Amount and Motion make of it. */
    float value (const char* name) const;
    /** The same, written the way the knob writes it. */
    juce::String text (const char* name) const;

    /** The effect itself, for what only it knows. A faceplate is only ever drawn for its own effect. */
    template <typename E> const E& as() const { return static_cast<const E&> (effect); }

private:
    int control (const char* name) const;
};

/** Parts that the instruments share: the graph on the right of the strip. */
namespace instrument
{
/** Where the plot goes inside a graph: room for a caption above and an axis below. */
juce::Rectangle<float> plotArea (juce::Rectangle<float> graph);

void caption (juce::Graphics&, juce::Rectangle<float> graph, const Inks&, const juce::String& left, const juce::String& right = {});

/** Seconds along the bottom, with a mark every `step`. */
void timeAxis (juce::Graphics&, juce::Rectangle<float> graph, const Inks&, float seconds, float step);

/** Frequencies along the bottom, 20 Hz to 20 kHz. */
void frequencyAxis (juce::Graphics&, juce::Rectangle<float> graph, const Inks&);

/** The sound's waveform now, started where it crosses zero so that it stands still. */
void waveform (juce::Graphics&, juce::Rectangle<float> graph, const Inks&, const Reading&, float milliseconds);

/** Level over the last seconds in `kept`, with what the effect took away on top of it in `taken`. */
void levels (juce::Graphics&, juce::Rectangle<float> graph, const Inks&, const Reading&, juce::Colour kept, juce::Colour taken);

/** A response in dB over frequency, +6 to -30 dB. */
void response (juce::Graphics&, juce::Rectangle<float> graph, const Inks&, juce::Colour, const std::function<float (float hz)>&);

/** Angle of a dial whose hand travels from 7 to 5 o'clock (0..1), in radians clockwise from the top. */
inline float dialAngle (float position) { return juce::MathConstants<float>::pi * (-0.75f + 1.5f * juce::jlimit (0.0f, 1.0f, position)); }
inline juce::Point<float> onCircle (juce::Point<float> c, float angle, float r) { return c + juce::Point<float> (std::sin (angle), -std::cos (angle)) * r; }
inline juce::Rectangle<float> circle (juce::Point<float> c, float r) { return juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c); }
juce::Path polygon (std::initializer_list<juce::Point<float>>);
} // namespace instrument

} // namespace afax
