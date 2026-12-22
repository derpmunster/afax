#include "Shapes.h"

namespace afax
{

/** Murskaaja: the ball breaker. The harder the sound is crushed, the fewer bricks are left. */
const Look siteLook {
    "Demolition in progress",
    "Site closed (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        shapes::stripes (g, shapes::headerEdge (a, 9.0f), inks.headerInk, inks.header, 11.0f);
        if (a.object.isEmpty())
            return;
        // The ground, and the crane's mast and jib.
        const auto o = a.object;
        g.setColour (inks.line);
        g.fillRect (o.withTop (o.getBottom() - 4.0f));
        g.setColour (inks.signal);
        g.fillRect (o.getX() + 8.0f, o.getY(), 6.0f, o.getHeight() - 4.0f);
        g.fillRect (o.getX(), o.getY() + 6.0f, 90.0f, 6.0f);
        g.drawLine (o.getX() + 11.0f, o.getY() + 42.0f, o.getX() + 46.0f, o.getY() + 10.0f, 3.0f);
        g.fillRect (o.getX() + 2.0f, o.getBottom() - 12.0f, 18.0f, 8.0f);
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto o = a.object;
        const float crush = juce::jlimit (0.0f, 1.0f, r.gauge);
        const float s = o.getHeight() / 164.0f;

        // The wall: seven courses of four. Bricks go from the top and from the ball's side first.
        const float brickW = 18.0f * s, brickH = 17.0f * s;
        juce::Random rng (12);
        for (int row = 0; row < 7; ++row)
            for (int k = 0; k < 4; ++k)
            {
                const float strength = 0.62f * (float) row / 6.0f + 0.30f * (float) k / 3.0f + 0.12f * rng.nextFloat();
                if (crush > 0.08f + strength)
                    continue;
                const float x = o.getRight() - (float) (4 - k) * brickW + (row % 2 == 0 ? 0.0f : -brickW * 0.5f);
                const auto brick = juce::Rectangle<float> (x, o.getBottom() - 4.0f - (float) (7 - row) * brickH, brickW, brickH).reduced (1.0f)
                                       .getIntersection (o.withLeft (o.getRight() - 4.5f * brickW));
                g.setColour ((row + k) % 3 == 0 ? inks.second.brighter (0.12f) : inks.second);
                g.fillRect (brick);
            }
        // What has come down.
        const int rubble = juce::roundToInt (crush * 12.0f);
        for (int k = 0; k < rubble; ++k)
        {
            const float w = (5.0f + 7.0f * rng.nextFloat()) * s;
            juce::Path chip;
            chip.addRectangle (0.0f, -w * 0.6f, w, w * 0.6f);
            chip.applyTransform (juce::AffineTransform::rotation (0.5f * rng.nextFloat() - 0.25f)
                                     .translated (o.getX() + (52.0f + 80.0f * rng.nextFloat()) * s, o.getBottom() - 4.0f));
            g.setColour (inks.second.darker (0.25f * rng.nextFloat()));
            g.fillPath (chip);
        }

        // The ball hangs still at rest and leans into the wall as it works.
        const juce::Point<float> hook (o.getX() + 78.0f * s, o.getY() + 12.0f);
        const float loud = juce::jlimit (0.0f, 1.0f, (r.history[LevelHistory::size - 1].out + 40.0f) / 40.0f);
        const float angle = r.on ? -0.10f - 0.32f * crush * loud : 0.0f;
        const auto ball = hook + juce::Point<float> (-std::sin (angle), std::cos (angle)) * (86.0f * s);
        g.setColour (inks.third);
        g.drawLine ({ hook, ball }, 2.5f);
        g.fillEllipse (instrument::circle (ball, 23.0f * s));
        g.setColour (inks.plate);
        g.fillRect (juce::Rectangle<float> (12.0f * s, 5.0f * s).withCentre (ball.translated (0.0f, -20.0f * s)));

        instrument::caption (g, a.graph, inks, "Waveform after crushing", r.text ("bits") + ", " + r.text ("rate"));
        instrument::waveform (g, a.graph, inks, r, 12.0f);
    }
};

} // namespace afax
