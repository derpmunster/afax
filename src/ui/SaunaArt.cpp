#include "SaunaArt.h"

namespace afax::sauna
{

namespace
{
    juce::Colour col (std::uint32_t argb) { return juce::Colour (argb); }

    float between (juce::Random& rng, float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); }

    /** One board with grain running along its length, an occasional knot, and a dark
        groove on one edge with a light catch on the other. */
    void drawBoard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, bool horizontal,
                    juce::Random& rng, float s, float grainAlpha)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.toNearestIntEdges());

        const juce::Colour shade = base.withMultipliedBrightness (between (rng, 0.85f, 1.15f));
        juce::ColourGradient grad (shade.brighter (0.06f), r.getX(), r.getY(),
                                   shade.darker (0.12f), horizontal ? r.getX() : r.getRight(), horizontal ? r.getBottom() : r.getY(), false);
        g.setGradientFill (grad);
        g.fillRect (r);

        const float length = horizontal ? r.getWidth() : r.getHeight();
        const float across = horizontal ? r.getHeight() : r.getWidth();
        const int lines = juce::jmax (3, (int) (across / (7.0f * s)));
        const float step = 8.0f * s;
        for (int k = 0; k < lines; ++k)
        {
            const float offset = between (rng, 0.05f, 0.95f) * across;
            const float amp = between (rng, 0.4f, 2.2f) * s;
            const float wave = between (rng, 90.0f, 260.0f) * s;
            const float phase = between (rng, 0.0f, 6.28f);
            const float lean = between (rng, -0.02f, 0.02f);
            juce::Path p;
            for (float t = -step; t <= length + step; t += step)
            {
                const float a = offset + amp * std::sin (phase + t / wave * 6.2832f) + lean * t;
                const auto pt = horizontal ? juce::Point<float> (r.getX() + t, r.getY() + a)
                                           : juce::Point<float> (r.getX() + a, r.getY() + t);
                if (t < 0.0f)
                    p.startNewSubPath (pt);
                else
                    p.lineTo (pt);
            }
            g.setColour (shade.darker (0.6f).withAlpha (grainAlpha * between (rng, 0.5f, 1.0f)));
            g.strokePath (p, juce::PathStrokeType (between (rng, 0.6f, 1.3f) * s));
        }

        if (rng.nextFloat() < 0.3f)
        {
            const float t = between (rng, 0.15f, 0.85f) * length;
            const float a = between (rng, 0.3f, 0.7f) * across;
            const auto c = horizontal ? juce::Point<float> (r.getX() + t, r.getY() + a) : juce::Point<float> (r.getX() + a, r.getY() + t);
            const float kw = between (rng, 5.0f, 9.0f) * s, kh = kw * 0.6f;
            for (int ring = 3; ring >= 1; --ring)
            {
                const float f = (float) ring;
                auto e = horizontal ? juce::Rectangle<float> (kw * f, kh * f) : juce::Rectangle<float> (kh * f, kw * f);
                g.setColour (shade.darker (0.7f).withAlpha (grainAlpha * (ring == 1 ? 1.6f : 0.6f)));
                g.drawEllipse (e.withCentre (c), 0.8f * s);
            }
            g.setColour (shade.darker (0.8f).withAlpha (grainAlpha * 1.5f));
            g.fillEllipse ((horizontal ? juce::Rectangle<float> (kw, kh) : juce::Rectangle<float> (kh, kw)).withCentre (c));
        }

        // Groove and highlight.
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        if (horizontal)
            g.fillRect (r.getX(), r.getBottom() - 1.5f * s, r.getWidth(), 1.5f * s);
        else
            g.fillRect (r.getRight() - 1.5f * s, r.getY(), 1.5f * s, r.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        if (horizontal)
            g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f * s);
        else
            g.fillRect (r.getX(), r.getY(), 1.0f * s, r.getHeight());
    }

    juce::Colour wallWood (const Palette& pal) { return col (pal.panel).darker (0.25f); }
    juce::Colour benchWood (const Palette& pal) { return col (pal.panel).brighter (0.05f); }
    juce::Colour aspen (const Palette& pal) { return col (pal.secondary).brighter (0.35f); }
} // namespace

