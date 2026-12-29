#include "Shapes.h"
#include "effects/Tuiske.h"

namespace afax
{

namespace
{
    /** A row of snowdrifts: white from the wavy line down to `bottom`. */
    juce::Path drifts (float left, float right, float top, float height, float length, float bottom)
    {
        juce::Path p;
        p.startNewSubPath (left, bottom);
        p.lineTo (left, top + height);
        for (float x = left; x < right; x += length) // each one is steep on the side the wind doesn't reach
        {
            p.cubicTo (x + 0.35f * length, top + height, x + 0.55f * length, top, x + 0.78f * length, top);
            p.quadraticTo (x + 0.86f * length, top + height, x + length, top + height);
        }
        p.lineTo (right + length, bottom);
        p.closeSubPath();
        return p;
    }

    /** A windsock on a fell, beside a cabin. It fills with what is added at the top right now, and the snow flies as
        hard as that, so on an S both drop. The drift grows with Crush. */
    void drawFell (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f;
        auto at = [&] (float x, float y) { return o.getTopLeft() + juce::Point<float> (x, y) * s; };
        auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
        const auto& effect = r.as<Tuiske>();
        const float wind = r.on ? effect.getWind() : 0.0f;
        const juce::Colour snow (0xfff8fbfd), shade (0xffc3d5e2), storm (0xff45637c), distant (0xff64829a), clear (0xff9fc0d6), dark (0xff14202c);

        g.setColour (r.on ? storm : clear);
        g.fillRect (o);
        if (! r.on) // the sun hardly gets up in winter
        {
            g.setColour (juce::Colour (0xfff6d9a0));
            g.fillEllipse (instrument::circle (at (118.0f, 92.0f), 15.0f * s));
        }
        // The next fell.
        g.setColour (r.on ? distant : shade);
        juce::Path fell;
        fell.startNewSubPath (at (0.0f, 122.0f));
        fell.quadraticTo (at (48.0f, 74.0f), at (92.0f, 100.0f));
        fell.quadraticTo (at (126.0f, 88.0f), at (164.0f, 118.0f));
        fell.lineTo (at (164.0f, 164.0f));
        fell.lineTo (at (0.0f, 164.0f));
        g.fillPath (fell);

        // A cabin with its light on.
        g.setColour (juce::Colour (0xff9c2f22));
        g.fillRect (box (100.0f, 112.0f, 46.0f, 34.0f));
        g.setColour (snow);
        g.fillRect (box (99.0f, 112.0f, 3.0f, 34.0f));
        g.fillRect (box (144.0f, 112.0f, 3.0f, 34.0f));
        g.setColour (dark);
        g.fillRect (box (131.0f, 90.0f, 7.0f, 16.0f));
        g.setColour (snow);
        g.fillPath (instrument::polygon ({ at (92.0f, 114.0f), at (104.0f, 97.0f), at (142.0f, 97.0f), at (154.0f, 114.0f) }));
        g.fillRect (box (113.0f, 120.0f, 20.0f, 16.0f));
        g.setColour (r.on ? juce::Colour (0xffffc75a) : dark);
        for (float x : { 115.0f, 124.0f })
            g.fillRect (box (x, 122.0f, 7.0f, 12.0f));

        // The pole and the sock. It hangs when nothing is lifted.
        const juce::Point<float> top (34.0f, 30.0f);
        g.setColour (dark);
        g.fillRect (box (30.0f, 22.0f, 4.0f, 130.0f));
        const float angle = juce::degreesToRadians (84.0f - 82.0f * std::pow (wind, 0.6f));
        const juce::Point<float> along (std::cos (angle), std::sin (angle)), across (-along.y, along.x);
        constexpr int pieces = 5;
        for (int k = 0; k < pieces; ++k)
        {
            auto edge = [&] (int j, float side)
            {
                const float t = (float) j / (float) pieces;
                const auto pt = top + along * (78.0f * t) + across * (side * (12.5f - 6.5f * t) + 12.5f * (1.0f - wind) * 0.12f);
                return at (pt.x, pt.y);
            };
            g.setColour (k % 2 == 0 ? (r.on ? juce::Colour (0xffe8541c) : inks.signal) : snow);
            g.fillPath (instrument::polygon ({ edge (k, -1.0f), edge (k + 1, -1.0f), edge (k + 1, 1.0f), edge (k, 1.0f) }));
        }

        // Snow in the air.
        if (wind > 0.02f)
        {
            const float gone = effect.getTravelled();
            const int flakes = juce::roundToInt (16.0f + 74.0f * wind);
            g.setColour (snow);
            for (int k = 0; k < flakes; ++k)
            {
                const float across1 = 0.5f + 0.5f * dsp::randomAt (3 * k), down = 0.5f + 0.5f * dsp::randomAt (3 * k + 1), speed = 0.6f + 0.1f * (float) (k % 8);
                const float x = 190.0f * (across1 + speed * gone - std::floor (across1 + speed * gone)) - 20.0f;
                const float length = (3.0f + 17.0f * wind) * (0.6f + 0.1f * (float) (k % 7)), y = 150.0f * down + 0.1f * x;
                g.drawLine ({ at (x, y), at (x + length, y + 0.12f * length) }, (k % 3 == 0 ? 2.4f : 1.5f) * s);
            }
        }

        const float deep = r.on ? 0.24f * r.value ("crush") : 0.0f;
        const float ground = 146.0f - deep;
        g.setColour (shade);
        g.fillPath (drifts (at (-40.0f, 0.0f).x, at (164.0f, 0.0f).x, at (0.0f, ground - 5.0f).y, 9.0f * s, 118.0f * s, at (0.0f, 170.0f).y));
        g.setColour (snow);
        g.fillPath (drifts (at (0.0f, 0.0f).x, at (164.0f, 0.0f).x, at (0.0f, ground).y, 10.0f * s, 92.0f * s, at (0.0f, 170.0f).y));
    }

