#include "Theme.h"

namespace afax
{

static float luminance (juce::Colour c)
{
    auto linear = [] (juce::uint8 v)
    {
        const float s = (float) v / 255.0f;
        return s <= 0.03928f ? s / 12.92f : std::pow ((s + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linear (c.getRed()) + 0.7152f * linear (c.getGreen()) + 0.0722f * linear (c.getBlue());
}

float contrastRatio (juce::Colour a, juce::Colour b)
{
    const float la = luminance (a), lb = luminance (b);
    return (juce::jmax (la, lb) + 0.05f) / (juce::jmin (la, lb) + 0.05f);
}

/** Black or white, whichever reads better on this colour. */
static juce::Colour readableOn (juce::Colour c)
{
    const juce::Colour dark (0xff151515), pale (0xffffffff);
    return contrastRatio (c, dark) > contrastRatio (c, pale) ? dark : pale;
}

Inks::Inks (const Palette& p, bool bypassed)
    : plate (p.plate), ink (p.ink), header (p.header), headerInk (p.headerInk), second (p.second), third (p.third), knob (p.knob)
{
    light = luminance (plate) > 0.35f;
    quiet = plate.interpolatedWith (ink, 0.79f);
    line = plate.interpolatedWith (ink, 0.24f);
    field = light ? plate.interpolatedWith (ink, 0.1f) : plate.interpolatedWith (juce::Colours::black, 0.26f);
    signal = bypassed ? plate.interpolatedWith (ink, light ? 0.62f : 0.56f) : juce::Colour (p.signal);
    onSignal = readableOn (signal);
    headerField = header.interpolatedWith (headerInk, 0.13f);
    if (contrastRatio (headerInk, headerField) < 4.6f)
        headerField = header.interpolatedWith (juce::Colours::black, 0.17f); // pale words on a mid tone: step down, not up
    pointer = readableOn (knob);
    const juce::Colour red (0xffe5352b);
    clip = contrastRatio (red, plate) >= 2.0f ? red : juce::Colours::white;
}

//==============================================================================
Theme::Theme() : inks (getEffectInfo (EffectId::iikuu).palette)
{
    setDefaultSansSerifTypeface (faces->medium);
    setEffect (EffectId::iikuu);
}

void Theme::setEffect (EffectId id, bool bypassed)
{
    palette = getEffectInfo (id).palette;
    inks = Inks (palette, bypassed);
    const auto clear = juce::Colours::transparentBlack;

    setColour (plateId, inks.plate);
    setColour (inkId, inks.ink);
    setColour (quietId, inks.quiet);
    setColour (lineId, inks.line);
    setColour (fieldId, inks.field);
    setColour (signalId, inks.signal);
    setColour (onSignalId, inks.onSignal);
    setColour (clipId, inks.clip);

    setColour (juce::ResizableWindow::backgroundColourId, inks.plate);
    setColour (juce::Label::textColourId, inks.ink);
    setColour (juce::Label::textWhenEditingColourId, inks.ink);
    setColour (juce::Slider::textBoxTextColourId, inks.ink);
    setColour (juce::Slider::textBoxOutlineColourId, clear);
    setColour (juce::Slider::textBoxBackgroundColourId, clear);
    setColour (juce::Slider::textBoxHighlightColourId, inks.signal.withAlpha (0.4f));
    setColour (juce::ComboBox::textColourId, inks.ink);
    setColour (juce::PopupMenu::backgroundColourId, inks.plate);
    setColour (juce::PopupMenu::textColourId, inks.ink);
    setColour (juce::PopupMenu::headerTextColourId, inks.quiet);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, inks.signal);
    setColour (juce::PopupMenu::highlightedTextColourId, inks.onSignal);
    setColour (juce::TextEditor::backgroundColourId, inks.field);
    setColour (juce::TextEditor::textColourId, inks.ink);
    setColour (juce::TextEditor::highlightColourId, inks.signal.withAlpha (0.4f));
    setColour (juce::TextEditor::highlightedTextColourId, inks.ink);
    setColour (juce::CaretComponent::caretColourId, inks.ink);
    setColour (juce::ListBox::backgroundColourId, clear);
    setColour (juce::ToggleButton::textColourId, inks.ink);
    setColour (juce::AlertWindow::backgroundColourId, inks.plate);
    setColour (juce::AlertWindow::textColourId, inks.ink);
}

juce::Colour Theme::colourOnHeader (const Inks& inks)
{
    for (auto c : { inks.signal, inks.third, inks.second })
        if (contrastRatio (c, inks.header) >= 2.5f)
            return c;
    return inks.headerInk;
}

//==============================================================================
void Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                              float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float available = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const float size = juce::jmin (available, (float) slider.getProperties().getWithDefault (knobSize, 84.0f));
    const auto c = bounds.getCentre();
    const float r = size * 0.5f;
    const float stroke = size > 100.0f ? 4.5f : size > 64.0f ? 3.5f : 3.0f;
    const float scaleR = r - stroke * 0.5f;
    const float capR = r - stroke - (size > 100.0f ? 8.0f : size > 64.0f ? 6.0f : 4.0f);
    const float dim = slider.isEnabled() ? 1.0f : 0.4f;
    auto angleOf = [&] (float pos) { return startAngle + pos * (endAngle - startAngle); };
    auto pointAt = [&] (float angle, float radius) { return c + juce::Point<float> (std::sin (angle), -std::cos (angle)) * radius; };

    auto arc = [&] (float from, float to, juce::Colour colour, float thickness)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, scaleR, scaleR, 0.0f, angleOf (from), angleOf (to), true);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    };

