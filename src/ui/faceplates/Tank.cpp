#include "Shapes.h"

namespace afax
{

/** PaineKompura: a tyre compressor. The dial shows the gain reduction. */
const Look tankLook {
    "Up to pressure",
    "Valve closed (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        g.setColour (inks.second);
        g.fillRect (shapes::headerEdge (a, 4.0f));
        if (a.object.isEmpty())
            return;

        // The dial: a white face in a chrome rim, 0 to 20 dB.
        const auto c = a.object.getCentre();
        const float r = a.object.getHeight() * 0.5f;
        g.setColour (juce::Colour (0xffc9cdd0));
        g.fillEllipse (instrument::circle (c, r));
        g.setColour (juce::Colour (0xff8b9094));
        g.drawEllipse (instrument::circle (c, r - 6.0f), 1.5f);
        g.setColour (inks.second);
        g.fillEllipse (instrument::circle (c, r - 7.0f));
        g.setColour (inks.third);
        g.setFont (type::semibold (type::label));
        for (int db = 0; db <= 20; ++db)
        {
            const float angle = instrument::dialAngle ((float) db / 20.0f);
            const bool major = db % 5 == 0;
            shapes::hand (g, c, angle, r - (major ? 23.0f : 18.0f), r - 12.0f, major ? 2.5f : 1.2f);
            if (major)
                g.drawText (juce::String (db), juce::Rectangle<float> (24.0f, 16.0f).withCentre (instrument::onCircle (c, angle, r - 33.0f)), juce::Justification::centred);
        }
        juce::Path red;
        red.addCentredArc (c.x, c.y, r - 14.0f, r - 14.0f, 0.0f, instrument::dialAngle (0.6f), instrument::dialAngle (1.0f), true);
        g.setColour (inks.plate.withAlpha (0.55f));
        g.strokePath (red, juce::PathStrokeType (4.0f));
        if (r < 75.0f)
            return; // no room for the caption while Focus is open
        g.setColour (inks.third);
        g.setFont (type::regular (type::small));
        g.drawText ("Gain reduction", juce::Rectangle<float> (90.0f, 14.0f).withCentre (c.translated (0.0f, r * 0.20f)), juce::Justification::centred);
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto c = a.object.getCentre();
        const float radius = a.object.getHeight() * 0.5f;
        g.setColour (inks.third);
        g.setFont (type::semibold (radius < 75.0f ? type::value : 18.0f));
        g.drawText (juce::String (r.reductionDb, 1) + " dB", juce::Rectangle<float> (80.0f, 22.0f).withCentre (c.translated (0.0f, radius * 0.68f)), juce::Justification::centred);
        g.setColour (r.on ? inks.plate : inks.signal);
        shapes::hand (g, c, instrument::dialAngle (r.reductionDb / 20.0f), -14.0f, radius - 22.0f, 3.5f);
        g.setColour (inks.third);
        g.fillEllipse (instrument::circle (c, 7.0f));
    },
    false, true
};

} // namespace afax
