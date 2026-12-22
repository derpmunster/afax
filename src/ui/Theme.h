#pragma once

#include "Type.h"
#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** WCAG contrast ratio between two opaque colours, 1 (none) to 21. */
float contrastRatio (juce::Colour, juce::Colour);

/** The colours a faceplate puts on screen, worked out from its Palette. */
struct Inks
{
    explicit Inks (const Palette&, bool bypassed = false);

    juce::Colour plate, ink, quiet, line, field, signal, onSignal; // on the faceplate
    juce::Colour header, headerInk, headerField;                   // on the band along the top
    juce::Colour second, third, knob, pointer, clip;
    bool light; // a light faceplate with dark text
};

/** Draws every control, in the colours of the selected effect's faceplate.

    Four kinds of button look different because they behave differently:
    - a key does something once (Save, Undo),
    - a switch stays on or off: a square lamp and its name,
    - a rocker is a switch among the knobs,
    - tabs and segments pick one of several. */
class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme();

    void setEffect (EffectId id, bool bypassed = false);
    const Palette& getPalette() const noexcept { return palette; }
    const Inks& getInks() const noexcept { return inks; }

    /** Colours that components look up with findColour. */
    enum ColourIds
    {
        plateId = 0x0afa0001, inkId, quietId, lineId, fieldId, signalId, onSignalId, clipId
    };

    /** The accent for a sign on the header band: the signal colour if it shows there, else the third colour. */
    static juce::Colour colourOnHeader (const Inks&);

    // Component properties: what kind of button it is, whether it sits on the header band, a knob's size,
    // a version that nothing is saved in yet, the value a knob fills from, and where Amount or Motion
    // have moved it (0..1 along its scale).
    static inline const juce::Identifier kind { "kind" }, onHeader { "onHeader" }, knobSize { "knobSize" },
                                         unused { "unused" }, fillsFrom { "fillsFrom" }, movedTo { "movedTo" };

    /** The space under a knob for its value; rockers and menus in the same row leave it too. */
    static constexpr int valueHeight = 20;
    static constexpr int menuPadding = 28; // left of the text and around the arrow

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOverButton, bool isButtonDown) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isMouseOverButton, bool isButtonDown) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;

    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

private:
    void drawLamp (juce::Graphics&, juce::Rectangle<float>, juce::Colour ink, juce::Colour lit, bool on, bool over) const;

    type::Holder faces;
    Palette palette {};
    Inks inks;
};

} // namespace afax
