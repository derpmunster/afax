#include "HockeyArt.h"

namespace afax::hockey
{

namespace
{
    juce::Colour col (std::uint32_t argb) { return juce::Colour (argb); }

    // Real rink marking colours, blended softly so text on the ice stays readable.
    const juce::Colour rinkRed { 0xffd6202a };
    const juce::Colour rinkBlue { 0xff2f6fe0 };
    const juce::Colour creaseBlue { 0xff8fc6ff };
} // namespace

int jerseyNumber (EffectId id) { return static_cast<int> (id) + 1; }

juce::String jerseyLabel (EffectId id)
{
    return "#" + juce::String (jerseyNumber (id)).paddedLeft ('0', 2);
}

void drawRink (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    const float corner = area.getHeight() * 0.32f;
    const float boardThickness = 7.0f * s;

    // Boards (outer frame) with a kick-plate line in the accent colour.
    g.setColour (col (pal.panel).brighter (0.35f));
    g.fillRoundedRectangle (area, corner);
    auto ice = area.reduced (boardThickness);
    const float iceCorner = corner - boardThickness;

    // Ice: dark "night game" surface with a soft spotlight in the middle.
    juce::ColourGradient iceGrad (col (pal.panel).brighter (0.18f), ice.getCentreX(), ice.getCentreY(),
                                  col (pal.panel).darker (0.35f), ice.getX(), ice.getY(), true);
    g.setGradientFill (iceGrad);
    g.fillRoundedRectangle (ice, iceCorner);

    // Skate scratches for texture (deterministic so it doesn't flicker).
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (ice, iceCorner);
        g.reduceClipRegion (clip);

        juce::Random rng (1337);
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (int i = 0; i < 70; ++i)
        {
            const float x = ice.getX() + rng.nextFloat() * ice.getWidth();
            const float y = ice.getY() + rng.nextFloat() * ice.getHeight();
            const float len = (20.0f + rng.nextFloat() * 80.0f) * s;
            const float ang = (rng.nextFloat() - 0.5f) * 0.6f;
            g.drawLine (x, y, x + len * std::cos (ang), y + len * std::sin (ang), 1.0f * s);
        }

        const float w = ice.getWidth();
        const float h = ice.getHeight();
        const float cx = ice.getCentreX();
        const float cy = ice.getCentreY();
        const float lineAlpha = 0.45f;

        // Goal lines.
        const float goalInset = w * 0.065f;
        g.setColour (rinkRed.withAlpha (lineAlpha));
        g.fillRect (ice.getX() + goalInset, ice.getY(), 2.0f * s, h);
        g.fillRect (ice.getRight() - goalInset - 2.0f * s, ice.getY(), 2.0f * s, h);

        // Blue lines.
        g.setColour (rinkBlue.withAlpha (lineAlpha + 0.1f));
        const float blueW = 9.0f * s;
        g.fillRect (ice.getX() + w * 0.33f - blueW * 0.5f, ice.getY(), blueW, h);
        g.fillRect (ice.getX() + w * 0.67f - blueW * 0.5f, ice.getY(), blueW, h);

        // Centre red line, with the classic dashed white inlay.
        const float redW = 9.0f * s;
        g.setColour (rinkRed.withAlpha (lineAlpha + 0.1f));
        g.fillRect (cx - redW * 0.5f, ice.getY(), redW, h);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        for (float y = ice.getY(); y < ice.getBottom(); y += 14.0f * s)
            g.fillRect (cx - 1.0f * s, y, 2.0f * s, 7.0f * s);

        // Centre circle and dot.
        const float circleR = h * 0.26f;
        g.setColour (rinkBlue.withAlpha (lineAlpha));
        g.drawEllipse (juce::Rectangle<float> (circleR * 2, circleR * 2).withCentre ({ cx, cy }), 2.0f * s);
        g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ cx, cy }));

        // End-zone faceoff circles with hash marks, and neutral-zone dots.
        const float foR = h * 0.2f;
        for (float fx : { ice.getX() + w * 0.17f, ice.getX() + w * 0.83f })
        {
            for (float fy : { ice.getY() + h * 0.27f, ice.getY() + h * 0.73f })
            {
                g.setColour (rinkRed.withAlpha (lineAlpha * 0.8f));
                g.drawEllipse (juce::Rectangle<float> (foR * 2, foR * 2).withCentre ({ fx, fy }), 1.6f * s);
                g.fillEllipse (juce::Rectangle<float> (8.0f * s, 8.0f * s).withCentre ({ fx, fy }));
                for (float side : { -1.0f, 1.0f })
                {
                    const float hx = fx + side * 5.0f * s;
                    g.drawLine (hx, fy - foR - 5.0f * s, hx, fy - foR, 1.4f * s);
                    g.drawLine (hx, fy + foR, hx, fy + foR + 5.0f * s, 1.4f * s);
                }
            }
        }
        for (float fx : { ice.getX() + w * 0.38f, ice.getX() + w * 0.62f })
            for (float fy : { ice.getY() + h * 0.27f, ice.getY() + h * 0.73f })
            {
                g.setColour (rinkRed.withAlpha (lineAlpha * 0.8f));
                g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ fx, fy }));
            }

        // Goal creases and nets.
        const float creaseR = h * 0.11f;
        for (int end = 0; end < 2; ++end)
        {
            const bool left = end == 0;
            const float gx = left ? ice.getX() + goalInset + 1.0f * s : ice.getRight() - goalInset - 1.0f * s;

            juce::Path crease;
            crease.addPieSegment (juce::Rectangle<float> (creaseR * 2, creaseR * 2).withCentre ({ gx, cy }),
                                  left ? 0.0f : juce::MathConstants<float>::pi,
                                  left ? juce::MathConstants<float>::pi : juce::MathConstants<float>::twoPi, 0.0f);
            g.setColour (creaseBlue.withAlpha (0.22f));
            g.fillPath (crease);
            g.setColour (rinkRed.withAlpha (lineAlpha));
            g.strokePath (crease, juce::PathStrokeType (1.4f * s));

            const float netDepth = 12.0f * s;
            const float netHalf = h * 0.06f;
            auto net = juce::Rectangle<float> (left ? gx - netDepth : gx, cy - netHalf, netDepth, netHalf * 2);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (net, 4.0f * s);
            g.setColour (rinkRed.withAlpha (0.8f));
            g.drawRoundedRectangle (net, 4.0f * s, 2.0f * s);
        }
    }

    // Kick plate and board outline.
    g.setColour (col (pal.accent).withAlpha (0.7f));
    g.drawRoundedRectangle (area.reduced (boardThickness * 0.5f), corner - boardThickness * 0.5f, 2.0f * s);
    g.setColour (col (pal.primary));
    g.drawRoundedRectangle (area, corner, 2.0f * s);
}

