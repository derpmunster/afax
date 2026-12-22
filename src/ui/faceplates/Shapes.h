#pragma once

#include "ui/Look.h"

/** Printed edges and small parts that several faceplates use. */
namespace afax::shapes
{

inline juce::Rectangle<float> headerEdge (const Look::Areas& a, float height) { return a.header.withTop (a.header.getBottom() - height); }

/** Slanted two-colour stripes, as on barrier tape. */
inline void stripes (juce::Graphics& g, juce::Rectangle<float> band, juce::Colour a, juce::Colour b, float width)
{
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (band.toNearestInt());
    g.setColour (a);
    g.fillRect (band);
    g.setColour (b);
    for (float x = band.getX() - band.getHeight() - 2.0f * width; x < band.getRight() + width; x += 2.0f * width)
        g.fillPath (instrument::polygon ({ { x, band.getBottom() }, { x + width, band.getBottom() }, { x + width + band.getHeight(), band.getY() }, { x + band.getHeight(), band.getY() } }));
}

inline void dashes (juce::Graphics& g, float x0, float x1, float y, float length, float gap, float thickness)
{
    for (float x = x0; x < x1; x += length + gap)
        g.fillRect (x, y - thickness * 0.5f, juce::jmin (length, x1 - x), thickness);
}

/** A hand on a dial. */
inline void hand (juce::Graphics& g, juce::Point<float> c, float angle, float from, float to, float thickness)
{
    g.drawLine ({ instrument::onCircle (c, angle, from), instrument::onCircle (c, angle, to) }, thickness);
}

} // namespace afax::shapes
