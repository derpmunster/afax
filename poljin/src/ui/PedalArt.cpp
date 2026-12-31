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

    void stroke (const Path& p, float width, float alpha) const
    {
        g.setColour (ground.interpolatedWith (colour, alpha));
        g.strokePath (p, { width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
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

/** Pressure: level lines are squeezed together in the middle. */
void paine (const Ink& ink)
{
    Path p;
    for (int i = 0; i < 13; ++i)
    {
        const float off = (static_cast<float> (i) - 6.0f) * 5.6f;
        curve (p, 0, w, 3, [&] (float x) { return h * 0.5f + off * (1.0f - 0.80f * std::exp (-(x - 72) * (x - 72) / 640.0f)); });
    }
    ink.stroke (p, 1.0f, 0.7f);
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

/** Hard frost: icicles from the eaves. */
void pakkanen (const Ink& ink)
{
    juce::Random r (12);
    Path ice, side;
    for (float x = -4; x < w;)
    {
        const float wide = 6.0f + 9.0f * r.nextFloat(), length = 10.0f + 44.0f * std::pow (r.nextFloat(), 1.4f);
        const P tip { x + wide * 0.5f + (r.nextFloat() - 0.5f) * 2.0f, 5.0f + length };
        ice.startNewSubPath (x, 5);
        ice.quadraticTo (x + wide * 0.30f, 5 + length * 0.35f, tip.x, tip.y);
        ice.quadraticTo (x + wide * 0.70f, 5 + length * 0.35f, x + wide, 5);
        side.startNewSubPath (x + wide * 0.30f, 5.0f);
        side.quadraticTo (x + wide * 0.45f, 5 + length * 0.3f, tip.x, tip.y - length * 0.25f);
        x += wide;
    }
    line (ice, { 0, 5 }, { w, 5 });
    ink.fill (ice, 0.10f);
    ink.stroke (ice, 1.2f, 0.85f);
    ink.stroke (side, 0.7f, 0.45f);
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

/** Echo: a ridge, and the same ridge again and again, farther off. */
void kaiku (const Ink& ink)
{
    const float ridge[] { 0, 0.18f, 0.12f, 0.45f, 0.30f, 0.62f, 1.0f, 0.70f, 0.82f, 0.40f, 0.50f, 0.22f, 0.30f, 0.05f };
    for (int i = 4; i >= 0; --i)
    {
        const float k = std::pow (0.82f, static_cast<float> (i)), x0 = 2.0f + 20.0f * static_cast<float> (i), base = 66.0f - 5.0f * static_cast<float> (i);
        Path p;
        p.startNewSubPath (x0 - 40, base);
        for (int j = 0; j < 14; ++j) p.lineTo (x0 + 7.6f * k * static_cast<float> (j), base - 46.0f * k * ridge[j]);
        p.lineTo (200, base);
        Path body (p);
        body.lineTo (200, 90); body.lineTo (-40, 90); body.closeSubPath();
        ink.g.setColour (ink.ground);
        ink.g.fillPath (body);
        ink.stroke (p, i == 0 ? 1.6f : 1.1f, 0.95f * std::pow (0.70f, static_cast<float> (i)));
    }
}

/** Mist: it lies between the trees. */
void usva (const Ink& ink)
{
    juce::Random r (41);
    Path trees, far;
    for (int i = 0; i < 17; ++i)
    {
        const bool near = i % 3 == 0;
        const float x = 4.0f + 8.6f * static_cast<float> (i) + 3.0f * r.nextFloat(), tall = near ? 34.0f + 10.0f * r.nextFloat() : 16.0f + 12.0f * r.nextFloat(), foot = near ? 60.0f : 42.0f;
        Path& p = near ? trees : far;
        line (p, { x, foot }, { x, foot - tall });
        for (float y = 4; y < tall * 0.8f; y += 4.2f)
        {
            const float arm = 1.0f + (near ? 0.21f : 0.17f) * y;
            p.startNewSubPath (x - arm, foot - tall + y + arm * 0.45f); p.lineTo (x, foot - tall + y); p.lineTo (x + arm, foot - tall + y + arm * 0.45f);
        }
    }
    ink.stroke (far, 0.8f, 0.30f);
    ink.stroke (trees, 1.0f, 0.75f);
    for (int i = 0; i < 5; ++i)
    {
        const float y0 = 34.0f + 6.4f * static_cast<float> (i);
        Path bank;
        curve (bank, 0, w, 4, [&] (float x) { return y0 + 2.6f * std::sin (x / 21.0f + static_cast<float> (i) * 1.9f); });
        ink.g.setColour (ink.ground.withAlpha (0.55f));
        ink.g.strokePath (bank, juce::PathStrokeType (5.0f));
        ink.stroke (bank, 1.0f, 0.35f + 0.08f * static_cast<float> (i));
    }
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

} // namespace

void drawPedalArt (juce::Graphics& g, poljin::PedalType type, juce::Rectangle<float> area, juce::Colour ink_, juce::Colour ground)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area.getSmallestIntegerContainer());
    // The sheet covers the area and keeps its shape.
    const float k = juce::jmax (area.getWidth() / w, area.getHeight() / h);
    g.addTransform (juce::AffineTransform::scale (k).translated (area.getCentreX() - w * k * 0.5f, area.getCentreY() - h * k * 0.5f));
    const Ink ink { g, ink_, ground };
    using T = poljin::PedalType;
    switch (type)
    {
        case T::Routa: return routa (ink);
        case T::Paine: return paine (ink);
        case T::Isku: return isku (ink);
        case T::Pakkanen: return pakkanen (ink);
        case T::Ahjo: return ahjo (ink);
        case T::Halla: return halla (ink);
        case T::Railo: return railo (ink);
        case T::Kide: return kide (ink);
        case T::Avanto: return avanto (ink);
        case T::Tuisku: return tuisku (ink);
        case T::Revontuli: return revontuli (ink);
        case T::Napa: return napa (ink);
        case T::Kaiku: return kaiku (ink);
        case T::Usva: return usva (ink);
        case T::Hoyry: return hoyry (ink);
        case T::Jarvenjaa: case T::Kaamos: case T::Kantele: break; // not drawn yet
        case T::Count: break;
    }
}

juce::Colour caseColour (poljin::PedalType type)
{
    static constexpr juce::uint32 paint[] {
        0xff2a2f3a, // Routa: earth
        0xff1c2f4e, // Paine: deep water
        0xff3a3140, // Isku: bruise
        0xff24465e, // Pakkanen: hard blue
        0xff47292a, // Ahjo: cooling iron
        0xff2f3d33, // Halla: grass
        0xff1b3a4a, // Railo: ice wall
        0xff35416a, // Kide: violet ice
        0xff143443, // Avanto: black water
        0xff3a4656, // Tuisku: blown snow
        0xff2a2d58, // Revontuli: night sky
        0xff20263f, // Napa: midwinter
        0xff2c3a4c, // Kaiku: far hills
        0xff34424a, // Usva: grey wood
        0xff3b2f2e, // Höyry: warm soot
        0xff2b4a58, // Järvenjää: deep ice
        0xff191a33, // Kaamos: polar night
        0xff4a3a28, // Kantele: birch and tar
    };
    static_assert (std::size (paint) == static_cast<std::size_t> (poljin::kNumPedalTypes));
    return juce::Colour (paint[static_cast<int> (type)]);
}

} // namespace poljin::ui