void drawWall (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::Random rng (1907);
    g.setColour (col (pal.background));
    g.fillRect (area);
    const float boardW = 46.0f * s;
    for (float x = area.getX(); x < area.getRight(); x += boardW)
        drawBoard (g, { x, area.getY(), boardW, area.getHeight() }, wallWood (pal), false, rng, s, 0.28f);

    // Smoke darkening towards the ceiling, as in a smoke sauna.
    juce::ColourGradient smoke (juce::Colours::black.withAlpha (0.45f), area.getX(), area.getY(),
                                juce::Colours::transparentBlack, area.getX(), area.getY() + area.getHeight() * 0.5f, false);
    g.setGradientFill (smoke);
    g.fillRect (area);
}

void drawBenchTop (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    const float corner = 18.0f * s;
    juce::Graphics::ScopedSaveState save (g);
    juce::Path shape;
    shape.addRoundedRectangle (area, corner);
    g.reduceClipRegion (shape);

    juce::Random rng (2006);
    g.setColour (col (pal.background).darker (0.4f)); // seen through the gaps
    g.fillRect (area);
    const float boardH = 54.0f * s, gap = 5.0f * s;
    for (float y = area.getY() + 3.0f * s; y < area.getBottom(); y += boardH + gap)
        drawBoard (g, { area.getX(), y, area.getWidth(), boardH }, benchWood (pal), true, rng, s, 0.2f);

    // Warm lantern light from the upper left, fading out so the controls keep contrast.
    juce::ColourGradient glow (col (pal.primary).withAlpha (0.10f), area.getX() + area.getWidth() * 0.2f, area.getY(),
                               col (pal.primary).withAlpha (0.0f), area.getX() + area.getWidth() * 0.75f, area.getBottom(), true);
    g.setGradientFill (glow);
    g.fillRect (area);
    g.setColour (juce::Colours::black.withAlpha (0.22f)); // keeps labels and values readable on the wood
    g.fillRect (area);

    g.setColour (aspen (pal).withAlpha (0.55f));
    g.drawRoundedRectangle (area.reduced (0.75f * s), corner, 1.5f * s);
}

void drawBenchFront (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::Random rng (1977);
    const float boardH = area.getHeight() / 3.0f;
    for (int i = 0; i < 3; ++i)
        drawBoard (g, { area.getX(), area.getY() + boardH * (float) i, area.getWidth(), boardH },
                   wallWood (pal).brighter (0.1f), true, rng, s, 0.25f);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRect (area);

    // Light aspen edge of the bench above.
    g.setColour (aspen (pal));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 4.0f * s);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRect (area.getX(), area.getY() + 4.0f * s, area.getWidth(), 2.0f * s);
}

