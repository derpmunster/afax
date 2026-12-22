#include "Shapes.h"

namespace afax
{

/** Kuri-Kalle: an accountant's ledger. Whatever goes over budget is cut, in red. */
const Look ledgerLook {
    "Within budget",
    "Out for coffee (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Green-bar paper with punched edges.
        const float row = 24.0f;
        g.setColour (inks.plate.interpolatedWith (inks.second, 0.24f));
        for (float y = a.body.getY() + 1.0f; y < a.window.getBottom(); y += 2.0f * row)
            g.fillRect (a.window.getX(), y, a.window.getWidth(), row);
        g.setColour (inks.line);
        g.fillRect (a.body.withHeight (1.0f));
        g.fillRect (a.footer.withHeight (1.0f));
        for (float x : { a.window.getX() + 9.0f, a.window.getRight() - 9.0f })
            for (float y = a.body.getY() + 12.0f; y < a.window.getBottom() - 20.0f; y += row)
                g.fillEllipse (instrument::circle ({ x, y }, 3.5f));
        g.setColour (inks.plate.interpolatedWith (inks.ink, 0.09f));
        g.fillRect (a.graph);
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        {
            // The adding machine prints what has been cut.
            const juce::Graphics::ScopedSaveState save (g);
            const float s = a.object.getHeight() / 164.0f;
            g.addTransform (juce::AffineTransform::scale (s).translated (a.object.getX(), a.object.getY()));
            auto box = [&] (juce::Colour c, float x, float y, float w, float h) { g.setColour (c); g.fillRect (x, y, w, h); };
            const juce::Colour paper (0xffffffff), dark (inks.header), key (0xffdfe7da);
            box (inks.line, 27, 2, 102, 72);
            box (paper, 26, 0, 102, 74);
            g.setFont (type::regular (type::small));
            g.setColour (inks.quiet);
            g.drawText ("Over the limit", juce::Rectangle<float> (34, 8, 86, 14), juce::Justification::centredLeft);
            g.setFont (type::semibold (24.0f));
            g.setColour (r.on && r.reductionDb >= 0.05f ? inks.signal : inks.ink);
            g.drawText ((r.reductionDb >= 0.05f ? "-" : "") + juce::String (r.reductionDb, 1) + " dB", juce::Rectangle<float> (34, 28, 86, 30), juce::Justification::centredRight);
            box (dark, 0, 68, 154, 96);
            box (dark.darker (0.5f), 16, 68, 122, 7);
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 5; ++x)
                    box (x == 4 ? inks.signal : key, 14.0f + 26.0f * (float) x, 86.0f + 24.0f * (float) y, 21, 18);
        }

        instrument::caption (g, a.graph, inks, "Level, with what was cut in red", "Ceiling " + r.text ("ceiling"));
        instrument::levels (g, a.graph, inks, r, inks.header.interpolatedWith (inks.plate, 0.35f), inks.signal);
    },
    true, true
};

} // namespace afax
