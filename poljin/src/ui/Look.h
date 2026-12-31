// From Takatalvi's ui/Look.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <string_view>
#include <vector>

/** The window. Everything in it is drawn from lines and shapes, on the window thread. */
namespace poljin::ui {

inline juce::String text (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

/** Wood, felt, brass and enamel. `lamp` marks only what is on or moving, and `tuned` only a string that is in tune. */
namespace colours {
inline const juce::Colour deep { 0xff17120f }, felt { 0xff2a1a11 }, line { 0xff4d3222 }, raised { 0xff432b1d }, pressed { 0xff5e4330 }, edge { 0xff6d5747 },
    light { 0xfffff3df }, soft { 0xfff0dcbf }, dim { 0xffc9ad8f }, brass { 0xffd9c9a3 }, lamp { 0xffff7a56 }, tuned { 0xffa5cf6e };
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
    /** An item that can't be chosen is dim, and can still be read. */
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String&, const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour*) override;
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
void drawFocusRing (juce::Graphics&, juce::Rectangle<float>, float corner, juce::Colour);

/** A costly part of the window that seldom changes, kept as pixels in the size and scale it was last shown in. Whoever shows it owns it. */
class Still
{
public:
    /** `paint` draws in the same coordinates as `area`. It is called again only for another key, size or scale. */
    void draw (juce::Graphics&, juce::Rectangle<float> area, const juce::String& key, const std::function<void (juce::Graphics&)>& paint);

private:
    juce::Image image_;
    juce::String key_;
    float scale_ = 0;
};

} // namespace poljin::ui
