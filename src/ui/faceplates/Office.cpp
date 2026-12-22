#include "Shapes.h"

namespace afax
{

/** Monistaja: an office copier. One sheet comes out for every voice. */
const Look officeLook {
    "Ready to copy",
    "Out of office (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // The printer's colour bar, as on the edge of a test sheet.
        auto bar = shapes::headerEdge (a, 4.0f);
        const float w = bar.getWidth() / 4.0f;
        for (auto c : { juce::Colour (0xff1fa3d8), inks.second, juce::Colour (0xfff2c81d), juce::Colour (0xff202326) })
        {
            g.setColour (c);
            g.fillRect (bar.removeFromLeft (w));
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        // The machine, from the front: feeder, glass, panel, two paper drawers and the output tray.
        const juce::Graphics::ScopedSaveState save (g);
        const float k = a.object.getHeight() / 164.0f;
        g.addTransform (juce::AffineTransform::scale (k).translated (a.object.getX(), a.object.getY()));
        const juce::Colour shell (0xfff6f4ee), shade (0xffc4c0b5), dark (inks.header);
        const int voices = juce::jlimit (1, 8, juce::roundToInt (r.gauge * 8.0f));
        auto box = [&] (juce::Colour c, float x, float y, float w, float h) { g.setColour (c); g.fillRect (x, y, w, h); };

        box (dark, 10, 8, 62, 16);      // document feeder
        box (shell, 4, 14, 26, 4);      // the original, going in
        box (dark, 0, 24, 112, 13);     // lid
        box (shell, 0, 42, 112, 34);    // scanner body
        box (shade, 0, 76, 112, 3);
        box (shell, 0, 79, 112, 78);
        box (dark, 0, 157, 112, 7);
        box (dark, 8, 50, 46, 14);      // display and start key
        box (r.on ? inks.signal : shade, 88, 50, 14, 14);
        for (float y : { 64.0f }) box (shade, 62, y - 12.0f, 18, 3);
        box (shade, 62, 58, 18, 3);
        for (float y : { 84.0f, 121.0f }) // paper drawers
        {
            box (shade, 6, y, 100, 32);
            box (shell, 8, y + 2, 96, 28);
            box (dark, 40, y + 12, 32, 5);
        }

        // The scanning light under the lid, once per sweep of the chorus.
        const float rate = juce::jmax (0.05f, r.value ("rate"));
        const float sweep = r.on ? 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * (float) std::fmod (r.time * rate, 1.0)) : 0.0f;
        box (inks.quiet, 2, 37, 108, 5);
        box (r.on ? juce::Colour (0xff4cc3f0) : shade, 4.0f + 82.0f * sweep, 37, 20, 5);

        // One sheet for every voice, the newest on top.
        box (dark, 112, 146, 50, 4);
        for (int v = 0; v < voices; ++v)
        {
            const float x = 114.0f + (v % 2 == 0 ? 0.0f : 4.0f), y = 138.0f - 9.0f * (float) v;
            box (v == voices - 1 && r.on ? inks.signal : shell, x, y, 42, 6);
            box (shade, x, y + 6.0f, 42, 1.5f);
        }
        g.addTransform (juce::AffineTransform::scale (k).translated (a.object.getX(), a.object.getY()).inverted());

        // Each voice's pitch over four seconds.
        const auto plot = instrument::plotArea (a.graph);
        constexpr float seconds = 4.0f;
        const float cents = r.status.fromFirstOccurrenceOf (", ", false, false).getFloatValue();
        instrument::timeAxis (g, a.graph, inks, seconds, 1.0f);
        g.setColour (inks.quiet);
        g.fillRect (plot.withHeight (1.0f).withY (plot.getCentreY() - 0.5f));
        instrument::caption (g, a.graph, inks, "Pitch of each voice", "Up to " + juce::String (juce::roundToInt (cents)) + " cents");
        const juce::Colour toner[] { inks.signal, inks.second, inks.third, inks.ink };
        const float height = plot.getHeight() * 0.48f * std::sqrt (juce::jlimit (0.0f, 1.0f, cents / 50.0f));
        for (int v = 0; v < voices; ++v)
        {
            juce::Path p;
            for (float x = 0.0f; x <= plot.getWidth(); x += 3.0f)
            {
                const float t = seconds * x / plot.getWidth() - (r.on ? (float) std::fmod (r.time, 1.0 / rate) : 0.0f);
                const float y = plot.getCentreY() - height * std::sin (juce::MathConstants<float>::twoPi * (rate * t + (float) v / (float) voices));
                if (x <= 0.0f) p.startNewSubPath (plot.getX(), y); else p.lineTo (plot.getX() + x, y);
            }
            g.setColour (r.on ? toner[v % 4] : inks.signal);
            g.strokePath (p, juce::PathStrokeType (v < 4 ? 2.5f : 1.5f));
        }
    }
};

} // namespace afax
