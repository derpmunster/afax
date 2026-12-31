// Look A of the three sketches of phase 1, which Eetu picked: a board of planks with painted metal boxes on it.
// The knob, the menu and the speaker began in Takatalvi's window at 38f3e2b.
#include "Style.h"
#include "PedalArt.h"
#include <cmath>

namespace poljin::ui {

using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::Path;
using Area = juce::Rectangle<float>;
using P = juce::Point<float>;

namespace {

constexpr float turnFrom = juce::MathConstants<float>::pi * 1.25f, turnAll = juce::MathConstants<float>::pi * 1.5f;
constexpr float boxSide = 4; ///< what is seen of the lower side of a box
const Colour faded { 0xffcfcac2 };

struct Coat { juce::uint32 coat, print, words, cap; };
constexpr Coat coats[] {
    { 0xff6b5442, 0xffa58a6c, 0xfffff4e2, 0xff2b2019 }, // Routa: earth
    { 0xff1d4a78, 0xff6fa3cf, 0xfff4f8fc, 0xfff2e9d8 }, // Paine: deep water
    { 0xffb23a2c, 0xfff0a48c, 0xfffff5ee, 0xff2a1210 }, // Isku: red
    { 0xffb4d9e8, 0xff2d6f94, 0xff0d2a3a, 0xff14394d }, // Pakkanen: ice
    { 0xffd5702a, 0xff5b2310, 0xff2a0f05, 0xff2a1a14 }, // Ahjo: glowing iron
    { 0xff8fa35c, 0xff3f4f22, 0xff182007, 0xff26301a }, // Halla: meadow
    { 0xff13404c, 0xff7fc0cc, 0xffeefafc, 0xffd8e6e8 }, // Railo: ice wall
    { 0xffdcd5ea, 0xff6a57a0, 0xff231a3d, 0xff3a2e5e }, // Kide: violet ice
    { 0xff0f6b6b, 0xff8fd3cb, 0xfff1fffd, 0xfff0e8d6 }, // Avanto: black water
    { 0xffc3cad1, 0xff55626f, 0xff18202a, 0xff2d3742 }, // Tuisku: blown snow
    { 0xff4b3a86, 0xff8fe0b4, 0xfff6f2ff, 0xfff0ecfa }, // Revontuli: night sky
    { 0xff232f52, 0xffa9b8e6, 0xfff2f5ff, 0xffe6e9f4 }, // Napa: midwinter
    { 0xffe2ae38, 0xff6a4209, 0xff2c1a02, 0xff33200a }, // Kaiku: autumn hill
    { 0xff93aba4, 0xff2f4a45, 0xff10201d, 0xff24403b }, // Usva: mist
    { 0xff3a3432, 0xffd9a15a, 0xfffff6ea, 0xffe9ddc8 }, // Höyry: soot and brass
    { 0xff3a6272, 0xffd3eef4, 0xfff4fcff, 0xfff0f6f6 }, // Järvenjää: the lake under the ice
    { 0xff14162a, 0xffd3dcfa, 0xfff4f1ff, 0xffc6cbee }, // Kaamos: polar night, and one lit window
    { 0xffecdcb8, 0xff7d4a20, 0xff2a1808, 0xff5e3417 }, // Kantele: birch
};
static_assert (std::size (coats) == static_cast<std::size_t> (kNumPedalTypes));

Area disc (P c, float d) { return Area (d, d).withCentre (c); }

/** Kaamos stays night there. */
Colour behindPrint (const Paint& s, PedalType t) { return s.coat.interpolatedWith (s.print, t == PedalType::Kaamos ? 0.09f : 0.28f); }

void chevron (Graphics& g, P c, Colour colour)
{
    Path p;
    p.addTriangle (c.x - 4.5f, c.y - 2.5f, c.x + 4.5f, c.y - 2.5f, c.x, c.y + 3.0f);
    g.setColour (colour);
    g.fillPath (p);
}

void planks (Graphics& g, Area a)
{
    constexpr float tall = 67;
    g.setColour (Colour (0xff3d2415));
    g.fillRect (a);
    juce::Random r (7);
    for (float y = a.getY(); y < a.getBottom(); y += tall)
    {
        const auto plank = Area (a.getX(), y, a.getWidth(), tall - 3).getIntersection (a);
        g.setColour (Colour (0xff8a5a36).interpolatedWith (Colour (0xff9c6a42), r.nextFloat() * 0.7f));
        g.fillRect (plank);
        const Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (plank.getSmallestIntegerContainer());
        Path lines;
        for (int i = 0; i < 4; ++i)
        {
            const float y0 = plank.getY() + tall * (0.12f + 0.23f * static_cast<float> (i)), bow = r.nextFloat() * 5 + 2, at = a.getWidth() * r.nextFloat();
            for (float x = 0; x <= a.getWidth() + 24; x += 24)
            {
                const P p { a.getX() + x, y0 + bow * std::exp (-(x - at) * (x - at) / 16000.0f) + std::sin (x / 170 + static_cast<float> (i)) };
                if (x <= 0) lines.startNewSubPath (p); else lines.lineTo (p);
            }
        }
        g.setColour (Colour (0xff7a4d2c));
        g.strokePath (lines, juce::PathStrokeType (1.2f));
    }
}

void wood (Graphics& g, Area a, Still* still)
{
    if (still != nullptr) still->draw (g, a, {}, [&] (Graphics& on) { planks (on, a); });
    else planks (g, a);
}

/** A box seen from above, with its lower side. */
void box (Graphics& g, Area a, float corner, Colour coat)
{
    g.setColour (coat.darker (0.55f));
    g.fillRoundedRectangle (a, corner);
    g.setColour (coat);
    g.fillRoundedRectangle (a.withTrimmedBottom (boxSide), corner);
}

bool touches (const Graphics& g, Area a) { return g.clipRegionIntersects (a.getSmallestIntegerContainer()); }

/** True if one of its straight parts is to be drawn. The area round all of them is the whole board. */
bool touches (const Graphics& g, const Path& p, float width)
{
    for (juce::PathFlatteningIterator i (p); i.next();)
        if (touches (g, Area (P (i.x1, i.y1), P (i.x2, i.y2)).expanded (width))) return true;
    return false;
}

} // namespace

Paint paintOf (const Ground& ground)
{
    Paint s;
    if (ground.pedal)
    {
        const auto& c = coats[static_cast<std::size_t> (*ground.pedal)];
        s = { Colour (c.coat), Colour (c.print), Colour (c.words), Colour (c.cap), Colour (c.cap).getPerceivedBrightness() > 0.5f ? Colour (0xff1b1b1f) : Colour (0xfffffaf0), {} };
    }
    else
        s = { ground.on == Stand::Bar ? colours::felt : Colour (0xff2b2a2c), colours::brass, colours::light, colours::brass, Colour (0xff1d1a14), {} };
    if (! ground.lit) // all are dark then, so that one glance is enough
    {
        const auto fade = [] (Colour c, float most) { return c.withMultipliedSaturation (0.35f).withBrightness (juce::jmin (c.getBrightness() * 0.55f, most)); };
        s = { fade (s.coat, 0.27f), fade (s.print, 0.5f), faded, Colour (0xff3a3836), faded, {} };
    }
    s.well = s.coat.interpolatedWith (Colour (0xff0c0a09), 0.82f);
    return s;
}

namespace draw {

//============================================================================== the board
void bar (Graphics& g, Area area)
{
    g.setColour (colours::felt);
    g.fillRect (area);
    write (g, "POLJIN", area.withTrimmedLeft (24), font (17, true).withExtraKerningFactor (0.18f), colours::light);
}

void strip (Graphics& g, Area area)
{
    g.setColour (colours::deep);
    g.fillRect (area);
}

void plate (Graphics& g, Area middleOf, const juce::String& words, float size)
{
    const auto f = font (size);
    const auto a = Area (juce::GlyphArrangement::getStringWidth (f, words) + 14, size + 7).withCentre (middleOf.getCentre());
    g.setColour (colours::felt);
    g.fillRoundedRectangle (a, 3);
    write (g, words, a, f, colours::light, Justification::centred);
}

void board (Graphics& g, const BoardView& v)
{
    wood (g, v.area.withBottom (v.shelf.getY()), v.wood);
    if (touches (g, v.signal, 8))
    {
        g.setColour (colours::deep);
        g.strokePath (v.signal.createPathWithRoundedCorners (8), juce::PathStrokeType (7));
    }
    for (const auto& [c, words] : { std::pair { v.input, "Input" }, { v.output, "Output" } })
    {
        if (! touches (g, Area (60, 100).withCentre (c))) continue;
        g.setColour (colours::deep);
        g.fillEllipse (disc (c, 24));
        g.setColour (Colour (0xffd8d5cf));
        g.fillEllipse (disc (c, 16));
        g.setColour (colours::deep);
        g.fillEllipse (disc (c, 7));
        const auto label = Area (48, 19).withCentre (c + P (0, 27));
        g.setColour (colours::felt);
        g.fillRoundedRectangle (label, 3);
        write (g, words, label, font (13), colours::light, Justification::centred);
    }
    if (v.landing) { g.setColour (colours::light); g.drawRoundedRectangle (*v.landing, 11, 3); }
    g.setColour (colours::felt);
    g.fillRect (v.shelf);
    g.setColour (v.overShelf ? colours::light : colours::line);
    g.fillRect (v.shelf.withHeight (3));
    g.setColour (colours::line);
    g.fillRect (v.divider, v.shelf.getY() + 34, 1.5f, v.shelf.getHeight() - 44);
}

void tile (Graphics& g, const TileView& v)
{
    const auto s = paintOf (v.ground);
    box (g, v.area, v.ground.pedal ? 11.0f : 4.0f, s.coat);
    if (v.ground.pedal)
    {
        juce::String key = v.ground.lit ? "1" : "0";
        for (const auto id : printKnobs (*v.ground.pedal)) key << ' ' << juce::roundToInt (v.value (id) * 250.0f);
        const auto back = behindPrint (s, *v.ground.pedal);
        g.setColour (back);
        g.fillRect (v.picture);
        v.print->draw (g, v.picture, key, [&] (Graphics& on) { drawPrint (on, *v.ground.pedal, v.picture, s.print, back, v.value); });
        if (! v.ground.lit) plate (g, v.picture, "Off", 13);
    }
    else if (v.ground.lit)
    {
        g.setColour (s.print);
        g.fillRoundedRectangle (Area (6, 6, v.area.getWidth() - 42, 25), 2);
    }
    else
    {
        g.setColour (s.words);
        g.drawRoundedRectangle (Area (6, 6, v.area.getWidth() - 42, 25).reduced (0.6f), 2, 1.2f);
    }
    write (g, v.name, v.nameArea, font (17, true), v.ground.pedal ? s.words : s.capWords);
    write (g, v.kind, v.kindArea, font (13), s.words);
}

/** Two lines, a dark one and a light one, so that it is seen on the wood and on every paint. */
void tileFrame (Graphics& g, const TileView& v)
{
    if (! v.lifted && ! v.chosen) return;
    const float corner = v.ground.pedal ? 11.0f : 4.0f, width = v.lifted || v.keys ? 3.0f : 1.5f;
    g.setColour (colours::deep);
    g.drawRoundedRectangle (v.area.reduced (width * 0.5f + 0.75f), corner, width + 1.5f);
    g.setColour (colours::light);
    g.drawRoundedRectangle (v.area.reduced (width * 0.5f), corner, width);
}

/** A small box, and a second one behind it if both are on the shelf. */
void card (Graphics& g, const CardView& v)
{
    const auto s = paintOf ({ Stand::Pedal, v.type, true });
    const auto a = v.area.withTrimmedTop (4).withTrimmedRight (4);
    const auto picture = a.withTrimmedBottom (20);
    constexpr float corner = 6;
    if (v.left == 2) { g.setColour (s.coat.interpolatedWith (colours::light, 0.35f)); g.fillRoundedRectangle (a.translated (4, -4), corner); }
    if (v.left > 0)
    {
        g.setColour (colours::felt); // keeps the two apart
        g.fillRoundedRectangle (a.translated (1.5f, -1.5f), corner);
        Path shape;
        shape.addRoundedRectangle (a, corner);
        g.setColour (s.coat);
        g.fillPath (shape);
        const Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);
        const auto back = behindPrint (s, v.type);
        g.setColour (back);
        g.fillRect (picture);
        v.print->draw (g, picture, {}, [&] (Graphics& on) { drawPrint (on, v.type, picture, s.print, back, {}); });
    }
    else
    {
        g.setColour (colours::edge);
        g.drawRoundedRectangle (a.reduced (0.75f), corner, 1.5f);
        write (g, "In use", picture.translated (0, 3), font (13), colours::dim, Justification::centred);
    }
    write (g, text (pedalInfo (v.type).name), a.withTop (picture.getBottom()), font (13, true), v.left > 0 ? s.words : colours::dim, Justification::centred);
    if (v.chosen || v.over)
    {
        const float width = v.chosen ? 3.0f : 1.5f;
        g.setColour (colours::light);
        g.drawRoundedRectangle (a.reduced (width * 0.5f), corner, width);
    }
}

//============================================================================== controls
void knob (Graphics& g, const KnobView& v)
{
    const auto s = paintOf (v.ground);
    const auto c = v.ring.getCentre();
    const float r = v.ring.getWidth() * 0.5f, k = juce::jmax (1.0f, r / 23.0f); // a big one is the same drawing, larger
    const bool empty = v.ground.on == Stand::Bar && v.dim;                      // a quick knob that moves nothing has no cap
    g.setColour (empty ? colours::dim : s.words);
    for (int i = 0; i <= 10; ++i) // the printed scale
    {
        const float a = turnFrom + turnAll * static_cast<float> (i) / 10;
        g.drawLine ({ c.getPointOnCircumference (r - 0.5f, a), c.getPointOnCircumference (r - (i % 5 == 0 ? 3.6f : 2.6f) * k, a) }, (i % 5 == 0 ? 1.8f : 1.0f) * k);
    }
    const float at = turnFrom + turnAll * v.part;
    if (v.hasRest && std::abs (v.part - v.rest) > 0.002f)
    {
        const float rest = turnFrom + turnAll * v.rest;
        Path moved;
        moved.addCentredArc (c.x, c.y, r - 2.2f * k, r - 2.2f * k, 0, juce::jmin (rest, at), juce::jmax (rest, at), true);
        g.setColour (empty ? colours::dim : colours::lamp);
        g.strokePath (moved, juce::PathStrokeType (3.2f * k));
    }
    const auto cap = disc (c, 2 * r - 8.5f * k);
    const auto on = empty ? colours::dim : s.capWords;
    g.setColour (empty ? colours::edge : s.cap);
    if (empty) g.drawEllipse (cap.reduced (0.75f), 1.5f); else g.fillEllipse (cap);
    g.setColour (on);
    g.drawLine ({ c.getPointOnCircumference (r - 4.2f * k, at), c.getPointOnCircumference (r - 6.8f * k, at) }, 4.0f * k);
    write (g, v.value, v.ring, font (k > 1.2f ? 18.0f : 13.0f, true), on, Justification::centred);
    write (g, v.name, v.nameArea, font (v.nameSize, k > 1.2f), empty ? colours::dim : s.words, Justification::centred);
    if (v.busy) { g.setColour (empty ? colours::dim : s.words); g.drawEllipse (disc (c, 2 * r - 7 * k), 1.6f); }
    if (v.keys) drawFocusRing (g, v.area, 4, s.words);
}

/** A foot switch. On, it is metal with a lit lamp in it; off, only its ring is left. */
void lamp (Graphics& g, const Ground& ground, Area a, bool lit, bool over, bool keys)
{
    const auto c = a.getCentre();
    const auto metal = Colour (over ? 0xffffffff : 0xffc9c6c0);
    g.setColour (Colour (0xff1a1614));
    g.fillEllipse (disc (c, 23));
    g.setColour (metal);
    if (lit)
    {
        g.fillEllipse (disc (c, 20));
        g.setColour (Colour (0xff1a1614));
        g.fillEllipse (disc (c, 13));
        g.setColour (Colour (0xffff5a36));
        g.fillEllipse (disc (c, 9.5f));
    }
    else
        g.drawEllipse (disc (c, 18.5f), 1.5f);
    if (keys) drawFocusRing (g, a, 4, paintOf (ground).words);
}

void menu (Graphics& g, const MenuView& v)
{
    const auto s = paintOf (v.ground);
    const auto a = v.area.reduced (0.75f);
    const auto words = v.dim ? Colour (0xffb9b2a8) : Colour (0xfffffaf0);
    g.setColour (v.down ? colours::raised : s.well);
    g.fillRoundedRectangle (a, 4);
    g.setColour (v.over ? words : v.ground.on == Stand::Bar ? colours::edge : s.well);
    g.drawRoundedRectangle (a, 4, 1.2f);
    if (v.caption.isNotEmpty()) write (g, v.caption, v.area.withWidth (22), font (13, true), words, Justification::centred);
    if (v.list)
    {
        chevron (g, { a.getRight() - 9.5f, a.getCentreY() }, words);
        write (g, v.text, v.area.withTrimmedLeft (v.caption.isEmpty() ? 7.0f : 24.0f).withTrimmedRight (14), font (13), words);
    }
    else
    {
        auto in = v.area.withTrimmedBottom (4);
        if (v.caption.isNotEmpty()) in = in.withTrimmedLeft (22).withTrimmedRight (4);
        const float n = static_cast<float> (v.places);
        float x = in.getCentreX() - (n * 9 + (n - 1) * 4) * 0.5f;
        for (int i = 0; i < v.places; ++i, x += 13)
        {
            const bool here = i == v.place;
            g.setColour (! here ? Colour (0xff8d857c) : v.dim ? words : colours::lamp);
            g.fillRect (x, a.getBottom() - (here ? 5.0f : 4.0f), 9.0f, here ? 3.0f : 1.4f);
        }
        write (g, v.text, in, font (13), words, Justification::centred);
    }
    if (v.keys) drawFocusRing (g, v.area, 4, words);
}

void level (Graphics& g, const LevelView& v)
{
    const auto words = v.dim ? Colour (0xffb9b2a8) : colours::light;
    write (g, v.name, v.nameArea, font (13), words);
    write (g, v.value, v.valueArea, font (13), words, Justification::centredRight);
    g.setColour (colours::edge);
    g.fillRect (v.track);
    const float x = v.track.getX() + v.track.getWidth() * v.part;
    g.setColour (words);
    g.fillRect (v.track.withRight (x));
    const auto handle = Area (8, 16).withCentre ({ x, v.track.getCentreY() });
    g.setColour (v.over ? Colour (0xffffffff) : v.dim ? Colour (0xff8f877c) : colours::brass);
    g.fillRoundedRectangle (handle, 2);
    g.setColour (colours::deep);
    g.drawRoundedRectangle (handle, 2, 1.4f);
    if (v.keys) drawFocusRing (g, v.area, 4, words);
}

/** Half a speaker seen from above: the middle of the cone on the left, its edge on the right, the room below. */
void speaker (Graphics& g, const SpeakerView& v)
{
    const auto a = v.area;
    const float front = v.travel.getY() - 13, left = v.travel.getX(), right = v.travel.getRight();
    g.setColour (v.dim ? Colour (0xff6d6257) : Colour (0xffb99b68)); // the floor in front of it
    g.fillRect (a);
    g.setColour (colours::deep);
    g.fillRect (a.withBottom (front + 3));
    if (v.words.isNotEmpty()) { write (g, v.words, a.withBottom (front).reduced (6, 0), font (13), colours::light, Justification::centred); return; }
    Path cone, cap;
    cone.startNewSubPath (a.getX(), front);
    cone.lineTo (a.getX(), a.getY() + 11);
    cone.lineTo (left + 10, a.getY() + 11);
    cone.lineTo (right - 6, front - 3);
    cone.lineTo (a.getRight(), front - 3);
    cone.lineTo (a.getRight(), front);
    cone.closeSubPath();
    g.setColour (v.dim ? Colour (0xff6d6257) : colours::brass);
    g.fillPath (cone);
    cap.startNewSubPath (a.getX(), a.getY() + 11);
    cap.lineTo (left + 14, a.getY() + 11);
    cap.quadraticTo (left + 12, front - 7, a.getX(), front - 7);
    cap.closeSubPath();
    g.setColour (v.dim ? Colour (0xff4a4339) : Colour (0xff7a6a4c));
    g.fillPath (cap);
    g.setColour (v.dim ? Colour (0xff8f877c) : colours::brass); // its back, open or closed
    for (float x = a.getX(); x < a.getRight(); x += v.openBack ? 12.0f : a.getWidth())
        g.fillRect (Area (x, a.getY(), v.openBack ? 7.0f : a.getWidth(), 3).getIntersection (a));
}

void mic (Graphics& g, Area area, int number, bool dim, bool busy, bool keys)
{
    const auto r = area.withSizeKeepingCentre (18, 18);
    const bool dark = number == 1 && ! dim && ! busy;
    g.setColour (dim ? Colour (0xffa08a64) : busy ? colours::lamp : dark ? colours::deep : colours::light);
    g.fillEllipse (r);
    g.setColour (colours::deep);
    g.drawEllipse (r.reduced (0.8f), 1.6f);
    write (g, juce::String (number), r, font (13, true), dark ? colours::light : colours::deep, Justification::centred);
    if (keys) drawFocusRing (g, area, 4, colours::deep);
}

/** One that can't be pressed now is flat. */
void button (Graphics& g, Area a, const juce::String& words, bool enabled, bool over, bool down, bool keys)
{
    if (enabled)
    {
        g.setColour (down ? colours::pressed : colours::raised);
        g.fillRoundedRectangle (a, 4);
    }
    write (g, words, a, font (13, true), ! enabled ? Colour (0xffa58a70) : over ? Colour (0xffffffff) : colours::light, Justification::centred);
    if (keys) drawFocusRing (g, a, 4, colours::light);
}

//============================================================================== boards and versions
/** One that can't be pressed now is flat, as a word is. */
void mark (Graphics& g, Area a, Mark m, bool enabled, bool over, bool down, bool keys)
{
    button (g, a, {}, enabled, over, down, keys);
    const auto c = a.getCentre();
    const float to = m == Mark::Left || m == Mark::Undo ? -1.0f : 1.0f;
    Path p;
    if (m == Mark::Left || m == Mark::Right)
    {
        p.startNewSubPath (c.x - 2.5f * to, c.y - 5);
        p.lineTo (c.x + 2.5f * to, c.y);
        p.lineTo (c.x - 2.5f * to, c.y + 5);
    }
    else
    {
        p.startNewSubPath (c.x + 3 * to, c.y - 7.5f);
        p.lineTo (c.x + 7 * to, c.y - 3.5f);
        p.lineTo (c.x + 3 * to, c.y + 0.5f);
        p.startNewSubPath (c.x + 6.5f * to, c.y - 3.5f);
        p.lineTo (c.x - 2 * to, c.y - 3.5f);
        p.cubicTo (c.x - 8.5f * to, c.y - 3.5f, c.x - 8.5f * to, c.y + 6, c.x - 2 * to, c.y + 6);
        p.lineTo (c.x + 2 * to, c.y + 6);
    }
    g.setColour (! enabled ? Colour (0xffa58a70) : over ? Colour (0xffffffff) : colours::light);
    g.strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

/** Full, with a frame, or only a number. */
void version (Graphics& g, Area a, int number, bool here, bool used, bool over, bool keys)
{
    g.setColour (here ? colours::brass : used ? colours::raised : colours::felt);
    g.fillRoundedRectangle (a, 4);
    if (used && ! here) { g.setColour (colours::brass); g.drawRoundedRectangle (a.reduced (0.6f), 4, 1.2f); }
    if (here) { g.setColour (colours::deep); g.fillRect (a.reduced (7, 0).withTop (a.getBottom() - 5).withHeight (2)); }
    write (g, juce::String (number), a, font (13, true), here ? colours::deep : over ? Colour (0xffffffff) : used ? colours::light : colours::dim, Justification::centred);
    if (keys) drawFocusRing (g, a, 4, here ? colours::deep : colours::light);
}

void boardName (Graphics& g, const NameView& v)
{
    g.setColour (v.down || v.open ? colours::pressed : colours::raised);
    g.fillRoundedRectangle (v.area, 4);
    const auto words = v.over ? Colour (0xffffffff) : colours::light;
    chevron (g, { v.area.getRight() - 13, v.area.getCentreY() }, words);
    auto in = v.area.withTrimmedLeft (11).withTrimmedRight (24);
    if (v.edited)
    {
        const auto f = font (13);
        write (g, "edited", in.removeFromRight (juce::GlyphArrangement::getStringWidth (f, "edited") + 1), f, colours::soft);
        in.removeFromRight (6);
    }
    write (g, v.name, in, font (13, true), words);
    if (v.keys) drawFocusRing (g, v.area, 4, colours::light);
}

void row (Graphics& g, const RowView& v)
{
    if (v.chosen)
    {
        g.setColour (colours::pressed);
        g.fillRoundedRectangle (v.area.reduced (0, 1), 4);
        if (v.keys) drawFocusRing (g, v.area.reduced (0, 1), 4, colours::light);
    }
    auto in = v.area.reduced (10, 0);
    if (v.use.isEmpty() && v.where.isEmpty()) { write (g, v.name, in, font (14, v.chosen), v.chosen ? colours::light : colours::soft); return; }
    const auto before = in.removeFromLeft (16);
    if (v.heard)
    {
        Path p; // as on a button that plays
        const auto c = before.getCentre();
        p.addTriangle (c.x - 7, c.y - 5.5f, c.x + 3, c.y, c.x - 7, c.y + 5.5f);
        g.setColour (colours::lamp);
        g.fillPath (p);
    }
    write (g, v.name, in.removeFromLeft (200), font (14, true), colours::light);
    in.removeFromLeft (10);
    write (g, v.where, in.removeFromRight (128), font (13), colours::soft, Justification::centredRight);
    in.removeFromRight (10);
    write (g, v.use, in, font (13), colours::soft);
}

void sheet (Graphics& g, Area a)
{
    g.setColour (colours::felt);
    g.fillRoundedRectangle (a.reduced (0.5f), 4);
    g.setColour (colours::brass);
    g.drawRoundedRectangle (a.reduced (1), 4, 2);
}

//============================================================================== the tuner and the input step
static Area scaleOf (Area area) { return Area (900, 90).withCentre ({ area.getCentreX(), 430 }); }
juce::Rectangle<int> tunerStrip (Area area) { return scaleOf (area).expanded (16, 14).getSmallestIntegerContainer(); }

/** To be read from two meters: the note, a scale with a needle, and words. In tune, the box in the middle fills, a check mark stands by
    the words and the needle is as wide as the box, so that nobody has to tell colors apart. */
void tuner (Graphics& g, const TunerView& v)
{
    wood (g, v.area, v.wood);
    const auto body = v.area.reduced (24, 8).withHeight (juce::jmin (v.area.getHeight() - 16, 660.0f));
    const auto coat = Colour (0xff2b2a2c);
    box (g, body, 4, coat);
    const auto c = v.area.getCentre();
    write (g, v.silence, v.area.withHeight (28).translated (0, 22).reduced (140, 0), font (18), colours::soft, Justification::centred);

    if (v.playing)
    {
        const auto big = font (250, true), small = font (80, true);
        const auto octave = juce::String (v.octave);
        const float w = juce::GlyphArrangement::getStringWidth (big, v.note) + 4, o = juce::GlyphArrangement::getStringWidth (small, octave) + 4;
        const Area note { c.x - w * 0.5f, 70, w, 270 }; // the letter stays in the middle, whatever the octave
        write (g, v.note, note, big, colours::light, Justification::centred);
        write (g, octave, { note.getRight() + 10, 230, o, 90 }, small, colours::soft);
    }
    else
        write (g, "Play one string", { c.x - 400, 150, 800, 90 }, font (64, true), colours::light, Justification::centred);

    const auto scale = scaleOf (v.area);
    const auto at = [&] (float cents) { return scale.getCentreX() + cents / 50 * scale.getWidth() * 0.5f; };
    const auto middle = scale.withLeft (at (-3)).withRight (at (3)).expanded (0, 10);
    g.setColour (colours::deep);
    g.fillRoundedRectangle (scale.expanded (12, 0), 4);
    g.setColour (colours::brass);
    for (int cents = -50; cents <= 50; cents += 10)
        if (cents != 0)
            g.fillRect (Area (3, cents % 50 == 0 ? 50.0f : 26.0f).withCentre ({ at (static_cast<float> (cents)), scale.getCentreY() }));
    const bool good = v.playing && v.inTune;
    g.setColour (good ? colours::tuned : colours::deep);
    g.fillRoundedRectangle (middle, 4);
    g.setColour (v.playing ? colours::light : colours::dim);
    g.drawRoundedRectangle (middle, 4, good ? 5.0f : 3.0f);
    if (v.playing && ! good)
    {
        g.setColour (colours::lamp);
        g.fillRoundedRectangle (Area (14, scale.getHeight()).withCentre ({ at (v.cents), scale.getCentreY() }), 4);
    }
    for (const auto& [words, cents] : { std::pair { "Flat", -46.0f }, { "Sharp", 46.0f } })
        write (g, words, Area (120, 26).withCentre ({ at (cents), scale.getBottom() + 24 }), font (20), colours::soft, Justification::centred);

    if (! v.playing) return;
    const auto f = font (52, true);
    const float needed = juce::GlyphArrangement::getStringWidth (f, v.words) + 4, mark = good ? 70.0f : 0.0f;
    const Area words { c.x - (needed + mark) * 0.5f + mark, 530, needed, 70 };
    write (g, v.words, words, f, colours::light);
    if (good)
    {
        Path check;
        const float x = words.getX() - mark + 4, y = words.getCentreY();
        check.startNewSubPath (x, y + 2);
        check.lineTo (x + 16, y + 18);
        check.lineTo (x + 46, y - 18);
        g.setColour (colours::tuned);
        g.strokePath (check, juce::PathStrokeType (9, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
}

void step (Graphics& g, const StepView& v)
{
    sheet (g, v.area);
    auto in = v.area.reduced (18, 12);
    write (g, v.title, in.removeFromTop (26), font (17, true), colours::light);
    write (g, v.words, in.removeFromTop (24), font (14), colours::soft);
    if (! v.progress) return;
    const auto track = in.removeFromTop (22).withSizeKeepingCentre (in.getWidth(), 8);
    g.setColour (colours::edge);
    g.fillRect (track);
    g.setColour (colours::lamp);
    g.fillRect (track.withWidth (track.getWidth() * juce::jlimit (0.0f, 1.0f, *v.progress)));
}

} // namespace draw
} // namespace poljin::ui
