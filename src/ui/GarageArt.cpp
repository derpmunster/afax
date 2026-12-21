#include "GarageArt.h"

namespace afax::garage
{
namespace
{
    juce::Colour col (std::uint32_t c) { return juce::Colour (c); }

    const juce::Colour hazardYellow { 0xffffc21a };
    const juce::Colour hazardBlack { 0xff15161a };

    void drawStripes (juce::Graphics& g, juce::Rectangle<float> band, float s)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (band.toNearestInt());
        g.setColour (hazardYellow.darker (0.1f));
        g.fillRect (band);
        g.setColour (hazardBlack);
        const float w = 14.0f * s;
        for (float x = band.getX() - band.getHeight() * 2.0f; x < band.getRight() + w; x += 2.0f * w)
        {
            juce::Path p;
            p.startNewSubPath (x, band.getBottom());
            p.lineTo (x + w, band.getBottom());
            p.lineTo (x + w + band.getHeight(), band.getY());
            p.lineTo (x + band.getHeight(), band.getY());
            p.closeSubPath();
            g.fillPath (p);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (band.withHeight (1.0f * s));
    }
} // namespace

void drawWall (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    // Painted hardboard, a little lighter near the work light at the top.
    juce::ColourGradient paint (col (pal.secondary).darker (0.55f), area.getCentreX(), area.getY(),
                                col (pal.background), area.getCentreX(), area.getBottom(), false);
    g.setGradientFill (paint);
    g.fillRect (area);

    const float pitch = 18.0f * s, r = 2.2f * s;
    for (float y = area.getY() + pitch * 0.5f; y < area.getBottom(); y += pitch)
        for (float x = area.getX() + pitch * 0.5f; x < area.getRight(); x += pitch)
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillEllipse (x - r, y + r * 0.6f, 2.0f * r, r * 0.8f);
        }
}

void drawHeader (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::ColourGradient steel (col (pal.panel).brighter (0.12f), area.getX(), area.getY(),
                                col (pal.panel).darker (0.3f), area.getX(), area.getBottom(), false);
    g.setGradientFill (steel);
    g.fillRect (area);
    // Brushed lines.
    juce::Random rng (512);
    for (float y = area.getY(); y < area.getBottom(); y += 2.0f * s)
    {
        g.setColour (juce::Colours::white.withAlpha (0.015f + 0.02f * rng.nextFloat()));
        g.fillRect (area.getX(), y, area.getWidth(), 0.7f * s);
    }
    drawStripes (g, area.withTop (area.getBottom() - 9.0f * s), s);
}

void drawWorkbench (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    const float corner = 14.0f * s;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (area.translated (0.0f, 3.0f * s), corner);

    juce::ColourGradient top (col (pal.panel).brighter (0.04f), area.getX(), area.getY(),
                              col (pal.panel).darker (0.45f), area.getX(), area.getBottom(), false);
    g.setGradientFill (top);
    g.fillRoundedRectangle (area, corner);

    // Fine horizontal brushing, clipped to the plate.
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path plate;
        plate.addRoundedRectangle (area, corner);
        g.reduceClipRegion (plate);
        juce::Random rng (77);
        for (float y = area.getY(); y < area.getBottom(); y += 3.0f * s)
        {
            g.setColour (juce::Colours::white.withAlpha (0.012f + 0.018f * rng.nextFloat()));
            g.fillRect (area.getX(), y, area.getWidth(), 0.8f * s);
        }
    }

    g.setColour (col (pal.primary).withAlpha (0.55f));
    g.drawRoundedRectangle (area.reduced (0.5f * s), corner, 1.5f * s);

    // Rivets in the corners.
    const float inset = 10.0f * s, rr = 3.0f * s;
    for (auto p : { area.getTopLeft() + juce::Point<float> (inset, inset), area.getTopRight() + juce::Point<float> (-inset, inset),
                    area.getBottomLeft() + juce::Point<float> (inset, -inset), area.getBottomRight() + juce::Point<float> (-inset, -inset) })
    {
        juce::ColourGradient head (juce::Colour (0xffc9ccd1), p.x - rr * 0.5f, p.y - rr * 0.5f, juce::Colour (0xff4a4e55), p.x + rr, p.y + rr, true);
        g.setGradientFill (head);
        g.fillEllipse (p.x - rr, p.y - rr, 2.0f * rr, 2.0f * rr);
    }
}

void drawDiamondPlate (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::ColourGradient base (juce::Colour (0xff6d737b), area.getX(), area.getY(), juce::Colour (0xff3a3e44), area.getX(), area.getBottom(), false);
    g.setGradientFill (base);
    g.fillRect (area);
    // The face is darkened so the controls on top stay readable.
    g.setColour (col (pal.background).withAlpha (0.55f));
    g.fillRect (area);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.toNearestInt());
    const float dx = 16.0f * s, dy = 10.0f * s;
    int row = 0;
    for (float y = area.getY(); y < area.getBottom() + dy; y += dy, ++row)
        for (float x = area.getX() + (row % 2 ? dx * 0.5f : 0.0f); x < area.getRight() + dx; x += dx)
        {
            // A raised lozenge, alternately tilted, lit from the top left.
            const float angle = ((int) (x / dx) + row) % 2 ? 0.6f : -0.6f;
            juce::Path p;
            p.addRoundedRectangle (-5.0f * s, -1.3f * s, 10.0f * s, 2.6f * s, 1.3f * s);
            const auto t = juce::AffineTransform::rotation (angle).translated (x, y);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillPath (p, t.translated (0.6f * s, 0.8f * s));
            g.setColour (juce::Colours::white.withAlpha (0.13f));
            g.fillPath (p, t);
        }

    drawStripes (g, area.withHeight (6.0f * s), s);
}

