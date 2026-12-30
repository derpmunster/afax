// From Takatalvi's ui/Look.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <string_view>
#include <vector>

/** The window. Everything in it is drawn from lines and shapes, on the window thread. */
namespace poljin::ui {

inline juce::String text (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

/** Polar night. The accent shows only what is active: a lamp, a place to land, a knob in the hand. */
namespace colours {
inline const juce::Colour night { 0xff080c17 }, well { 0xff0b111f }, dusk { 0xff0d1424 }, panel { 0xff131c30 }, line { 0xff24304a }, edge { 0xff3a4c70 },
    frost { 0xffe8f0fa }, soft { 0xffb9c9e2 }, dim { 0xff8fa3c0 }, faint { 0xff5a6c8c }, accent { 0xff4df0b4 };
}

/** size is the height of the em in the window's own units, as in a drawing program. */
juce::Font font (float size, bool strong = false);

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int, int, const juce::PopupMenu::Options&) override;
    void drawCornerResizer (juce::Graphics&, int, int, bool, bool) override;
};

/** One text in one line, cut with an ellipsis where it does not fit. */
void write (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, juce::Colour,
            juce::Justification = juce::Justification::centredLeft);

/** For tests: one text as it was written, and the room that it needed and had. */
struct Written { juce::String text; float needed, room, size; };
/** While this is not null, write() adds everything to it. */
inline std::vector<Written>* written = nullptr;

/** Says where the keys go. */
void drawFocusRing (juce::Graphics&, juce::Rectangle<float>, float corner);

} // namespace poljin::ui
