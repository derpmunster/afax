#include "Shapes.h"

namespace afax
{

/** Maisteri: a university book. Green cloth, gold foil and a red ribbon. */
const Look bookLook {
    "Ready",
    "Library closed (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Two foil lines, thick and thin, as on a spine.
        const auto edge = shapes::headerEdge (a, 7.0f);
        g.setColour (inks.signal);
        g.fillRect (edge.withHeight (3.0f));
        g.fillRect (edge.withTrimmedTop (5.0f).withHeight (1.0f));
        // The ribbon between the pages.
        const float x = a.window.getX() + 7.0f;
        g.setColour (inks.third);
        g.fillPath (instrument::polygon ({ { x, a.header.getBottom() }, { x + 9.0f, a.header.getBottom() }, { x + 9.0f, a.header.getBottom() + 78.0f },
                                           { x + 4.5f, a.header.getBottom() + 71.0f }, { x, a.header.getBottom() + 78.0f } }));
    }
};

} // namespace afax