void drawBeam (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::Random rng (1955);
    drawBoard (g, area, wallWood (pal).darker (0.2f), true, rng, s, 0.3f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (area);
    auto trim = area.withTop (area.getBottom() - 12.0f * s);
    g.setColour (aspen (pal));
    g.fillRect (trim.removeFromTop (4.0f * s));
    g.setColour (col (pal.primary));
    g.fillRect (trim.removeFromTop (2.0f * s));
}

void drawThermometer (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s,
                      const juce::String& bigText, const juce::String& smallText)
{
    // Wooden plaque.
    juce::Random rng (1940);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path plaque;
        plaque.addRoundedRectangle (area, 8.0f * s);
        g.reduceClipRegion (plaque);
        drawBoard (g, area, aspen (pal).darker (0.15f), true, rng, s, 0.35f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (area, 8.0f * s, 1.2f * s);

    // A small mercury thermometer on the left.
    auto plaqueInner = area.reduced (6.0f * s, 5.0f * s);
    auto tube = plaqueInner.removeFromLeft (12.0f * s);
    const auto red = juce::Colour (0xffd8341e);
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.fillRoundedRectangle (tube.withTrimmedBottom (8.0f * s).withSizeKeepingCentre (5.0f * s, tube.getHeight() - 8.0f * s), 2.5f * s);
    g.setColour (red);
    g.fillEllipse (juce::Rectangle<float> (10.0f * s, 10.0f * s).withCentre ({ tube.getCentreX(), tube.getBottom() - 5.0f * s }));
    g.fillRect (juce::Rectangle<float> (2.5f * s, tube.getHeight() * 0.55f).withCentre ({ tube.getCentreX(), tube.getBottom() - tube.getHeight() * 0.35f }));

    // Dark glass readout.
    plaqueInner.removeFromLeft (5.0f * s);
    auto screen = plaqueInner;
    g.setColour (juce::Colour (0xff120b07));
    g.fillRoundedRectangle (screen, 4.0f * s);
    const auto amber = col (pal.primary).brighter (0.3f);
    auto text = screen.reduced (6.0f * s, 2.0f * s);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 20.0f * s, juce::Font::bold));
    g.setColour (amber);
    g.drawText (bigText, text.removeFromTop (text.getHeight() * 0.6f), juce::Justification::centred);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.5f * s, juce::Font::plain));
    g.setColour (col (pal.accent).brighter (0.2f));
    g.drawFittedText (smallText, text.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void drawStones (juce::Graphics& g, juce::Rectangle<float> area, bool hot, float s)
{
    const auto ember = juce::Colour (0xffff6a1f);
    auto pile = area.withTrimmedTop (area.getHeight() * 0.35f).expanded (4.0f * s, 0.0f);
    if (hot)
    {
        juce::ColourGradient glow (ember.withAlpha (0.5f), pile.getCentreX(), pile.getCentreY(),
                                   ember.withAlpha (0.0f), pile.getCentreX() + pile.getWidth() * 1.3f, pile.getCentreY(), true);
        g.setGradientFill (glow);
        g.fillEllipse (pile.expanded (pile.getWidth() * 0.9f));
    }

    // Five stones in a small heap.
    const float w = pile.getWidth(), h = pile.getHeight();
    const juce::Rectangle<float> stones[] {
        { 0.00f, 0.55f, 0.40f, 0.45f }, { 0.34f, 0.58f, 0.36f, 0.42f }, { 0.66f, 0.55f, 0.34f, 0.45f },
        { 0.16f, 0.22f, 0.38f, 0.42f }, { 0.48f, 0.20f, 0.38f, 0.44f },
    };
    for (const auto& st : stones)
    {
        const juce::Rectangle<float> e (pile.getX() + st.getX() * w, pile.getY() + st.getY() * h, st.getWidth() * w, st.getHeight() * h);
        g.setColour (hot ? juce::Colour (0xff3a2a24) : juce::Colour (0xff4a4a4a));
        g.fillEllipse (e);
        if (hot)
        {
            juce::ColourGradient heat (ember.withAlpha (0.9f), e.getCentreX(), e.getBottom(),
                                       ember.withAlpha (0.0f), e.getCentreX(), e.getY(), false);
            g.setGradientFill (heat);
            g.fillEllipse (e);
        }
        g.setColour (juce::Colours::white.withAlpha (hot ? 0.18f : 0.1f));
        g.fillEllipse (e.getX() + e.getWidth() * 0.2f, e.getY() + e.getHeight() * 0.15f, e.getWidth() * 0.3f, e.getHeight() * 0.25f);
    }

    if (hot) // steam
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        for (int k = 0; k < 2; ++k)
        {
            const float x0 = area.getX() + area.getWidth() * (0.35f + 0.3f * (float) k);
            juce::Path p;
            p.startNewSubPath (x0, pile.getY());
            p.cubicTo (x0 - 4.0f * s, pile.getY() - h * 0.3f, x0 + 4.0f * s, pile.getY() - h * 0.6f, x0, area.getY());
            g.strokePath (p, juce::PathStrokeType (1.4f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void drawLadle (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour wood, juce::Colour metal)
{
    const float w = area.getWidth(), h = area.getHeight();
    auto at = [&] (float fx, float fy) { return juce::Point<float> (area.getX() + fx * w, area.getY() + fy * h); };

    // Handle, from the top right down to the bowl.
    juce::Path handle;
    handle.startNewSubPath (at (0.92f, 0.08f));
    handle.lineTo (at (0.40f, 0.66f));
    g.setColour (wood);
    g.strokePath (handle, juce::PathStrokeType (w * 0.11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.strokePath (handle, juce::PathStrokeType (w * 0.025f));

    // Bowl.
    const auto bowl = juce::Rectangle<float> (w * 0.46f, h * 0.32f).withCentre (at (0.30f, 0.76f));
    g.setColour (metal);
    g.fillEllipse (bowl);
    g.setColour (metal.darker (0.5f));
    g.fillEllipse (bowl.withTrimmedBottom (bowl.getHeight() * 0.5f).reduced (bowl.getWidth() * 0.1f, 0.0f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawEllipse (bowl, w * 0.02f);

    // Steam rising from the bowl.
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    for (int k = 0; k < 2; ++k)
    {
        const float x0 = 0.20f + 0.16f * (float) k;
        juce::Path p;
        p.startNewSubPath (at (x0, 0.55f));
        p.cubicTo (at (x0 - 0.08f, 0.40f), at (x0 + 0.08f, 0.25f), at (x0, 0.06f));
        g.strokePath (p, juce::PathStrokeType (w * 0.04f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace afax::sauna
