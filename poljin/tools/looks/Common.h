#pragma once
#include "ui/PedalArt.h"
#include "ui/Style.h"
#include <cmath>

/** The look sketches for Eetu. Nothing here is in the plugin: tests/plugin/PluginTests.cpp draws the true window with
    them. The one that is picked moves to src/ui as the Style, and gets a repaint of its picture when a knob turns. */
namespace poljin::looks {

using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::Path;
using Area = juce::Rectangle<float>;
using P = juce::Point<float>;
using ui::font;
using ui::write;
using T = poljin::PedalType;

inline constexpr float turnFrom = juce::MathConstants<float>::pi * 1.25f, turnAll = juce::MathConstants<float>::pi * 1.5f;

inline Area disc (P c, float d) { return Area (d, d).withCentre (c); }

inline void focus (Graphics& g, Area a, Colour c)
{
    g.setColour (c);
    g.drawRoundedRectangle (a.reduced (1.0f), 4.0f, 2.0f);
}

inline void arc (Graphics& g, P c, float radius, float from, float to, float width, Colour colour)
{
    Path p;
    p.addCentredArc (c.x, c.y, radius, radius, 0, turnFrom + turnAll * juce::jmin (from, to), turnFrom + turnAll * juce::jmax (from, to) + 0.001f, true);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (width));
}

inline void chevron (Graphics& g, P c, Colour colour)
{
    Path p;
    p.addTriangle (c.x - 4.5f, c.y - 2.5f, c.x + 4.5f, c.y - 2.5f, c.x, c.y + 3.0f);
    g.setColour (colour);
    g.fillPath (p);
}

/** Banks of mist from the ground up; `level` is how far, 0 to 1. */
inline void mist (Graphics& g, Area a, float level, Colour c)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (a.getSmallestIntegerContainer());
    g.setColour (c);
    for (int i = 0; i < 5; ++i)
    {
        const float o = static_cast<float> (i), strength = juce::jlimit (0.0f, 1.0f, level * 5.5f - o);
        if (strength <= 0.35f) break;
        Path p;
        const float y = a.getBottom() - 2 - 7.0f * o, from = a.getX() + static_cast<float> ((i * 53) % 40) - 14, to = a.getRight() - static_cast<float> ((i * 31) % 50) + 6;
        for (float x = from; x <= to; x += 0.75f) // thick in the middle, thin at the ends, and never straight
            p.addEllipse (disc ({ x, y + 1.6f * std::sin (x / 13 + 1.9f * o) }, 0.8f + 5.2f * strength * std::sin (juce::MathConstants<float>::pi * (x - from) / (to - from + 1))));
        p.setUsingNonZeroWinding (true);
        g.fillPath (p);
    }
}

struct MenuInks { Colour ground, edge, words, mark, off; float corner; };

inline void drawMenu (Graphics& g, const ui::MenuView& v, const MenuInks& i)
{
    const auto a = v.area.reduced (0.75f);
    g.setColour (i.ground);
    g.fillRoundedRectangle (a, i.corner);
    g.setColour (v.over ? i.words : i.edge);
    g.drawRoundedRectangle (a, i.corner, 1.2f);
    if (v.caption.isNotEmpty()) write (g, v.caption, v.area.withWidth (22), font (13, true), i.words, Justification::centred);
    if (v.list)
    {
        chevron (g, { a.getRight() - 9.5f, a.getCentreY() }, i.words);
        write (g, v.text, v.area.withTrimmedLeft (7).withTrimmedRight (14), font (13), i.words);
    }
    else
    {
        auto words = v.area.withTrimmedBottom (4);
        if (v.caption.isNotEmpty()) words = words.withTrimmedLeft (22).withTrimmedRight (4);
        const float n = static_cast<float> (v.places);
        float x = words.getCentreX() - (n * 9 + (n - 1) * 4) * 0.5f;
        for (int k = 0; k < v.places; ++k, x += 13)
        {
            g.setColour (k == v.place ? i.mark : i.off);
            g.fillRect (x, a.getBottom() - 4.5f, 9.0f, 2.2f);
        }
        write (g, v.text, words, font (13), i.words, Justification::centred);
    }
    if (v.keys) focus (g, v.area, i.words);
}

struct LevelInks { Colour words, track, fill, handle, handleEdge; };

inline void drawLevel (Graphics& g, const ui::LevelView& v, const LevelInks& i)
{
    write (g, v.name, v.nameArea, font (13), i.words);
    write (g, v.value, v.valueArea, font (13), i.words, Justification::centredRight);
    g.setColour (i.track);
    g.fillRect (v.track);
    const float x = v.track.getX() + v.track.getWidth() * v.part;
    g.setColour (i.fill);
    g.fillRect (v.track.withRight (x));
    const auto h = Area (8, 16).withCentre ({ x, v.track.getCentreY() });
    g.setColour (i.handle);
    g.fillRoundedRectangle (h, 2);
    g.setColour (i.handleEdge);
    g.drawRoundedRectangle (h, 2, 1.4f);
    if (v.keys) focus (g, v.area, i.words);
}

/** The cone, the cap and the back of the cabinet, as in the plain look but filled. */
inline void drawSpeaker (Graphics& g, const ui::SpeakerView& v, Colour box, Colour cone, Colour cap, Colour lines, Colour words)
{
    const auto a = v.area;
    const float front = v.travel.getY() - 13, left = v.travel.getX(), right = v.travel.getRight();
    g.setColour (box);
    g.fillRect (a.withBottom (front));
    if (v.words.isNotEmpty()) { write (g, v.words, a.withBottom (front).reduced (6, 0), font (13), words, Justification::centred); return; }
    Path c, k;
    c.startNewSubPath (a.getX(), front);
    c.lineTo (a.getX(), a.getY() + 11);
    c.lineTo (left + 10, a.getY() + 11);
    c.lineTo (right - 6, front - 3);
    c.lineTo (a.getRight(), front - 3);
    c.lineTo (a.getRight(), front);
    c.closeSubPath();
    g.setColour (cone);
    g.fillPath (c);
    k.startNewSubPath (a.getX(), a.getY() + 11);
    k.lineTo (left + 14, a.getY() + 11);
    k.quadraticTo (left + 12, front - 7, a.getX(), front - 7);
    k.closeSubPath();
    g.setColour (cap);
    g.fillPath (k);
    g.setColour (lines);
    for (float x = a.getX(); x < a.getRight(); x += v.openBack ? 12.0f : 1000.0f)
        g.fillRect (Area (x, a.getY(), v.openBack ? 7.0f : a.getWidth(), 3.0f).getIntersection (a));
}

inline void drawMic (Graphics& g, Area area, int number, Colour fill, Colour edge, Colour words, bool keys)
{
    const auto r = area.withSizeKeepingCentre (18, 18);
    g.setColour (fill);
    g.fillEllipse (r);
    g.setColour (edge);
    g.drawEllipse (r.reduced (0.8f), 1.6f);
    write (g, juce::String (number), r, font (13, true), words, Justification::centred);
    if (keys) focus (g, area, edge);
}

} // namespace poljin::looks
