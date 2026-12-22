#include "Shapes.h"

namespace afax
{

/** Nakkimuki: the hot dog cup itself. It fills as Fat rises. */
const Look cupLook {
    "Order up",
    "Kiosk closed (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // A line of mustard.
        juce::Path mustard;
        const float y = a.header.getBottom() - 6.0f;
        mustard.startNewSubPath (a.header.getX() - 10.0f, y);
        bool up = true;
        for (float x = a.header.getX(); x < a.header.getRight() + 20.0f; x += 11.0f, up = ! up)
            mustard.quadraticTo (x - 5.5f, y + (up ? -7.0f : 7.0f), x, y);
        g.setColour (inks.second);
        g.strokePath (mustard, juce::PathStrokeType (3.6f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto o = a.object;
        const float s = o.getHeight() / 164.0f, fat = r.value ("fat") / 100.0f;
        const auto cx = o.getX() + 78.0f * s, rim = o.getY() + 66.0f * s, base = o.getBottom();

        // Up to seven little hot dogs, each rising out of the cup in turn.
        static constexpr float places[] { 0.0f, -30.0f, 28.0f, -15.0f, 15.0f, -44.0f, 43.0f };
        static constexpr float leans[] { 0.03f, -0.10f, 0.12f, -0.05f, 0.08f, -0.16f, 0.17f };
        for (int k = 6; k >= 0; --k)
        {
            const float out = juce::jlimit (0.0f, 1.0f, fat * 7.0f - (float) k + 0.35f);
            if (out <= 0.0f)
                continue;
            juce::Path nakki;
            nakki.addRoundedRectangle (-10.0f * s, -56.0f * s * out - 4.0f * s, 20.0f * s, 100.0f * s, 10.0f * s);
            nakki.applyTransform (juce::AffineTransform::rotation (leans[k]).translated (cx + places[k] * s, rim));
            g.setColour (k % 2 == 0 ? inks.third : inks.third.brighter (0.18f));
            g.fillPath (nakki);
            juce::Path shine;
            shine.addRoundedRectangle (-6.0f * s, -50.0f * s * out, 3.0f * s, 34.0f * s * out, 1.5f * s);
            shine.applyTransform (juce::AffineTransform::rotation (leans[k]).translated (cx + places[k] * s, rim));
            g.setColour (inks.third.brighter (0.7f));
            g.fillPath (shine);
        }

        // The cup, striped.
        const float top = 62.0f * s, bottom = 44.0f * s;
        g.setColour (juce::Colour (0xfffffdf8));
        g.fillPath (instrument::polygon ({ { cx - top, rim }, { cx + top, rim }, { cx + bottom, base }, { cx - bottom, base } }));
        g.setColour (r.on ? juce::Colour (0xffc42a20) : inks.signal);
        for (int k = 0; k < 9; k += 2)
        {
            const float l = -1.0f + 2.0f * (float) k / 9.0f, h = l + 2.0f / 9.0f;
            g.fillPath (instrument::polygon ({ { cx + top * l, rim }, { cx + top * h, rim }, { cx + bottom * h, base }, { cx + bottom * l, base } }));
        }
        g.fillRect (cx - top - 3.0f * s, rim - 3.0f * s, 2.0f * top + 6.0f * s, 6.0f * s);

        instrument::caption (g, a.graph, inks, "Waveform after fattening", "Fat " + r.text ("fat"));
        instrument::waveform (g, a.graph, inks, r, 30.0f);
    }
};

} // namespace afax
