#include "Icons.h"

namespace afax::icons
{

void drawNakkimuki (juce::Graphics& g, juce::Rectangle<float> area)
{
    const float w = area.getWidth(), h = area.getHeight();
    auto at = [&] (float fx, float fy) { return juce::Point<float> (area.getX() + fx * w, area.getY() + fy * h); };
    const float line = std::max (1.0f, w * 0.035f);

    // Little hot dogs standing up out of the cup, drawn first so the cup front covers their ends.
    const juce::Colour nakki (0xffe07a52), nakkiDark (0xff9c3f22);
    struct Dog { float x0, y0, x1, y1; };
    // A heap: some standing at angles, two lying across the top.
    const Dog dogs[] { { 0.28f, 0.60f, 0.13f, 0.26f }, { 0.43f, 0.60f, 0.37f, 0.15f }, { 0.58f, 0.60f, 0.66f, 0.17f },
                       { 0.72f, 0.60f, 0.88f, 0.30f }, { 0.22f, 0.46f, 0.50f, 0.36f }, { 0.50f, 0.42f, 0.79f, 0.47f } };
    const float thick = w * 0.14f;
    for (const auto& d : dogs)
    {
        juce::Path p;
        p.startNewSubPath (at (d.x0, d.y0));
        p.lineTo (at (d.x1, d.y1));
        g.setColour (nakkiDark);
        g.strokePath (p, juce::PathStrokeType (thick + line * 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (nakki);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // Shine along each sausage.
        juce::Path shine;
        const auto a = at (d.x0, d.y0), b = at (d.x1, d.y1);
        const auto dir = (b - a) / std::max (1.0f, a.getDistanceFrom (b));
        const juce::Point<float> side (-dir.y * thick * 0.22f, dir.x * thick * 0.22f);
        shine.startNewSubPath (a + (b - a) * 0.45f + side);
        shine.lineTo (b - dir * thick * 0.4f + side);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.strokePath (shine, juce::PathStrokeType (thick * 0.18f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Ketchup and mustard zig-zags across the top.
    auto squiggle = [&] (float y, float phase, juce::Colour c)
    {
        juce::Path p;
        for (int k = 0; k <= 7; ++k)
        {
            const float fx = 0.22f + 0.08f * (float) k;
            const float fy = y + ((k + (int) phase) % 2 == 0 ? -0.035f : 0.035f);
            if (k == 0)
                p.startNewSubPath (at (fx, fy));
            else
                p.lineTo (at (fx, fy));
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (w * 0.045f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    squiggle (0.33f, 0.0f, juce::Colour (0xffd61f1a));
    squiggle (0.43f, 1.0f, juce::Colour (0xfff5c400));

    // The paper cup: tapered, white with a red band, rim on top.
    juce::Path cup;
    cup.startNewSubPath (at (0.16f, 0.55f));
    cup.lineTo (at (0.84f, 0.55f));
    cup.lineTo (at (0.73f, 0.98f));
    cup.lineTo (at (0.27f, 0.98f));
    cup.closeSubPath();
    g.setColour (juce::Colour (0xfff7f3ea));
    g.fillPath (cup);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (cup);
        g.setColour (juce::Colour (0xffd2232a));
        g.fillRect (juce::Rectangle<float> (area.getX(), at (0.0f, 0.70f).y, w, h * 0.12f));
        g.setColour (juce::Colours::black.withAlpha (0.12f)); // shade on the right side of the cup
        g.fillRect (juce::Rectangle<float> (at (0.62f, 0.0f).x, area.getY(), w, h));
    }
    g.setColour (juce::Colour (0xff2a1d12));
    g.strokePath (cup, juce::PathStrokeType (line, juce::PathStrokeType::mitered));
    g.setColour (juce::Colour (0xffffffff));
    g.fillRoundedRectangle (juce::Rectangle<float> (at (0.13f, 0.52f), at (0.87f, 0.59f)), h * 0.03f);
    g.setColour (juce::Colour (0xff2a1d12));
    g.drawRoundedRectangle (juce::Rectangle<float> (at (0.13f, 0.52f), at (0.87f, 0.59f)), h * 0.03f, line * 0.8f);
}

void drawOilFilter (juce::Graphics& g, juce::Rectangle<float> area)
{
    // Keep it a bit taller than wide, like the real can.
    const auto box = area.withSizeKeepingCentre (area.getHeight() * 0.78f, area.getHeight());
    const float w = box.getWidth(), h = box.getHeight();
    auto at = [&] (float fx, float fy) { return juce::Point<float> (box.getX() + fx * w, box.getY() + fy * h); };
    const float line = std::max (1.0f, w * 0.035f);
    const juce::Colour orange (0xffff7a1a), ink (0xff1b1410);

    // Cylindrical shading: light on the left third, dark at the right edge.
    auto cylinder = [&] (juce::Rectangle<float> r, juce::Colour c)
    {
        juce::ColourGradient grad (c.darker (0.35f), r.getX(), 0.0f, c.darker (0.6f), r.getRight(), 0.0f, false);
        grad.addColour (0.25, c.brighter (0.45f));
        grad.addColour (0.45, c);
        g.setGradientFill (grad);
    };

    // Steel base plate and gasket at the bottom (the end that screws onto the engine).
    const auto plate = juce::Rectangle<float> (at (0.06f, 0.86f), at (0.94f, 0.95f));
    cylinder (plate, juce::Colour (0xffb9bec4));
    g.fillRoundedRectangle (plate, h * 0.02f);
    const auto gasket = juce::Rectangle<float> (at (0.10f, 0.80f), at (0.90f, 0.87f));
    cylinder (gasket, juce::Colour (0xff2b2b2b));
    g.fillRoundedRectangle (gasket, h * 0.025f);
    g.setColour (ink);
    g.drawRoundedRectangle (plate, h * 0.02f, line * 0.8f);

    // The can: a rounded top, straight sides.
    const auto can = juce::Rectangle<float> (at (0.08f, 0.06f), at (0.92f, 0.82f));
    juce::Path body;
    body.addRoundedRectangle (can.getX(), can.getY(), can.getWidth(), can.getHeight(), w * 0.16f, w * 0.16f,
                              true, true, false, false);
    cylinder (can, orange);
    g.fillPath (body);

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (body);

        // Ridged grip band near the top: vertical flutes a wrench grabs.
        const auto grip = juce::Rectangle<float> (can.getX(), at (0.0f, 0.10f).y, can.getWidth(), h * 0.15f);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRect (grip.withHeight (line * 0.8f));
        g.fillRect (grip.withTop (grip.getBottom() - line * 0.8f));
        for (int k = 1; k < 11; ++k)
        {
            const float x = can.getX() + can.getWidth() * (float) k / 11.0f;
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillRect (juce::Rectangle<float> (x, grip.getY(), line * 0.7f, grip.getHeight()));
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRect (juce::Rectangle<float> (x + line * 0.7f, grip.getY(), line * 0.5f, grip.getHeight()));
        }

        // White label wrapped around the middle, with a heading bar and some print lines.
        const auto label = juce::Rectangle<float> (can.getX(), at (0.0f, 0.36f).y, can.getWidth(), h * 0.30f);
        cylinder (label, juce::Colour (0xfff4f1ea));
        g.fillRect (label);
        g.setColour (ink);
        g.fillRect (juce::Rectangle<float> (at (0.22f, 0.41f), at (0.66f, 0.47f)));
        g.setColour (orange.darker (0.2f));
        g.fillRect (juce::Rectangle<float> (at (0.22f, 0.51f), at (0.78f, 0.54f)));
        g.setColour (ink.withAlpha (0.55f));
        g.fillRect (juce::Rectangle<float> (at (0.22f, 0.57f), at (0.58f, 0.595f)));

        // Long highlight down the left of the can.
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (at (0.20f, 0.06f), at (0.25f, 0.82f)));
    }
    g.setColour (ink);
    g.strokePath (body, juce::PathStrokeType (line));
}

} // namespace afax::icons