    /** What is added at every frequency: now as snow that lies there, and the line up to which it can get. */
    void drawLift (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (graph).withTrimmedLeft (26.0f);
        constexpr float lowest = 50.0f, highest = 20000.0f;
        const auto& effect = r.as<Tuiske>();
        const float top = std::max (18.0f, 6.0f * std::ceil ((effect.liftAt (highest, true) + 0.5f) / 6.0f)); // both bands at full are more
        auto x = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lowest) / std::log (highest / lowest); };
        auto y = [&] (float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, top, db) / top; };

        juce::Path now, most;
        constexpr int points = 140;
        for (int k = 0; k <= points; ++k)
        {
            const float hz = lowest * std::pow (highest / lowest, (float) k / (float) points);
            const juce::Point<float> a (x (hz), y (r.on ? effect.liftAt (hz, false) : 0.0f)), b (x (hz), y (effect.liftAt (hz, true)));
            if (k == 0)
            {
                now.startNewSubPath (a);
                most.startNewSubPath (b);
            }
            else
            {
                now.lineTo (a);
                most.lineTo (b);
            }
        }
        juce::Path lying (now);
        lying.lineTo (plot.getBottomRight());
        lying.lineTo (plot.getBottomLeft());
        lying.closeSubPath();
        g.setColour (inks.second);
        g.fillPath (lying);

        g.setFont (type::regular (type::small));
        for (float db = 0.0f; db <= top; db += 6.0f)
        {
            g.setColour (inks.line);
            g.fillRect (plot.getX(), y (db) - 0.5f, plot.getWidth(), db > 0.0f ? 1.0f : 2.0f);
            g.setColour (inks.quiet);
            g.drawText ((db > 0.0f ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 28.0f, y (db) - 7.0f, 24.0f, 14.0f), juce::Justification::centredLeft);
        }
        for (float hz : { 100.0f, 300.0f, 1000.0f, 3000.0f, 9000.0f })
        {
            g.setColour (inks.line);
            g.fillRect (x (hz) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (inks.quiet);
            g.drawText (hz < 1000.0f ? juce::String ((int) hz) + (hz < 200.0f ? " Hz" : "") : juce::String ((int) hz / 1000) + " kHz",
                        juce::Rectangle<float> (48.0f, 14.0f).withCentre ({ x (hz), graph.getBottom() - 9.0f }), juce::Justification::centred);
        }
        g.setColour (inks.quiet);
        g.strokePath (most, juce::PathStrokeType (1.4f));
        g.setColour (inks.signal);
        g.strokePath (now, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
        instrument::caption (g, graph, inks, "What is added now, and at most, dB", "+" + EffectBase::fixed (r.on ? std::max (0.0f, effect.liftAt (14000.0f, false)) : 0.0f, 1) + " dB at 14 kHz");
    }

    /** How much of the lift an S loses, and what Crush does. */
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (area);
        const auto& effect = r.as<Tuiske>();
        const float held = r.on ? effect.getGuard() : 0.0f, crush = r.on ? effect.getCrushDb() : 0.0f;
        const float bottom = plot.getBottom(), height = plot.getHeight() - 20.0f, half = 0.5f * plot.getWidth();
        g.setFont (type::regular (type::small));
        for (int k = 0; k < 2; ++k)
        {
            const auto column = plot.withWidth (half).translated ((float) k * half, 0.0f);
            const bool isCrush = k == 1;
            // An S is held back from the top down; Crush goes both ways from the middle.
            const float middle = isCrush ? bottom - 0.6f * height : bottom - height;
            const float to = isCrush ? middle - 0.4f * height * juce::jlimit (-1.5f, 1.0f, crush / 16.0f) : middle + height * held;
            g.setColour (inks.quiet);
            g.fillRect (column.getCentreX() - 16.0f, middle - 0.5f, 32.0f, 1.0f);
            g.drawText (isCrush ? "Crush" : "S held back", column.withTop (bottom + 3.0f).withHeight (14.0f), juce::Justification::centred);
            const bool something = isCrush ? std::abs (crush) >= 0.05f : held >= 0.005f;
            if (something)
                g.drawText (isCrush ? (crush > 0.0f ? "+" : "") + EffectBase::fixed (crush, 0) + " dB" : juce::String (juce::roundToInt (100.0f * held)) + " %",
                            column.withHeight (14.0f), juce::Justification::centred);
            g.setColour (inks.signal);
            g.fillRect (juce::Rectangle<float> ({ column.getCentreX() - 14.0f, middle }, { column.getCentreX() + 14.0f, to }));
        }
    }
} // namespace

/** Tuiske: snow that the wind drives. */
const Look blizzardLook {
    "Snow on its way",
    "Clear skies (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Snow that has drifted against the header.
        const auto edge = shapes::headerEdge (a, 8.0f);
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (edge.toNearestInt());
        g.setColour (inks.second);
        g.fillPath (drifts (edge.getX() - 20.0f, edge.getRight(), edge.getY() + 0.5f, 5.5f, 75.0f, edge.getBottom()));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawFell (g, a.object, inks, r);
        auto lift = a.graph;
        const auto meters = lift.removeFromRight (170.0f);
        g.setColour (inks.line);
        g.fillRect (meters.reduced (0.0f, 12.0f).withWidth (1.0f));
        drawLift (g, lift, inks, r);
        instrument::caption (g, meters, inks, "S Guard and Crush");
        drawMeters (g, meters, inks, r);
    }
};

} // namespace afax
