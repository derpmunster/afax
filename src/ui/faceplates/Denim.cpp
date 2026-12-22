#include "Shapes.h"

namespace afax
{

/** Räyhääjä: Suomirock. Denim, orange stitching and a loud amplifier whose scale goes to eleven. */
const Look denimLook {
    "Loud",
    "Between songs (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Two rows of stitching along the leather, one along the seam above the pocket.
        g.setColour (inks.signal);
        shapes::dashes (g, a.header.getX() + 4.0f, a.header.getRight(), a.header.getBottom() - 9.0f, 8.0f, 4.0f, 1.8f);
        shapes::dashes (g, a.header.getX() + 4.0f, a.header.getRight(), a.header.getBottom() - 4.5f, 8.0f, 4.0f, 1.8f);
        shapes::dashes (g, a.footer.getX() + 4.0f, a.footer.getRight(), a.footer.getY() + 4.0f, 8.0f, 4.0f, 1.5f);
        if (a.object.isEmpty())
            return;

        // The amplifier: black cover, cream piping, meter above, speaker cloth below.
        const auto o = a.object;
        g.setColour (juce::Colour (0xff191512));
        g.fillRoundedRectangle (o, 6.0f);
        g.setColour (inks.second);
        g.drawRoundedRectangle (o.reduced (6.0f), 3.0f, 2.0f);
        const auto face = o.reduced (13.0f).withHeight (o.getHeight() * 0.52f);
        g.setColour (juce::Colour (0xfff1e4c3));
        g.fillRect (face);
        const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 14.0f);
        g.setFont (type::semibold (type::label));
        for (int k = 0; k <= 11; ++k)
        {
            const float angle = -0.84f + 1.68f * (float) k / 11.0f, radius = face.getHeight() - 8.0f;
            g.setColour (k > 9 ? inks.third : juce::Colour (0xff191512));
            shapes::hand (g, pivot, angle, radius, radius + (k % 2 == 1 || k == 0 ? 9.0f : 6.0f), k % 2 == 1 || k == 0 ? 2.2f : 1.3f);
            if (k == 0 || k == 5 || k == 11)
                g.drawText (juce::String (k), juce::Rectangle<float> (20.0f, 14.0f).withCentre (instrument::onCircle (pivot, angle, radius - 9.0f)), juce::Justification::centred);
        }
        // Speaker cloth.
        const auto cloth = o.reduced (13.0f).withTop (face.getBottom() + 8.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (cloth.toNearestInt());
        g.setColour (juce::Colour (0xff3b322a));
        g.fillRect (cloth);
        g.setColour (juce::Colour (0xff6a5a48));
        for (float x = cloth.getX() - cloth.getHeight(); x < cloth.getRight() + cloth.getHeight(); x += 7.0f)
        {
            g.drawLine (x, cloth.getY(), x + cloth.getHeight(), cloth.getBottom(), 1.0f);
            g.drawLine (x, cloth.getBottom(), x + cloth.getHeight(), cloth.getY(), 1.0f);
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto face = a.object.reduced (13.0f).withHeight (a.object.getHeight() * 0.52f);
        const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 14.0f);
        {
            const juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (face.toNearestInt());
            g.setColour (juce::Colour (0xff191512));
            shapes::hand (g, pivot, -0.84f + 1.68f * juce::jlimit (0.0f, 1.0f, r.on ? r.value ("drive") / 48.0f : 0.0f), 0.0f, face.getHeight() + 2.0f, 2.5f);
        }
        // The pilot light.
        g.setColour (r.on ? inks.third : juce::Colour (0xff4a2b26));
        g.fillEllipse (instrument::circle ({ a.object.getRight() - 24.0f, face.getBottom() + 18.0f }, 5.0f));

        instrument::caption (g, a.graph, inks, "Waveform after the amplifier", "Drive " + r.text ("drive"));
        instrument::waveform (g, a.graph, inks, r, 24.0f);
    }
};

} // namespace afax