    // The scale, then the value on it. A control that goes both ways fills from its zero.
    arc (0.0f, 1.0f, inks.line.withMultipliedAlpha (dim), stroke);
    float from = 0.0f;
    const auto& properties = slider.getProperties();
    if (properties.contains (fillsFrom) || (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0))
    {
        from = (float) slider.valueToProportionOfLength (properties.getWithDefault (fillsFrom, 0.0));
        const float a = angleOf (from);
        g.setColour (inks.quiet.withMultipliedAlpha (dim));
        g.drawLine ({ pointAt (a, r - stroke), pointAt (a, r + 2.5f) }, 1.5f);
    }
    if (std::abs (sliderPos - from) > 0.002f)
        arc (juce::jmin (from, sliderPos), juce::jmax (from, sliderPos), inks.signal.withMultipliedAlpha (dim), stroke);

    // The cap: flat, with one hard shadow because it stands proud of the plate.
    auto disc = [&] (juce::Point<float> p, float radius) { return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (p); };
    g.setColour (juce::Colours::black.withAlpha (0.26f * dim));
    g.fillEllipse (disc (c.translated (size * 0.012f, size * 0.03f), capR));
    const bool active = slider.isEnabled() && slider.isMouseOverOrDragging();
    g.setColour (inks.plate.interpolatedWith (active ? inks.knob.interpolatedWith (inks.pointer, 0.1f) : inks.knob, dim));
    g.fillEllipse (disc (c, capR));

    const float a = angleOf (sliderPos);
    g.setColour (inks.pointer.withMultipliedAlpha (dim));
    g.drawLine ({ pointAt (a, capR * 0.42f), pointAt (a, capR - 1.5f) }, size > 64.0f ? 3.0f : 2.5f);

    // Where Amount or Motion hold the control right now: a bead that travels on the scale.
    if (properties.contains (movedTo))
    {
        const float bead = stroke * 1.1f;
        const auto at = pointAt (angleOf (properties[movedTo]), r - bead);
        g.setColour (inks.plate);
        g.fillEllipse (disc (at, bead + 1.5f));
        g.setColour (inks.ink.withMultipliedAlpha (dim));
        g.fillEllipse (disc (at, bead));
    }

    if (slider.hasKeyboardFocus (true))
    {
        g.setColour (inks.ink);
        g.drawEllipse (disc (c, capR + 1.5f), 1.5f);
    }
}

juce::Label* Theme::createSliderTextBox (juce::Slider& slider)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (type::medium (type::value));
    l->setBorderSize ({ 0, 2, 0, 2 });
    l->setMinimumHorizontalScale (0.9f);
    return l;
}

