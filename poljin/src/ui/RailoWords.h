#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

/** What Railo's Down and Up mean in each of its modes. The window and the host say the same. Any thread. */
namespace poljin::ui::railo {

inline constexpr int octaves = 0, harmony = 1, bend = 2; ///< places of the menu `mode`; a higher number is the last one

/** 0 is off, 1 a third, and so on to 6, an octave: where Harmony in src/dynamics/Pitch.cpp switches. */
inline int intervalPlace (double value) noexcept { return juce::jlimit (0, 6, static_cast<int> (std::lround (value * 6))); }

/** "6th" or "7.2 semitones". Nothing in Octaves, where they are amounts like any other knob. */
inline juce::String spoken (int mode, double value)
{
    static constexpr const char* intervals[] { "off", "3rd", "4th", "5th", "6th", "7th", "octave" };
    if (mode == octaves) return {};
    if (mode == harmony) return intervals[intervalPlace (value)];
    const auto tenths = juce::roundToInt (value * 120);
    return (tenths % 10 == 0 ? juce::String (tenths / 10) : juce::String (tenths / 10.0, 1)) + (tenths == 10 ? " semitone" : " semitones");
}

/** As short as the ring of a knob is wide. */
inline juce::String shown (int mode, double value)
{
    const auto words = spoken (mode, value);
    return words == "octave" ? juce::String ("oct") : words.upToFirstOccurrenceOf (" ", false, false);
}

/** The way back, for a host that lets people type. */
inline float valueOf (int mode, const juce::String& typed)
{
    const auto t = typed.trim().toLowerCase();
    const auto number = t.getFloatValue();
    if (mode == octaves) return juce::jlimit (0.0f, 1.0f, number);
    if (mode >= bend) return juce::jlimit (0.0f, 1.0f, number / 12.0f);
    if (t.startsWith ("oct")) return 1;
    return number < 3 ? 0.0f : juce::jmin (1.0f, (number - 2.0f) / 6.0f);
}

} // namespace poljin::ui::railo