void drawJumbotron (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s,
                    const juce::String& bigText, const juce::String& smallText)
{
    // Cables from the roof.
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawLine (area.getX() + area.getWidth() * 0.2f, area.getY() - 30.0f * s,
                area.getX() + area.getWidth() * 0.2f, area.getY(), 1.2f * s);
    g.drawLine (area.getRight() - area.getWidth() * 0.2f, area.getY() - 30.0f * s,
                area.getRight() - area.getWidth() * 0.2f, area.getY(), 1.2f * s);

    // Housing in team colours.
    g.setColour (col (pal.primary));
    g.fillRoundedRectangle (area, 6.0f * s);
    auto screen = area.reduced (4.0f * s);
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (screen, 4.0f * s);

    // LED dot grid.
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (screen.toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        const float pitch = 3.0f * s;
        for (float y = screen.getY() + pitch * 0.5f; y < screen.getBottom(); y += pitch)
            for (float x = screen.getX() + pitch * 0.5f; x < screen.getRight(); x += pitch)
                g.fillRect (x, y, 1.0f * s, 1.0f * s);
    }

    auto text = screen.reduced (8.0f * s, 4.0f * s);
    const auto led = juce::Colour (0xffffb020);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 22.0f * s, juce::Font::bold));
    g.setColour (led.withAlpha (0.3f));
    g.drawText (bigText, text.removeFromTop (text.getHeight() * 0.6f).translated (0.0f, 1.0f * s),
                juce::Justification::centred);
    g.setColour (led);
    auto top = screen.reduced (8.0f * s, 4.0f * s);
    g.drawText (bigText, top.removeFromTop (top.getHeight() * 0.6f), juce::Justification::centred);

    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f * s, juce::Font::plain));
    g.setColour (juce::Colour (0xffff3b30));
    g.drawText (smallText, top, juce::Justification::centred);
}

