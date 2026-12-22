#include "Shapes.h"

namespace afax
{

/** Shhh!: a silent isolation room. The sign lights up when something is hushed. */
const Look quietLook {
    "Silence",
    "Door open (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Acoustic foam: a row of wedges, lit from the left.
        const auto edge = shapes::headerEdge (a, 9.0f);
        for (float x = edge.getX(); x < edge.getRight(); x += 18.0f)
        {
            g.setColour (inks.plate.brighter (0.14f));
            g.fillPath (instrument::polygon ({ { x, edge.getBottom() }, { x + 9.0f, edge.getY() }, { x + 9.0f, edge.getBottom() } }));
            g.setColour (inks.plate.darker (0.25f));
            g.fillPath (instrument::polygon ({ { x + 9.0f, edge.getBottom() }, { x + 9.0f, edge.getY() }, { x + 18.0f, edge.getBottom() } }));
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        // A studio sign: dark while nothing happens, red while it works.
        const auto o = a.object;
        const float work = r.on ? juce::jlimit (0.0f, 1.0f, r.reductionDb / 3.0f) : 0.0f;
        const auto ground = inks.second.interpolatedWith (inks.third, work);
        const auto sign = o.withTrimmedTop (o.getHeight() * 0.07f).withTrimmedBottom (o.getHeight() * 0.07f);
        g.setColour (inks.second.darker (0.5f));
        g.fillRect (sign.getX() + 24.0f, o.getY(), 4.0f, 14.0f);
        g.fillRect (sign.getRight() - 28.0f, o.getY(), 4.0f, 14.0f);
        g.fillRect (sign);
        g.setColour (ground);
        g.fillRect (sign.reduced (5.0f));
        g.setColour (inks.ink.interpolatedWith (juce::Colours::white, work));
        g.setFont (type::semibold (o.getHeight() * 0.23f));
        const auto words = sign.reduced (10.0f);
        g.drawText (r.on ? "Quiet" : "Come", words.withTrimmedBottom (words.getHeight() * 0.5f), juce::Justification::centredBottom);
        g.drawText (r.on ? "please" : "on in", words.withTrimmedTop (words.getHeight() * 0.5f), juce::Justification::centredTop);

        instrument::caption (g, a.graph, inks, "Level, with what was hushed on top", r.status);
        instrument::levels (g, a.graph, inks, r, inks.quiet.interpolatedWith (inks.field, 0.35f), inks.third);
    },
    true, true
};

} // namespace afax
