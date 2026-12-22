#include "Shapes.h"

namespace afax
{

/** Iikuu: the squared paper of an exam, with a red margin. The curve is the answer. */
const Look examLook {
    "Which shape comes next?",
    "Pencils down (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        const auto page = a.window.withTop (a.header.getBottom());
        g.setColour (inks.plate.interpolatedWith (juce::Colour (0xff5b8fd6), 0.22f));
        for (float x = 0.0f; x < page.getRight(); x += 12.0f)
            g.fillRect (x, page.getY(), 1.0f, page.getHeight());
        for (float y = page.getY(); y < page.getBottom(); y += 12.0f)
            g.fillRect (page.getX(), y, page.getWidth(), 1.0f);
        g.setColour (inks.second);
        g.fillRect (12.0f, page.getY(), 1.5f, page.getHeight());
        g.fillRect (shapes::headerEdge (a, 3.0f));
        g.setColour (inks.line);
        g.fillRect (a.body.withHeight (1.0f));
        g.fillRect (a.footer.withHeight (1.0f));
    }
};

} // namespace afax
