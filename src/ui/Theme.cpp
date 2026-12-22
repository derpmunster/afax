#include "Theme.h"

namespace afax
{

Theme::Theme()
{
    setEffect (EffectId::iikuu);
}

void Theme::setEffect (EffectId id)
{
    palette = getEffectInfo (id).palette;

    const auto bg = colour (palette.background);
    const auto panel = colour (palette.panel);
    const auto primary = colour (palette.primary);
    const auto text = colour (palette.text);

    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::black.withAlpha (0.28f));
    setColour (juce::Slider::textBoxHighlightColourId, primary.withAlpha (0.5f));
    setColour (juce::Slider::rotarySliderFillColourId, primary);
    setColour (juce::Slider::rotarySliderOutlineColourId, panel.brighter (0.15f));
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff060606));
    setColour (juce::ComboBox::textColourId, juce::Colour (ledAmber));
    setColour (juce::ComboBox::outlineColourId, primary);
    setColour (juce::ComboBox::arrowColourId, primary);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, primary);
    setColour (juce::PopupMenu::highlightedTextColourId, bg);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, primary);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff060606));
    setColour (juce::TextEditor::textColourId, juce::Colour (ledAmber));
    setColour (juce::TextEditor::outlineColourId, primary.withAlpha (0.9f));
    setColour (juce::TextEditor::focusedOutlineColourId, primary);
    setColour (juce::TextEditor::highlightColourId, primary.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, juce::Colour (ledAmber));
    setColour (juce::ScrollBar::thumbColourId, primary.withAlpha (0.6f));
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
}

void Theme::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);

    // LED dot grid, like the arena scoreboard.
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.reduced (2.0f).toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (float y = 2.5f; y < r.getBottom(); y += 3.0f)
            for (float x = 2.5f; x < r.getRight(); x += 3.0f)
                g.fillRect (x, y, 1.0f, 1.0f);
    }

    g.setColour (box.findColour (juce::ComboBox::outlineColourId).withAlpha (box.isEnabled() ? 0.9f : 0.3f));
    g.drawRoundedRectangle (r, 4.0f, box.hasKeyboardFocus (true) ? 2.0f : 1.2f);

    // Down arrow in the team colour.
    const float aw = juce::jmin (10.0f, (float) height * 0.32f);
    const float ax = (float) width - aw - 8.0f, ay = (float) height * 0.5f - aw * 0.25f;
    juce::Path arrow;
    arrow.addTriangle (ax, ay, ax + aw, ay, ax + aw * 0.5f, ay + aw * 0.55f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font Theme::getComboBoxFont (juce::ComboBox& box)
{
    return juce::Font (juce::FontOptions (juce::jmin (15.0f, (float) box.getHeight() * 0.55f), juce::Font::bold));
}

void Theme::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                  bool isMouseOver, bool isDown)
{
    auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    const float radius = r.getHeight() * 0.5f;
    const bool on = button.getToggleState();
    const auto primary = colour (palette.primary);
    const auto panel = colour (palette.panel);

    auto fill = on ? primary : panel.brighter (0.08f);
    if (isDown)
        fill = fill.darker (0.2f);
    else if (isMouseOver)
        fill = fill.brighter (0.1f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (on ? primary.brighter (0.3f) : primary.withAlpha (0.6f));
    g.drawRoundedRectangle (r, radius, 1.2f);

    if (button.getClickingTogglesState() && ! button.getProperties().getWithDefault ("noDot", false))
    {
        // Faceoff dot: red when on, an empty ring when off.
        const float d = juce::jmin (r.getHeight() * 0.42f, 12.0f);
        auto dot = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + radius, r.getCentreY() });
        g.setColour (on ? juce::Colour (faceoffRed) : juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (dot);
        g.setColour (on ? juce::Colours::white.withAlpha (0.9f) : colour (palette.text).withAlpha (0.5f));
        g.drawEllipse (dot, 1.2f);
    }
}

void Theme::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const bool on = button.getToggleState();
    auto r = button.getLocalBounds();
    if (button.getClickingTogglesState() && ! button.getProperties().getWithDefault ("noDot", false))
        r.removeFromLeft (juce::roundToInt ((float) r.getHeight() * 0.62f));
    g.setColour (button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    g.setFont (juce::FontOptions (juce::jmin (14.0f, (float) button.getHeight() * 0.48f), juce::Font::bold));
    g.drawFittedText (button.getButtonText().toUpperCase(), r.reduced (4, 2), juce::Justification::centred, 1, 0.6f);
}

void Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                              float startAngle, float endAngle, juce::Slider& slider)
{
    // A puck: dark disc, coloured value arc, accent pointer.
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcThickness = juce::jmax (3.0f, radius * 0.12f);
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - arcThickness, radius - arcThickness, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (slider.findColour (juce::Slider::rotarySliderOutlineColourId));
    g.strokePath (track, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, radius - arcThickness, radius - arcThickness, 0.0f,
                         startAngle, angle, true);
    g.setColour (colour (palette.primary));
    g.strokePath (value, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    const float puckRadius = radius - arcThickness * 2.2f;
    g.setColour (colour (palette.panel).darker (0.4f));
    g.fillEllipse (juce::Rectangle<float> (puckRadius * 2.0f, puckRadius * 2.0f).withCentre (centre));
    g.setColour (colour (palette.panel).brighter (0.2f));
    g.drawEllipse (juce::Rectangle<float> (puckRadius * 2.0f, puckRadius * 2.0f).withCentre (centre), 1.5f);

    // Knurled puck edge.
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    for (int i = 0; i < 36; ++i)
    {
        const float a = (float) i / 36.0f * juce::MathConstants<float>::twoPi;
        const float r1 = puckRadius - arcThickness * 0.6f, r2 = puckRadius - 1.0f;
        g.drawLine (centre.x + r1 * std::sin (a), centre.y - r1 * std::cos (a),
                    centre.x + r2 * std::sin (a), centre.y - r2 * std::cos (a), 1.0f);
    }

    juce::Path pointer;
    pointer.addRoundedRectangle (-arcThickness * 0.35f, -puckRadius * 0.95f, arcThickness * 0.7f,
                                 puckRadius * 0.5f, arcThickness * 0.3f);
    g.setColour (colour (palette.accent));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

} // namespace afax