void drawCrossedSticks (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour stick, juce::Colour tape)
{
    const float w = area.getWidth();
    const float h = area.getHeight();
    const float t = w * 0.09f;

    auto drawStick = [&] (bool flip)
    {
        juce::Path p;
        // Shaft from top corner to bottom, then a blade turned outwards.
        p.startNewSubPath (0.0f, 0.0f);
        p.lineTo (t, 0.0f);
        p.lineTo (w * 0.62f + t, h * 0.82f);
        p.lineTo (w * 0.95f, h * 0.82f);
        p.quadraticTo (w, h * 0.86f, w * 0.97f, h * 0.95f);
        p.lineTo (w * 0.58f, h * 0.95f);
        p.closeSubPath();

        auto tf = juce::AffineTransform();
        if (flip)
            tf = juce::AffineTransform::scale (-1.0f, 1.0f).translated (w, 0.0f);
        tf = tf.translated (area.getX(), area.getY());

        g.setColour (stick);
        g.fillPath (p, tf);

        // Tape on the blade.
        juce::Path blade;
        blade.addRectangle (w * 0.68f, h * 0.83f, w * 0.22f, h * 0.11f);
        g.setColour (tape);
        g.fillPath (blade, tf);
    };

    drawStick (false);
    drawStick (true);

    g.setColour (juce::Colours::black);
    g.fillEllipse (juce::Rectangle<float> (w * 0.22f, h * 0.12f).withCentre ({ area.getCentreX(), area.getBottom() - h * 0.06f }));
}

void drawGoalLamp (juce::Graphics& g, juce::Rectangle<float> area, bool lit, float s)
{
    const auto red = juce::Colour (0xffff2a1f);
    auto base = area.removeFromBottom (area.getHeight() * 0.25f);
    g.setColour (juce::Colour (0xff2a2a2a));
    g.fillRoundedRectangle (base, 2.0f * s);

    auto dome = area;
    if (lit)
    {
        juce::ColourGradient glow (red.withAlpha (0.55f), dome.getCentreX(), dome.getCentreY(),
                                   red.withAlpha (0.0f), dome.getCentreX() + dome.getWidth() * 1.4f, dome.getCentreY(), true);
        g.setGradientFill (glow);
        g.fillEllipse (dome.expanded (dome.getWidth() * 1.2f));
    }

    juce::Path p;
    p.addRoundedRectangle (dome.getX(), dome.getY(), dome.getWidth(), dome.getHeight(),
                           dome.getWidth() * 0.5f, dome.getWidth() * 0.5f, true, true, false, false);
    g.setColour (lit ? red : red.darker (2.2f));
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.6f : 0.15f));
    g.fillEllipse (dome.getX() + dome.getWidth() * 0.22f, dome.getY() + dome.getHeight() * 0.15f,
                   dome.getWidth() * 0.22f, dome.getHeight() * 0.35f);
}

void drawBoards (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    // Board face.
    juce::ColourGradient face (col (pal.panel).brighter (0.1f), area.getX(), area.getY(),
                               col (pal.panel).darker (0.4f), area.getX(), area.getBottom(), false);
    g.setGradientFill (face);
    g.fillRect (area);

    // Glass top edge with a reflection.
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 2.0f * s);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (area.getX(), area.getY() + 2.0f * s, area.getWidth(), 10.0f * s);

    // Team stripes across the boards.
    g.setColour (col (pal.primary).withAlpha (0.85f));
    g.fillRect (area.getX(), area.getY() + 14.0f * s, area.getWidth(), 4.0f * s);
    g.setColour (col (pal.secondary).withAlpha (0.7f));
    g.fillRect (area.getX(), area.getY() + 20.0f * s, area.getWidth(), 2.0f * s);

    // Yellow kick plate along the bottom, as on Finnish rinks.
    g.setColour (juce::Colour (0xffe8c21a).withAlpha (0.85f));
    g.fillRect (area.getX(), area.getBottom() - 22.0f * s, area.getWidth(), 3.0f * s);
}

