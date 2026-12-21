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

} // namespace afax::icons