void drawDashboard (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s,
                    const juce::String& bigText, const juce::String& smallText, float needle)
{
    // Bezel and black glass.
    g.setColour (juce::Colour (0xff0b0c0e));
    g.fillRoundedRectangle (area, 9.0f * s);
    juce::ColourGradient rim (juce::Colour (0xff8b9098), area.getX(), area.getY(), juce::Colour (0xff2b2e33), area.getX(), area.getBottom(), false);
    g.setGradientFill (rim);
    g.drawRoundedRectangle (area.reduced (0.8f * s), 9.0f * s, 1.6f * s);

    auto inner = area.reduced (6.0f * s, 4.0f * s);
    const auto amber = col (pal.primary).brighter (0.25f);

    // Rev-counter dial on the left: the needle follows the live cutoff.
    auto dial = inner.removeFromLeft (inner.getHeight() * 1.45f);
    const juce::Point<float> c (dial.getCentreX(), dial.getBottom() - 4.0f * s);
    const float radius = std::min (dial.getWidth() * 0.5f, dial.getHeight() - 6.0f * s);
    const float a0 = -juce::MathConstants<float>::halfPi - 1.1f, a1 = -juce::MathConstants<float>::halfPi + 1.1f;
    for (int t = 0; t <= 10; ++t)
    {
        const float a = a0 + (a1 - a0) * (float) t / 10.0f;
        const float r0 = radius * (t % 5 == 0 ? 0.72f : 0.82f);
        g.setColour (t >= 8 ? juce::Colour (0xffe53b2a) : juce::Colours::white.withAlpha (0.7f));
        g.drawLine (c.x + std::cos (a) * r0, c.y + std::sin (a) * r0, c.x + std::cos (a) * radius, c.y + std::sin (a) * radius, 1.3f * s);
    }
    if (needle >= 0.0f)
    {
        const float a = a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, needle);
        g.setColour (amber);
        g.drawLine (c.x, c.y, c.x + std::cos (a) * radius * 0.92f, c.y + std::sin (a) * radius * 0.92f, 2.2f * s);
    }
    g.setColour (juce::Colour (0xff3a3e44));
    g.fillEllipse (c.x - 3.5f * s, c.y - 3.5f * s, 7.0f * s, 7.0f * s);

    // Amber text.
    inner.removeFromLeft (4.0f * s);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 20.0f * s, juce::Font::bold));
    g.setColour (amber);
    g.drawText (bigText, inner.removeFromTop (inner.getHeight() * 0.6f), juce::Justification::centred);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.5f * s, juce::Font::plain));
    g.setColour (col (pal.accent).withAlpha (0.9f));
    g.drawFittedText (smallText, inner.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void drawCheckEngine (juce::Graphics& g, juce::Rectangle<float> area, bool on, bool warning, float s)
{
    juce::ignoreUnused (s); // drawn from the lamp's own size
    const auto amber = juce::Colour (0xffffa31a);
    auto box = area.withSizeKeepingCentre (area.getWidth() * 1.5f, area.getWidth() * 1.05f);
    if (on)
    {
        const float glowAlpha = warning ? 0.65f : 0.3f;
        juce::ColourGradient glow (amber.withAlpha (glowAlpha), box.getCentreX(), box.getCentreY(),
                                   amber.withAlpha (0.0f), box.getCentreX() + box.getWidth() * 1.2f, box.getCentreY(), true);
        g.setGradientFill (glow);
        g.fillEllipse (box.expanded (box.getWidth() * 0.9f));
    }

    // A simple engine block: body, top cover, intake on the left, exhaust stub on the right.
    const float w = box.getWidth(), h = box.getHeight(), x = box.getX(), y = box.getY();
    juce::Path engine;
    engine.addRectangle (x + w * 0.22f, y + h * 0.30f, w * 0.56f, h * 0.52f);
    engine.addRectangle (x + w * 0.34f, y + h * 0.14f, w * 0.30f, h * 0.14f);
    engine.addRectangle (x + w * 0.44f, y + h * 0.24f, w * 0.10f, h * 0.08f);
    engine.addRectangle (x + w * 0.06f, y + h * 0.44f, w * 0.16f, h * 0.10f);
    engine.addRectangle (x + w * 0.04f, y + h * 0.36f, w * 0.05f, h * 0.28f);
    engine.addRectangle (x + w * 0.78f, y + h * 0.40f, w * 0.10f, h * 0.18f);
    engine.addRectangle (x + w * 0.88f, y + h * 0.30f, w * 0.07f, h * 0.38f);
    const auto lit = warning ? amber.brighter (0.25f) : amber;
    g.setColour (on ? lit : juce::Colour (0xff4a4032));
    g.fillPath (engine);
    if (on && warning)
    {
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillRect (x + w * 0.26f, y + h * 0.34f, w * 0.16f, h * 0.06f);
    }
}

} // namespace afax::garage
