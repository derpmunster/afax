#include "Shapes.h"

namespace afax
{

/** Suodatin: a car garage. Steel, hazard tape and tread plate; the filter curve is the instrument. */
const Look garageLook {
    "Engine running",
    "On the lift (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        shapes::stripes (g, shapes::headerEdge (a, 8.0f), inks.second, inks.header, 10.0f);
        // Tread plate under the global controls: short raised bars, turned every other way.
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (a.footer.withTrimmedTop (1.0f).toNearestInt());
        g.setColour (inks.plate.interpolatedWith (inks.ink, 0.045f));
        int row = 0;
        for (float y = a.footer.getY() + 9.0f; y < a.footer.getBottom() + 10.0f; y += 15.0f, ++row)
        {
            int column = row;
            for (float x = a.footer.getX() + 4.0f; x < a.footer.getRight() + 10.0f; x += 15.0f, ++column)
            {
                juce::Path bar;
                bar.addRectangle (-6.0f, -1.3f, 12.0f, 2.6f);
                bar.applyTransform (juce::AffineTransform::rotation (column % 2 == 0 ? 0.78f : -0.78f).translated (x, y));
                g.fillPath (bar);
            }
        }
    }
};

} // namespace afax