void drawIceSurface (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s, int number)
{
    const float corner = 22.0f * s;
    juce::ColourGradient iceGrad (col (pal.panel).brighter (0.06f), area.getCentreX(), area.getY(),
                                  col (pal.background).darker (0.25f), area.getCentreX(), area.getBottom(), false);
    g.setGradientFill (iceGrad);
    g.fillRoundedRectangle (area, corner);

    {
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (area, corner);
    g.reduceClipRegion (clip);

    // Faint markings only: the controls on top are what matter.
    const float a = 0.10f;
    const float w = area.getWidth(), h = area.getHeight();
    const float cx = area.getCentreX(), cy = area.getCentreY();
    g.setColour (rinkBlue.withAlpha (a));
    g.fillRect (area.getX() + w * 0.25f - 3.0f * s, area.getY(), 6.0f * s, h);
    g.fillRect (area.getX() + w * 0.75f - 3.0f * s, area.getY(), 6.0f * s, h);
    g.setColour (rinkRed.withAlpha (a));
    g.fillRect (cx - 3.0f * s, area.getY(), 6.0f * s, h);
    g.fillRect (area.getX() + w * 0.04f, area.getY(), 2.0f * s, h);
    g.fillRect (area.getRight() - w * 0.04f - 2.0f * s, area.getY(), 2.0f * s, h);
    g.setColour (rinkBlue.withAlpha (a));
    g.drawEllipse (juce::Rectangle<float> (h * 0.5f, h * 0.5f).withCentre ({ cx, cy }), 2.0f * s);
    g.setColour (rinkRed.withAlpha (a * 1.4f));
    for (float fx : { 0.12f, 0.88f })
        for (float fy : { 0.28f, 0.72f })
        {
            const juce::Point<float> c { area.getX() + w * fx, area.getY() + h * fy };
            g.drawEllipse (juce::Rectangle<float> (h * 0.36f, h * 0.36f).withCentre (c), 1.5f * s);
            g.fillEllipse (juce::Rectangle<float> (6.0f * s, 6.0f * s).withCentre (c));
        }

    // Jersey number painted in the corner of the ice.
    g.setColour (col (pal.primary).withAlpha (0.07f));
    g.setFont (juce::FontOptions (120.0f * s, juce::Font::bold | juce::Font::italic));
    g.drawText (juce::String (number).paddedLeft ('0', 2), area.withTrimmedRight (18.0f * s).withTrimmedBottom (-14.0f * s),
                juce::Justification::bottomRight);

    }

    g.setColour (col (pal.primary).withAlpha (0.55f));
    g.drawRoundedRectangle (area.reduced (0.75f * s), corner, 1.5f * s);
}

void drawLedReadout (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label,
                     const juce::String& value, float s)
{
    g.setColour (juce::Colour (0xff050505));
    g.fillRoundedRectangle (area, 3.0f * s);
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawRoundedRectangle (area, 3.0f * s, 1.0f * s);
    auto r = area.reduced (2.0f * s);
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.setFont (juce::FontOptions (9.0f * s, juce::Font::bold));
    g.drawText (label, r.removeFromTop (r.getHeight() * 0.4f), juce::Justification::centred);
    g.setColour (juce::Colour (0xffffb020));
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f * s, juce::Font::bold));
    g.drawText (value, r, juce::Justification::centred);
}

void drawJerseyStripes (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    const float h = 3.0f * s;
    auto r = area.withTop (area.getBottom() - h * 4.0f);
    g.setColour (col (pal.primary));
    g.fillRect (r.removeFromTop (h * 1.5f));
    g.setColour (col (pal.accent));
    g.fillRect (r.removeFromTop (h));
    g.setColour (col (pal.secondary));
    g.fillRect (r.removeFromTop (h * 1.5f));
}

} // namespace afax::hockey
