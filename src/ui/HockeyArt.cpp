#include "HockeyArt.h"

namespace afax::hockey
{

namespace
{
    juce::Colour col (std::uint32_t argb) { return juce::Colour (argb); }

} // namespace

int jerseyNumber (EffectId id) { return static_cast<int> (id) + 1; }

juce::String jerseyLabel (EffectId id)
{
    return "#" + juce::String (jerseyNumber (id)).paddedLeft ('0', 2);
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

void drawFooterBand (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    juce::ColourGradient face (col (pal.panel).brighter (0.06f), area.getX(), area.getY(),
                               col (pal.panel).darker (0.35f), area.getX(), area.getBottom(), false);
    g.setGradientFill (face);
    g.fillRect (area);

    // Team stripes along the top edge.
    g.setColour (col (pal.primary).withAlpha (0.85f));
    g.fillRect (area.getX(), area.getY(), area.getWidth(), 3.0f * s);
    g.setColour (col (pal.secondary).withAlpha (0.7f));
    g.fillRect (area.getX(), area.getY() + 5.0f * s, area.getWidth(), 1.5f * s);
}

void drawControlSurface (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal, float s)
{
    const float corner = 18.0f * s;
    juce::ColourGradient grad (col (pal.panel).brighter (0.05f), area.getCentreX(), area.getY(),
                               col (pal.background).darker (0.2f), area.getCentreX(), area.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (area, corner);

    // A soft top light, then a thin team-colour edge. Nothing else: the controls are the picture.
    juce::ColourGradient light (juce::Colours::white.withAlpha (0.05f), area.getCentreX(), area.getY(),
                                juce::Colours::transparentWhite, area.getCentreX(), area.getY() + area.getHeight() * 0.35f, false);
    g.setGradientFill (light);
    g.fillRoundedRectangle (area, corner);
    g.setColour (col (pal.primary).withAlpha (0.5f));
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