//==============================================================================
static void drawArrow (juce::Graphics& g, juce::Point<float> c, float w, juce::Colour colour)
{
    juce::Path p;
    p.startNewSubPath (c.x - w * 0.5f, c.y - w * 0.25f);
    p.lineTo (c.x, c.y + w * 0.25f);
    p.lineTo (c.x + w * 0.5f, c.y - w * 0.25f);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

void Theme::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const bool header = box.getProperties().getWithDefault (onHeader, false);
    const auto r = juce::Rectangle<int> (width, height).toFloat();
    const auto ink = (header ? inks.headerInk : inks.ink).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f);
    const auto field = header ? inks.headerField : inks.field;
    const bool over = box.isMouseOver (true) || box.isPopupActive();

    if (box.getProperties()[kind] == "title")
    {
        // The effect's name is the menu: large, with its plain-English type beside it.
        if (over)
        {
            g.setColour (field);
            g.fillRect (r);
        }
        const auto text = box.getText();
        const auto name = text.upToFirstOccurrenceOf (" (", false, false), rest = text.fromFirstOccurrenceOf (" (", true, false).trimStart();
        const auto nameFont = type::semibold (type::name), typeFont = type::regular (type::value);
        const float baseline = r.getCentreY() + 9.0f;
        g.setColour (ink);
        g.setFont (nameFont);
        g.drawSingleLineText (name, 8, juce::roundToInt (baseline));
        const float x = 8.0f + type::width (nameFont, name) + 9.0f;
        g.setFont (typeFont);
        g.drawSingleLineText (rest, juce::roundToInt (x), juce::roundToInt (baseline));
        drawArrow (g, { x + type::width (typeFont, rest) + 16.0f, r.getCentreY() + 4.0f }, 10.0f, ink);
    }
    else
    {
        g.setColour (over ? field.interpolatedWith (ink, 0.1f) : field);
        g.fillRect (r);
        drawArrow (g, { r.getRight() - 12.0f, r.getCentreY() }, 9.0f, ink);
    }
    if (box.hasKeyboardFocus (true))
    {
        g.setColour (ink);
        g.drawRect (r, 1.5f);
    }
}

juce::Font Theme::getComboBoxFont (juce::ComboBox&) { return type::medium (type::value); }

void Theme::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const bool title = box.getProperties()[kind] == "title";
    label.setBounds (title ? juce::Rectangle<int>() : juce::Rectangle<int> (0, 0, box.getWidth() - menuPadding + 9, box.getHeight()));
    label.setBorderSize ({ 0, 9, 0, 0 });
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.85f);
    label.setColour (juce::Label::textColourId, box.getProperties().getWithDefault (onHeader, false) ? inks.headerInk : inks.ink);
}

//==============================================================================
void Theme::drawLamp (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink, juce::Colour lit, bool on, bool over) const
{
    // Filled when on, an empty frame when off, so it reads without colour too.
    if (on)
    {
        g.setColour (lit);
        g.fillRect (r);
    }
    g.setColour (on ? (lit == ink ? ink : lit) : ink.withMultipliedAlpha (over ? 1.0f : 0.7f));
    g.drawRect (r, 1.5f);
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool isMouseOver, bool isDown)
{
    const auto& props = button.getProperties();
    const bool header = props.getWithDefault (onHeader, false), on = button.getToggleState();
    const auto what = props[kind].toString();
    const float dim = button.isEnabled() ? 1.0f : 0.4f;
    const auto ink = (header ? inks.headerInk : inks.ink).withMultipliedAlpha (dim);
    const auto lit = (header ? inks.headerInk : inks.signal).withMultipliedAlpha (dim);
    const auto key = header ? inks.headerField : inks.plate.interpolatedWith (inks.ink, inks.light ? 0.11f : 0.15f);
    const auto r = button.getLocalBounds().toFloat();

    if (what == "tab")
    {
        if (on)
        {
            g.setColour (inks.ink);
            g.fillRect (r.withTop (r.getBottom() - 3.0f));
        }
    }
    else if (what == "rocker")
    {
        const auto body = juce::Rectangle<float> (46.0f, 24.0f).withCentre ({ r.getCentreX(), (r.getHeight() - (float) valueHeight) * 0.5f });
        g.setColour (on ? lit : inks.plate.interpolatedWith (inks.ink, 0.24f).withMultipliedAlpha (dim));
        g.fillRect (body);
        auto thumb = body.reduced (3.0f);
        thumb = on ? thumb.removeFromRight (18.0f) : thumb.removeFromLeft (18.0f);
        g.setColour (on ? inks.onSignal : inks.ink.withMultipliedAlpha (isMouseOver ? 1.0f : 0.8f));
        g.fillRect (thumb);
    }
    else if (what == "segment")
    {
        g.setColour (on ? ink : isDown || isMouseOver ? key.interpolatedWith (ink, 0.12f) : key.withMultipliedAlpha (dim));
        g.fillRect (r);
    }
    else if (button.getClickingTogglesState())
    {
        drawLamp (g, juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getX() + 8.0f, r.getCentreY() }), ink, lit, on, isMouseOver);
    }
    else
    {
        g.setColour ((on ? inks.signal : isDown ? key.interpolatedWith (ink, 0.2f) : isMouseOver ? key.interpolatedWith (ink, 0.1f) : key).withMultipliedAlpha (dim));
        g.fillRect (r);
    }
    if (button.hasKeyboardFocus (true))
    {
        g.setColour (ink);
        g.drawRect (r, 1.5f);
    }
}

