// From Takatalvi's ui/PedalArt.cpp at 38f3e2b, changed for Poljin.
#include "PedalArt.h"
#include <tuple>

namespace poljin::ui {

using juce::Path;
using juce::Point;
using P = Point<float>;

namespace {

constexpr float w = 144.0f, h = 62.0f; // every picture is drawn on this sheet
constexpr float tau = juce::MathConstants<float>::twoPi;

/** Collects lines by how bright they are, so that a picture is a few strokes and not hundreds. */
struct Ink
{
    juce::Graphics& g;
    juce::Colour colour, ground;
    float thicker = 1; ///< on a small card a thin line would be lost

    void stroke (const Path& p, float width, float alpha) const
    {
        g.setColour (ground.interpolatedWith (colour, alpha));
        g.strokePath (p, { width * thicker, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    void fill (const Path& p, float alpha) const
    {
        g.setColour (ground.interpolatedWith (colour, alpha));
        g.fillPath (p);
    }
};

void line (Path& p, P a, P b) { p.startNewSubPath (a); p.lineTo (b); }

template <typename F>
void curve (Path& p, float from, float to, float step, F&& y)
{
    bool first = true;
    for (float x = from; x <= to + 0.01f; x += step)
    {
        const P q { x, y (x) };
        if (std::exchange (first, false)) p.startNewSubPath (q); else p.lineTo (q);
    }
}

/** A crack: from a to b with sharp turns. */
void crack (Path& p, juce::Random& r, P a, P b, int turns, float wild)
{
    p.startNewSubPath (a);
    const auto d = b - a;
    const P n { -d.y, d.x };
    for (int i = 1; i < turns; ++i)
        p.lineTo (a + d * ((static_cast<float> (i) + (r.nextFloat() - 0.5f) * 0.6f) / static_cast<float> (turns)) + n * ((r.nextFloat() - 0.5f) * wild));
    p.lineTo (b);
}

/** Ground frost: the earth splits into plates. */
void routa (const Ink& ink)
{
    juce::Random r (4);
    P grid[4][9];
    for (int row = 0; row < 4; ++row)
        for (int i = 0; i < 9; ++i)
        {
            const float depth = static_cast<float> (row) / 3.0f, y = 17.0f + 46.0f * depth * depth * 0.55f + 20.0f * depth;
            grid[row][i] = { 72.0f + (static_cast<float> (i) - 4.0f + (row % 2 != 0 ? 0.5f : 0.0f)) * (15.0f + 13.0f * depth) + (r.nextFloat() - 0.5f) * 8.0f, y + (row == 0 ? 0.0f : (r.nextFloat() - 0.5f) * 7.0f) };
        }
    Path fine, wide;
    line (wide, { 0, 17 }, { w, 17 });
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 9; ++i)
        {
            crack (row == 0 ? fine : wide, r, grid[row][i], grid[row + 1][i], 3, 0.25f);
            if (row > 0 && i < 8) crack (fine, r, grid[row][i], grid[row][i + 1], 3, 0.2f);
        }
    ink.stroke (fine, 0.8f, 0.55f);
    ink.stroke (wide, 1.3f, 0.75f);
}

/** Strike: splinters fly from one point. */
void isku (const Ink& ink)
{
    juce::Random r (9);
    const P c { 56, 34 };
    Path bright, dull;
    for (int i = 0; i < 30; ++i)
    {
        const float a = tau * (static_cast<float> (i) + 0.7f * r.nextFloat()) / 30.0f, inner = 7.0f + 5.0f * r.nextFloat(), outer = inner + 8.0f + 62.0f * r.nextFloat() * r.nextFloat(), half = 0.018f + 0.02f * r.nextFloat();
        Path& p = i % 3 == 0 ? bright : dull;
        p.addTriangle (c.getPointOnCircumference (inner, a - half * 2.4f), c.getPointOnCircumference (inner, a + half * 2.4f), c.getPointOnCircumference (outer, a));
    }
    ink.fill (dull, 0.45f);
    ink.fill (bright, 0.9f);
}

/** Forge: flames and sparks. */
void ahjo (const Ink& ink)
{
    juce::Random r (21);
    Path flames, inner, sparks;
    for (int i = 0; i < 11; ++i)
    {
        const float x = 6.0f + 13.2f * static_cast<float> (i), tall = 20.0f + 26.0f * std::exp (-(x - 72) * (x - 72) / 1500.0f) * (0.7f + 0.5f * r.nextFloat()), lean = (r.nextFloat() - 0.5f) * 14.0f;
        for (const float k : { 1.0f, 0.55f })
        {
            Path& p = k > 0.9f ? flames : inner;
            p.startNewSubPath (x - 8.0f * k, h + 2);
            p.cubicTo (x - 11.0f * k, h - tall * k * 0.45f, x + (2.0f + lean) * k, h - tall * k * 0.55f, x + lean * k, h - tall * k);
            p.cubicTo (x + (9.0f + lean) * k, h - tall * k * 0.55f, x + 11.0f * k, h - tall * k * 0.35f, x + 8.0f * k, h + 2);
        }
    }
    for (int i = 0; i < 16; ++i)
        sparks.addEllipse (juce::Rectangle<float> (1.0f + 1.4f * r.nextFloat(), 1.0f + 1.4f * r.nextFloat()).withCentre ({ 14 + 116 * r.nextFloat(), 4 + 22 * r.nextFloat() }));
    ink.stroke (flames, 1.2f, 0.8f);
    ink.stroke (inner, 0.8f, 0.5f);
    ink.fill (sparks, 0.8f);
}

/** Night frost: grass, torn and white at the tips. */
void halla (const Ink& ink)
{
    juce::Random r (33);
    Path blades, frost;
    for (int i = 0; i < 46; ++i)
    {
        const float x = w * r.nextFloat(), tall = 14.0f + 36.0f * r.nextFloat(), lean = (r.nextFloat() - 0.35f) * 26.0f;
        const P tip { x + lean, h - tall };
        blades.startNewSubPath (x, h + 1);
        blades.quadraticTo (x + lean * 0.15f, h - tall * 0.7f, tip.x, tip.y);
        if (i % 2 == 0)
            for (int k = 0; k < 3; ++k)
            {
                const float t = 0.62f + 0.17f * static_cast<float> (k), u = 1 - t;
                const P q { u * u * x + 2 * u * t * (x + lean * 0.15f) + t * t * tip.x, u * u * (h + 1) + 2 * u * t * (h - tall * 0.7f) + t * t * tip.y };
                line (frost, q + P (-2.4f, -1.2f), q + P (2.4f, 1.2f));
            }
    }
    ink.stroke (blades, 0.9f, 0.55f);
    ink.stroke (frost, 1.1f, 0.95f);
}

/** A crack in the ice, dark, with white edges. */
void railo (const Ink& ink)
{
    const P upper[] { { -2, 40 }, { 18, 33 }, { 27, 37 }, { 46, 24 }, { 58, 28 }, { 74, 17 }, { 90, 23 }, { 104, 11 }, { 122, 16 }, { 146, 3 } };
    const P lower[] { { 146, 10 }, { 124, 26 }, { 106, 21 }, { 91, 35 }, { 76, 28 }, { 60, 41 }, { 45, 36 }, { 29, 49 }, { 16, 43 }, { -2, 51 } };
    Path gap;
    gap.startNewSubPath (upper[0]);
    for (const auto& p : upper) gap.lineTo (p);
    for (const auto& p : lower) gap.lineTo (p);
    gap.closeSubPath();
    ink.g.setColour (ink.ground.darker (0.7f));
    ink.g.fillPath (gap);
    juce::Random r (6);
    Path side, under;
    for (const auto& [a, b] : { std::pair<P, P> { { 46, 24 }, { 34, 4 } }, { { 90, 23 }, { 82, 3 } }, { { 60, 41 }, { 78, 60 } }, { { 106, 21 }, { 128, 44 } }, { { 29, 49 }, { 38, 62 } }, { { 34, 14 }, { 20, 8 } }, { { 118, 34 }, { 112, 54 } } })
        crack (side, r, a, b, 4, 0.3f);
    for (int i = 0; i < 9; ++i) // the wall of ice under the near edge
        line (under, upper[i] + P (3, 1.5f), upper[i] + P (3.5f, 7.5f));
    ink.stroke (side, 0.9f, 0.6f);
    ink.stroke (under, 0.7f, 0.4f);
    ink.stroke (gap, 1.4f, 0.95f);
}

/** A crystal of snow, too large for its frame. */
void kide (const Ink& ink)
{
    const P c { 72, 31 };
    Path main, small;
    for (int i = 0; i < 6; ++i)
    {
        const float a = tau * static_cast<float> (i) / 6.0f + 0.26f;
        const auto at = [&] (float d, float side) { return c.getPointOnCircumference (d, a).translated (std::cos (a) * side, std::sin (a) * side); };
        line (main, c, at (52, 0));
        for (const auto& [d, arm] : { std::pair { 15.0f, 7.0f }, { 24.0f, 12.0f }, { 34.0f, 9.0f }, { 43.0f, 5.0f } })
            for (const float s : { -1.0f, 1.0f })
                line (d < 20 ? main : small, at (d, 0), at (d + arm * 0.75f, s * arm));
        line (small, at (9, 0), c.getPointOnCircumference (9, a + tau / 6.0f));
    }
    ink.stroke (main, 1.4f, 0.9f);
    ink.stroke (small, 1.0f, 0.7f);
}

/** A hole in the ice, and the rings that leave it. */
void avanto (const Ink& ink)
{
    const P c { 72, 33 };
    Path rings, hole, chips;
    for (int i = 0; i < 5; ++i)
    {
        const float k = 1.45f + 0.42f * static_cast<float> (i);
        rings.addEllipse (juce::Rectangle<float> (52 * k, 21 * k).withCentre (c));
    }
    juce::Random r (14);
    for (int i = 0; i < 22; ++i)
    {
        const float a = tau * static_cast<float> (i) / 22.0f, k = 1.0f + 0.16f * (r.nextFloat() - 0.5f);
        const P q { c.x + 27 * k * std::cos (a), c.y + 11 * k * std::sin (a) };
        if (i == 0) hole.startNewSubPath (q); else hole.lineTo (q);
        if (i % 2 == 0 && std::sin (a) < 0) line (chips, q, q + P (0, 4.5f)); // the thickness of the ice on the far side
    }
    hole.closeSubPath();
    ink.stroke (rings, 0.8f, 0.42f);
    ink.g.setColour (ink.ground.darker (0.7f));
    ink.g.fillPath (hole);
    ink.stroke (hole, 1.5f, 0.95f);
    ink.stroke (chips, 0.8f, 0.6f);
}

/** Drifting snow: streaks in step, cut off again and again. */
void tuisku (const Ink& ink)
{
    juce::Random r (17);
    Path strong, weak;
    for (int row = 0; row < 12; ++row)
        for (int i = -1; i < 9; ++i)
        {
            const float x = static_cast<float> (i) * 18.0f + (row % 2 != 0 ? 5.0f : 0.0f) + 4.0f * r.nextFloat(), length = 5.0f + 8.0f * r.nextFloat();
            const auto y = [row] (float u) { return 5.0f * static_cast<float> (row) + 3.0f + 5.0f * std::sin (u / 27.0f + static_cast<float> (row) * 0.35f); };
            line ((row + i) % 3 == 0 ? strong : weak, { x, y (x) }, { x + length, y (x + length) });
        }
    ink.stroke (weak, 1.0f, 0.45f);
    ink.stroke (strong, 1.5f, 0.9f);
}

/** Northern lights: curtains that hang from a slow wave. */
void revontuli (const Ink& ink)
{
    for (int c = 0; c < 2; ++c)
    {
        const float o = static_cast<float> (c);
        const auto top = [o] (float x) { return 20.0f - 7.0f * o + (11.0f - 3.0f * o) * std::sin (x / (19.0f + 7.0f * o) + 1.1f + 2.2f * o); };
        Path hem, rays[3];
        for (float x = 1; x < w; x += 2.6f)
        {
            const float tall = 14.0f + 14.0f * (0.5f + 0.5f * std::sin (x / 7.3f + 3.0f * o)) + 8.0f * std::sin (x / 3.1f), y = top (x) + 24.0f;
            for (int k = 0; k < 3; ++k)
                line (rays[k], { x, y - tall * static_cast<float> (k) / 3.0f }, { x, y - tall * static_cast<float> (k + 1) / 3.0f });
        }
        curve (hem, 0, w, 3, [&] (float x) { return top (x) + 24.0f; });
        const float strength = c == 0 ? 1.0f : 0.45f;
        ink.stroke (rays[0], 1.1f, 0.65f * strength);
        ink.stroke (rays[1], 1.1f, 0.34f * strength);
        ink.stroke (rays[2], 1.1f, 0.14f * strength);
        ink.stroke (hem, 1.3f, 0.9f * strength);
    }
}

/** The pole: the stars turn round one that stands still. */
void napa (const Ink& ink)
{
    const P c { 72, 22 };
    juce::Random r (25);
    Path trails, faint, star;
    for (int i = 1; i < 17; ++i)
    {
        const float d = 5.0f * static_cast<float> (i);
        for (int k = 0; k < 3; ++k)
        {
            const float from = tau * r.nextFloat();
            (k == 0 ? trails : faint).addCentredArc (c.x, c.y, d, d, 0, from, from + 0.5f + 0.9f * r.nextFloat(), true);
        }
    }
    for (int i = 0; i < 4; ++i)
    {
        const float a = tau * static_cast<float> (i) / 4.0f;
        star.addTriangle (c.getPointOnCircumference (1.6f, a - tau / 4), c.getPointOnCircumference (1.6f, a + tau / 4), c.getPointOnCircumference (i % 2 == 0 ? 9.0f : 6.0f, a));
    }
    ink.stroke (faint, 0.8f, 0.4f);
    ink.stroke (trails, 1.2f, 0.85f);
    ink.fill (star, 1.0f);
}

/** Steam: a locomotive from the side, and what comes out of its chimney lies back over the train. */
void hoyry (const Ink& ink)
{
    constexpr float rail = 58.0f;
    // Small enough that a tile, which shows only the middle of the sheet, has both the wheels and the steam
    const juce::Graphics::ScopedSaveState state (ink.g);
    ink.g.addTransform (juce::AffineTransform::scale (0.6f).translated (0.4f * 72.0f, 0.4f * 31.0f));
    Path steam, thin;
    for (const auto& [x, y, r] : { std::tuple { 38.0f, 13.0f, 5.0f }, { 48.0f, 9.5f, 7.0f }, { 61.0f, 8.5f, 8.5f }, { 77.0f, 9.0f, 9.5f }, { 95.0f, 9.5f, 9.0f }, { 113.0f, 9.0f, 8.0f }, { 130.0f, 8.0f, 7.0f }, { 146.0f, 8.5f, 7.5f }, { 163.0f, 8.0f, 6.5f }, { 178.0f, 7.0f, 5.0f } })
        steam.addCentredArc (x, y, r, r * 0.72f, 0, -tau * 0.29f, tau * 0.29f, true);
    for (const float y : { 14.5f, 17.5f })
        curve (thin, y < 16 ? 46.0f : 60.0f, w + 50, 4, [y] (float x) { return y + 1.1f * std::sin (x / 6.5f + y); });
    ink.stroke (thin, 1.05f, 0.35f);
    ink.stroke (steam, 1.80f, 0.7f);

    Path body, fine, dark;
    body.addRoundedRectangle (28.0f, 26.0f, 56.0f, 17.0f, 3.0f);                                                 // the boiler
    body.startNewSubPath (32, 26); body.lineTo (30, 17); body.lineTo (40, 17); body.lineTo (38, 26);            // the chimney
    body.addCentredArc (55, 26, 5, 6, 0, -tau / 4, tau / 4, true);                                               // the dome
    body.startNewSubPath (84, 47); body.lineTo (84, 21); body.lineTo (81, 21); body.lineTo (107, 21); body.lineTo (104, 21); body.lineTo (104, 47); // the cab
    line (body, { 22, 47 }, { 107, 47 });
    body.startNewSubPath (26, 47); body.lineTo (16, rail - 1); body.lineTo (30, rail - 1);                       // the plough
    body.startNewSubPath (111, 47); body.lineTo (111, 30); body.lineTo (142, 30); body.lineTo (142, 47); body.closeSubPath(); // the tender
    dark.addRectangle (88.0f, 25.0f, 11.0f, 8.0f);                                                               // the window
    line (body, { 71, 26 }, { 71, 22 });                                                                         // the whistle
    for (const float x : { 44.0f, 64.0f, 76.0f }) line (fine, { x, 26 }, { x, 43 });
    line (fine, { 107, 45 }, { 111, 45 });
    line (fine, { -60, rail + 1 }, { w + 60, rail + 1 });
    for (float x = -60; x < w + 60; x += 9) line (fine, { x, rail + 3.4f }, { x + 4, rail + 3.4f });

    Path wheels, spokes;
    const auto wheel = [&] (float x, float r, int count)
    {
        const P c { x, rail - r };
        wheels.addEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (c));
        for (int i = 0; i < count; ++i) line (spokes, c, c.getPointOnCircumference (r, tau * (static_cast<float> (i) + 0.3f) / static_cast<float> (count)));
    };
    wheel (36, 4.5f, 4);
    for (const float x : { 55.0f, 73.0f, 91.0f }) wheel (x, 8.0f, 8);
    wheel (119, 4.5f, 4);
    wheel (134, 4.5f, 4);
    ink.g.setColour (ink.ground);
    ink.g.fillPath (wheels);
    ink.stroke (spokes, 0.90f, 0.45f);
    ink.stroke (fine, 1.20f, 0.5f);
    ink.fill (dark, 0.55f);
    ink.stroke (body, 1.95f, 0.95f);
    ink.stroke (wheels, 1.80f, 0.9f);
    Path rod;
    line (rod, { 40, 50 }, { 91, 52.5f });
    ink.stroke (rod, 2.55f, 1.0f);
}

/** Lake ice: a crack runs in from the far shore, branches, and the blow goes out over the ice in rings. */
void jarvenjaa (const Ink& ink)
{
    juce::Random r (8);
    const P c { 66, 36 };
    Path shore, rings, wide, fine;
    shore.startNewSubPath (0, 23);
    for (float x = 0; x < w; x += 4.5f) // firs on the far shore
    {
        const float tall = 3.0f + 5.5f * r.nextFloat() + 2.0f * std::sin (x / 17.0f);
        shore.lineTo (x + 2.2f, 22 - tall);
        shore.lineTo (x + 4.5f, 21);
    }
    shore.lineTo (w, 23);
    shore.closeSubPath();
    for (int i = 0; i < 5; ++i)
    {
        const float k = 1.0f + 0.95f * static_cast<float> (i);
        rings.addEllipse (juce::Rectangle<float> (26 * k, 9 * k).withCentre (c));
    }
    for (const auto& [to, wild] : { std::pair { P (10, 64), 0.22f }, { P (92, 64), 0.25f }, { P (150, 50), 0.12f }, { P (-6, 34), 0.14f }, { P (104, 23), 0.22f }, { P (38, 23), 0.22f } })
        crack (wide, r, c, to, 6, wild);
    for (const auto& [a, b] : { std::pair { P (36, 48), P (48, 64) }, { P (112, 42), P (126, 62) }, { P (30, 34), P (12, 25) }, { P (80, 50), P (64, 64) }, { P (120, 43), P (140, 26) } })
        crack (fine, r, a, b, 4, 0.3f);
    ink.fill (shore, 0.8f);
    {
        const juce::Graphics::ScopedSaveState state (ink.g);
        ink.g.reduceClipRegion (0, 23, static_cast<int> (w), 60);
        ink.stroke (rings, 0.8f, 0.4f);
    }
    ink.stroke (fine, 0.9f, 0.7f);
    ink.stroke (wide, 1.6f, 1.0f);
}

/** Polar night: at noon there is a paler edge over the fells and no sun, and somebody is at home. */
void kaamos (const Ink& ink)
{
    juce::Random r (31);
    Path small, large, noon, fells, moon;
    for (int i = 0; i < 46; ++i)
        (i % 6 == 0 ? large : small).addEllipse (juce::Rectangle<float> (i % 6 == 0 ? 1.9f : 1.1f, i % 6 == 0 ? 1.9f : 1.1f).withCentre ({ w * r.nextFloat(), 34 * r.nextFloat() }));
    const auto ridge = [] (float x) { return 40.0f - 10.0f * std::exp (-(x - 34) * (x - 34) / 420.0f) - 7.0f * std::exp (-(x - 104) * (x - 104) / 900.0f) + 1.2f * std::sin (x / 6.0f); };
    noon.startNewSubPath (0, h);
    for (float x = 0; x <= w; x += 3) noon.lineTo (x, ridge (x) - 5.0f - 3.0f * std::sin (juce::MathConstants<float>::pi * x / w));
    noon.lineTo (w, h);
    noon.closeSubPath();
    fells.startNewSubPath (0, h);
    for (float x = 0; x <= w; x += 3) fells.lineTo (x, ridge (x));
    fells.lineTo (w, h);
    fells.closeSubPath();
    ink.fill (small, 0.6f);
    ink.fill (large, 0.9f);
    moon.addEllipse (juce::Rectangle<float> (12, 12).withCentre ({ 118, 21 }));
    ink.g.setColour (ink.ground);
    ink.g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre ({ 118, 21 })); // no star stands in the dark part of the moon
    ink.fill (moon, 1.0f);
    ink.g.setColour (ink.ground);
    ink.g.fillEllipse (juce::Rectangle<float> (11, 11).withCentre ({ 114.5f, 19.5f }));
    ink.fill (noon, 0.28f);
    ink.g.setColour (ink.ground.darker (1.2f));
    ink.g.fillPath (fells);
    Path roof, wall, window, smoke;
    wall.addRectangle (65.0f, 40.0f, 18.0f, 8.0f);
    roof.addTriangle (62, 41, 86, 41, 74, 33.5f);
    window.addRectangle (71.0f, 42.0f, 5.0f, 4.0f);
    smoke.startNewSubPath (79, 34); smoke.quadraticTo (83, 29, 79, 25); smoke.quadraticTo (76, 21, 80, 16);
    ink.fill (wall, 0.30f);
    ink.fill (roof, 0.62f);
    ink.g.setColour (juce::Colour (0xffffc95c).withMultipliedBrightness (juce::jmin (1.0f, 0.1f + ink.colour.getBrightness())));
    ink.g.fillPath (window);
    ink.stroke (smoke, 1.0f, 0.5f);
}

/** The Finnish zither from above: strings that spread from one short end to a slanted row of pegs. */
void kantele (const Ink& ink)
{
    Path body, strings, bright, pegs, bar, rose;
    body.startNewSubPath (5, 27);
    body.lineTo (126, 11);
    body.quadraticTo (137, 12, 134, 20);
    body.lineTo (119, 51);
    body.quadraticTo (116, 55, 110, 54);
    body.lineTo (7, 38);
    body.quadraticTo (2, 33, 5, 27);
    body.closeSubPath();
    ink.fill (body, 0.24f);
    ink.stroke (body, 1.8f, 0.95f);
    for (int i = 0; i < 10; ++i)
    {
        const float k = static_cast<float> (i) / 9.0f;
        const P from { 13.0f, 29.5f + 6.0f * k }, to { 127.0f - 13.0f * k, 16.5f + 32.0f * k };
        line (i == 3 || i == 6 ? bright : strings, from, to);
        pegs.addEllipse (juce::Rectangle<float> (3.4f, 3.4f).withCentre (to));
    }
    line (bar, { 13, 28 }, { 13, 37.5f });
    rose.addEllipse (juce::Rectangle<float> (13, 13).withCentre ({ 62, 33 }));
    ink.fill (rose, 0.85f);
    ink.stroke (bar, 2.4f, 1.0f);
    ink.stroke (strings, 0.8f, 0.75f);
    ink.stroke (bright, 1.2f, 1.0f);
    ink.fill (pegs, 1.0f);
}

//============================================================================== prints that follow a knob, on a band 36 high
using Area = juce::Rectangle<float>;
using Values = std::function<float (std::string_view)>;

Area disc (P c, float d) { return Area (d, d).withCentre (c); }

/** Banks of mist from the ground up; `level` is how far, 0 to 1. */
void mist (juce::Graphics& g, Area a, float level, juce::Colour c)
{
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

/** Pressure: two weights press the layers between them, deeper with Squeeze. */
void paine (juce::Graphics& g, Area a, juce::Colour ink, const Values& value)
{
    const float squeeze = value ("squeeze");
    Path p;
    for (int i = 0; i < 7; ++i)
        curve (p, a.getX(), a.getRight(), 3, [&, off = (static_cast<float> (i) - 3) * 5.6f] (float x)
        {
            const float d = x - a.getCentreX();
            return a.getCentreY() + off * (1 - (0.25f + 0.7f * squeeze) * std::exp (-d * d / 700.0f));
        });
    g.setColour (ink);
    g.strokePath (p, juce::PathStrokeType (2.2f));
}

/** Hard frost: icicles that grow with Drive. */
void pakkanen (juce::Graphics& g, Area a, juce::Colour ink, const Values& value)
{
    juce::Random r (12);
    const float drive = value ("drive");
    g.setColour (ink);
    g.fillRect (a);
    g.setColour (juce::Colour (0xfff2fafd).withMultipliedBrightness (juce::jmin (1.0f, 0.4f + ink.getBrightness())));
    g.fillRect (a.withHeight (4));
    for (float x = a.getX() - 3; x < a.getRight();)
    {
        const float wide = 8 + 8 * r.nextFloat(), tall = 5 + (4 + 24 * r.nextFloat()) * (0.25f + 0.95f * drive);
        Path p;
        p.startNewSubPath (x, a.getY() + 3);
        p.quadraticTo (x + wide * 0.36f, a.getY() + 4 + tall * 0.3f, x + wide * 0.5f, a.getY() + 4 + tall);
        p.quadraticTo (x + wide * 0.64f, a.getY() + 4 + tall * 0.3f, x + wide, a.getY() + 3);
        p.closeSubPath();
        g.fillPath (p);
        x += wide;
    }
}

/** Echo: the hill comes back, smaller each time, for as long as Repeats lets it. */
void kaiku (juce::Graphics& g, Area a, juce::Colour ink, juce::Colour ground, const Values& value)
{
    const float repeats = value ("repeats"), step = 14 + 26 * value ("time");
    for (int i = 6; i >= 0; --i)
    {
        const float k = std::pow (0.35f + 0.6f * repeats, static_cast<float> (i)), x = a.getX() + 20 + step * static_cast<float> (i), tall = 31 * k;
        if (tall < 2.5f) continue;
        Path p;
        p.startNewSubPath (x - tall * 0.75f, a.getBottom());
        p.lineTo (x - tall * 0.15f, a.getBottom() - tall);
        p.lineTo (x + tall * 0.12f, a.getBottom() - tall * 0.72f);
        p.lineTo (x + tall * 0.3f, a.getBottom() - tall * 0.82f);
        p.lineTo (x + tall * 0.85f, a.getBottom());
        p.closeSubPath();
        g.setColour (ground.interpolatedWith (ink, 0.35f + 0.65f * k));
        g.fillPath (p);
        g.setColour (ground);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }
}

/** Mist: it rises over the trees with Blend. */
void usva (juce::Graphics& g, Area a, juce::Colour ink, const Values& value)
{
    juce::Random r (5);
    g.setColour (ink);
    for (float x = a.getX() + 3; x < a.getRight(); x += 9.5f)
    {
        const float tall = 17 + 16 * r.nextFloat(), half = tall * 0.24f;
        Path p;
        for (int k = 0; k < 3; ++k)
        {
            const float top = a.getBottom() - tall * (1 - 0.24f * static_cast<float> (k)), wide = half * (0.55f + 0.24f * static_cast<float> (k));
            p.addTriangle (x - wide, top + tall * 0.44f, x + wide, top + tall * 0.44f, x, top);
        }
        p.addRectangle (x - 1, a.getBottom() - 8, 2, 8);
        g.fillPath (p);
    }
    mist (g, a, value ("blend"), juce::Colour (0xffeef3f1).withMultipliedBrightness (juce::jmin (1.0f, 0.72f + ink.getBrightness())));
}

} // namespace

std::vector<std::string_view> printKnobs (poljin::PedalType t)
{
    using T = poljin::PedalType;
    switch (t)
    {
        case T::Paine: return { "squeeze" };
        case T::Pakkanen: return { "drive" };
        case T::Kaiku: return { "repeats", "time" };
        case T::Usva: return { "blend" };
        default: return {};
    }
}

void drawPrint (juce::Graphics& g, poljin::PedalType type, juce::Rectangle<float> area, juce::Colour ink_, juce::Colour ground, const std::function<float (std::string_view)>& given)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());
    using T = poljin::PedalType;
    if (! printKnobs (type).empty())
    {
        const float k = area.getHeight() / 36.0f;
        g.addTransform (juce::AffineTransform::scale (k).translated (area.getX(), area.getY()));
        const Area a { 0, 0, area.getWidth() / k, 36 };
        const auto value = [&] (std::string_view id)
        {
            if (given) return given (id);
            for (const auto& each : poljin::pedalInfo (type).knobs) if (each.id == id) return each.def;
            return 0.0f;
        };
        if (type == T::Paine) paine (g, a, ink_, value);
        else if (type == T::Pakkanen) pakkanen (g, a, ink_, value);
        else if (type == T::Kaiku) kaiku (g, a, ink_, ground, value);
        else usva (g, a, ink_, value);
        return;
    }
    // The sheet covers the area and keeps its shape.
    const float k = juce::jmax (area.getWidth() / w, area.getHeight() / h);
    g.addTransform (juce::AffineTransform::scale (k).translated (area.getCentreX() - w * k * 0.5f, area.getCentreY() - h * k * 0.5f));
    const Ink ink { g, ink_, ground, juce::jmax (1.0f, 0.85f / k) };
    switch (type)
    {
        case T::Routa: return routa (ink);
        case T::Isku: return isku (ink);
        case T::Ahjo: return ahjo (ink);
        case T::Halla: return halla (ink);
        case T::Railo: return railo (ink);
        case T::Kide: return kide (ink);
        case T::Avanto: return avanto (ink);
        case T::Tuisku: return tuisku (ink);
        case T::Revontuli: return revontuli (ink);
        case T::Napa: return napa (ink);
        case T::Hoyry: return hoyry (ink);
        case T::Jarvenjaa: return jarvenjaa (ink);
        case T::Kaamos: return kaamos (ink);
        case T::Kantele: return kantele (ink);
        case T::Paine: case T::Pakkanen: case T::Kaiku: case T::Usva: case T::Count: break; // above
    }
}

} // namespace poljin::ui
