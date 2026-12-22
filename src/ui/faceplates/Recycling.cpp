#include "Shapes.h"

namespace afax
{

/** MultiKompro: a recycling centre. The press squeezes three sorted bales, one for each band. */
const Look recyclingLook {
    "Sorting",
    "Closed for the day (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // The three sorting colours of the bands, low to high.
        auto edge = shapes::headerEdge (a, 5.0f);
        const float w = edge.getWidth() / 3.0f;
        for (auto c : { inks.third, inks.second, juce::Colour (0xffe0a72a) })
        {
            g.setColour (c);
            g.fillRect (edge.removeFromLeft (w));
        }
        if (a.object.isEmpty())
            return;
        // The press: a frame, a bed and two guide rails.
        const auto o = a.object;
        g.setColour (inks.header);
        g.fillRect (o.withHeight (14.0f));
        g.fillRect (o.withTop (o.getBottom() - 14.0f));
        g.fillRect (o.withWidth (10.0f));
        g.fillRect (o.withLeft (o.getRight() - 10.0f));
        g.setColour (inks.plate.interpolatedWith (inks.ink, 0.16f));
        g.fillRect (o.reduced (10.0f, 14.0f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        static const std::array<const char*, 3> names { "Low", "Mid", "High" };
        const juce::Colour colours[] { inks.third, inks.second, juce::Colour (0xffe0a72a) };
        const juce::Colour rest = inks.signal;
        auto reduction = [&] (size_t k) { return r.on && k < r.bandReductionDb.size() ? r.bandReductionDb[k] : 0.0f; };

        // Each bale gets flatter with its own band's reduction; the plate rests on top.
        const auto bed = a.object.reduced (18.0f, 14.0f);
        const float full = (bed.getHeight() - 30.0f) / 3.0f;
        float y = bed.getBottom();
        for (size_t k = 0; k < 3; ++k)
        {
            const float h = full * (1.0f - 0.72f * juce::jlimit (0.0f, 1.0f, reduction (k) / 12.0f));
            const auto bale = juce::Rectangle<float> (bed.getX(), y - h, bed.getWidth(), h).reduced (0.0f, 1.0f);
            g.setColour (r.on ? colours[k] : rest);
            g.fillRect (bale);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); // the wires that hold it
            for (float f : { 0.25f, 0.5f, 0.75f })
                g.fillRect (bale.getX() + bale.getWidth() * f - 1.0f, bale.getY(), 2.0f, bale.getHeight());
            y -= h;
        }
        g.setColour (inks.header);
        g.fillRect (bed.getX() - 4.0f, y - 9.0f, bed.getWidth() + 8.0f, 8.0f);
        g.setColour (juce::Colour (0xff9aa39c));
        g.fillRect (bed.getCentreX() - 7.0f, a.object.getY() + 14.0f, 14.0f, juce::jmax (0.0f, y - 9.0f - a.object.getY() - 14.0f));

        // The weighing slip: how much each band is taken down.
        instrument::caption (g, a.graph, inks, "Taken off each band", "0 to 24 dB");
        const auto plot = instrument::plotArea (a.graph).withTrimmedBottom (-8.0f);
        const float row = plot.getHeight() / 3.0f;
        for (size_t k = 0; k < 3; ++k)
        {
            auto lane = plot.withY (plot.getY() + row * (float) (2 - k)).withHeight (row).reduced (0.0f, 6.0f);
            g.setColour (inks.ink);
            g.setFont (type::medium (type::value));
            g.drawText (names[k], lane.removeFromLeft (46.0f), juce::Justification::centredLeft);
            g.drawText (juce::String (reduction (k), 1) + " dB", lane.removeFromRight (70.0f), juce::Justification::centredRight);
            g.setColour (inks.line);
            g.fillRect (lane);
            g.setColour (r.on ? colours[k] : rest);
            g.fillRect (lane.withWidth (lane.getWidth() * juce::jlimit (0.0f, 1.0f, reduction (k) / 24.0f)));
            g.setColour (inks.field);
            for (float db : { 6.0f, 12.0f, 18.0f })
                g.fillRect (lane.getX() + lane.getWidth() * db / 24.0f, lane.getY(), 1.5f, lane.getHeight());
        }
    },
    true, true
};

} // namespace afax
