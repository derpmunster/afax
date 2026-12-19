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
    setColour (juce::Slider::rotarySliderFillColourId, primary);
    setColour (juce::Slider::rotarySliderOutlineColourId, panel.brighter (0.15f));
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, text);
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