void Theme::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool isMouseOver, bool)
{
    const auto& props = button.getProperties();
    const bool header = props.getWithDefault (onHeader, false), on = button.getToggleState();
    const auto what = props[kind].toString();
    const float dim = button.isEnabled() ? 1.0f : 0.45f;
    const auto ink = (header ? inks.headerInk : inks.ink).withMultipliedAlpha (dim);
    auto r = button.getLocalBounds();
    const auto text = button.getButtonText();

    if (what == "tab")
    {
        g.setFont (on ? type::semibold (type::value) : type::regular (type::value));
        g.setColour (on || isMouseOver ? ink : inks.quiet);
        g.drawText (text, r.withTrimmedBottom (3), juce::Justification::centred);
    }
    else if (what == "rocker")
    {
        g.setFont (type::medium (type::value));
        g.setColour (ink);
        g.drawText (on ? "On" : "Off", r.removeFromBottom (valueHeight), juce::Justification::centred);
    }
    else if (what == "segment")
    {
        g.setFont (type::medium (type::value));
        g.setColour (on ? inks.plate : props.getWithDefault (unused, false) ? inks.quiet : ink);
        g.drawText (text, r, juce::Justification::centred);
    }
    else if (button.getClickingTogglesState())
    {
        g.setFont (type::medium (type::value));
        g.setColour (ink);
        g.drawText (text, r.withTrimmedLeft (23), juce::Justification::centredLeft);
    }
    else if (text == "<" || text == ">")
    {
        const auto c = r.toFloat().getCentre();
        const float s = text == "<" ? 1.0f : -1.0f;
        juce::Path p;
        p.startNewSubPath (c.x + 2.5f * s, c.y - 5.0f);
        p.lineTo (c.x - 2.5f * s, c.y);
        p.lineTo (c.x + 2.5f * s, c.y + 5.0f);
        g.setColour (ink);
        g.strokePath (p, juce::PathStrokeType (1.8f));
    }
    else
    {
        g.setFont (type::medium (type::value));
        g.setColour (on ? inks.onSignal : ink);
        g.drawFittedText (text, r.reduced (4, 0), juce::Justification::centred, 1, 0.9f);
    }
}

void Theme::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool isMouseOver, bool)
{
    const auto r = button.getLocalBounds();
    drawLamp (g, juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ 9.0f, (float) r.getHeight() * 0.5f }), inks.ink, inks.signal, button.getToggleState(), isMouseOver);
    g.setFont (type::regular (type::value));
    g.setColour (inks.ink);
    g.drawFittedText (button.getButtonText(), r.withTrimmedLeft (26), juce::Justification::centredLeft, 1, 0.85f);
}

//==============================================================================
juce::Font Theme::getPopupMenuFont() { return type::medium (type::value); }

void Theme::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (inks.plate);
    g.setColour (inks.line);
    g.drawRect (0, 0, width, height);
}

static juce::TextLayout tooltipLayout (const juce::String& text, juce::Colour colour)
{
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (text, type::regular (type::label), colour);
    juce::TextLayout layout;
    layout.createLayout (s, 320.0f);
    return layout;
}

juce::Rectangle<int> Theme::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    const auto layout = tooltipLayout (text, juce::Colours::black);
    const int w = juce::roundToInt (layout.getWidth()) + 20, h = juce::roundToInt (layout.getHeight()) + 14;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin (parent);
}

void Theme::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.fillAll (inks.ink);
    tooltipLayout (text, inks.plate).draw (g, juce::Rectangle<int> (width, height).reduced (10, 7).toFloat());
}

void Theme::drawAlertBox (juce::Graphics& g, juce::AlertWindow& window, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    g.fillAll (inks.plate);
    g.setColour (inks.line);
    g.drawRect (window.getLocalBounds());
    layout.draw (g, textArea.toFloat());
}

juce::Font Theme::getAlertWindowTitleFont() { return type::semibold (19.0f); }
juce::Font Theme::getAlertWindowMessageFont() { return type::regular (type::value); }
juce::Font Theme::getAlertWindowFont() { return type::regular (type::label); }

void Theme::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                           int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    const auto thumb = vertical ? juce::Rectangle<int> (x + 1, thumbStart, width - 2, thumbSize)
                                : juce::Rectangle<int> (thumbStart, y + 1, thumbSize, height - 2);
    g.setColour (inks.plate.interpolatedWith (inks.ink, isMouseOver || isMouseDown ? 0.55f : 0.35f));
    g.fillRect (thumb);
}

void Theme::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    g.setColour (inks.field);
    g.fillRect (0, 0, width, height);
}

void Theme::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (! editor.hasKeyboardFocus (true))
        return;
    g.setColour (inks.ink);
    g.drawRect (juce::Rectangle<int> (width, height).toFloat(), 1.5f);
}

} // namespace afax
