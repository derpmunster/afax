#include "Shapes.h"
#include "effects/Takakontti.h"

namespace afax
{

namespace
{
    /** 0 at -48 dB and below, 1 at full scale. */
    float share (float db) { return juce::jlimit (0.0f, 1.0f, 1.0f + db / 48.0f); }

    /** An old car from behind. The boot lid stands as high as Boost asks for and shakes with the bass, the
        cone moves with it too, and the number plate says where the lift is. */
    void drawCar (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getX() + 2.0f * s;
        auto at = [&] (float x, float y) { return juce::Point<float> (left + x * s, o.getY() + y * s); };
        auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
        auto round = [&] (float x, float y, float w, float h, float corner) { g.fillRoundedRectangle (box (x, y, w, h), corner * s); };
        auto disc = [&] (float x, float y, float radius) { g.fillEllipse (instrument::circle (at (x, y), radius * s)); };

        const juce::Colour black (0xff17120f), rubber (0xff2b2522), glass (0xff3d4a50);
        const auto paint = r.on ? juce::Colour (0xfff1e8d3) : juce::Colour (0xffb9b2a4), shade = paint.darker (0.22f), chrome = inks.second;
        const float bass = r.on ? share (r.as<Takakontti>().getBassDb()) : 0.0f;

        // Tyres, roof and rear window.
        g.setColour (black);
        round (17.0f, 132.0f, 22.0f, 30.0f, 4.0f);
        round (121.0f, 132.0f, 22.0f, 30.0f, 4.0f);
        g.setColour (paint);
        g.fillPath (instrument::polygon ({ at (38.0f, 16.0f), at (122.0f, 16.0f), at (140.0f, 62.0f), at (20.0f, 62.0f) }));
        g.setColour (glass);
        g.fillPath (instrument::polygon ({ at (43.0f, 22.0f), at (117.0f, 22.0f), at (130.0f, 56.0f), at (30.0f, 56.0f) }));

        // The body, with the lamps.
        g.setColour (paint);
        round (8.0f, 58.0f, 144.0f, 84.0f, 7.0f);
        g.setColour (shade);
        g.fillRect (box (8.0f, 122.0f, 144.0f, 2.0f));
        for (float x : { 11.0f, 135.0f })
        {
            g.setColour (r.on ? juce::Colour (0xffb3221b) : inks.quiet);
            g.fillRect (box (x, 88.0f, 14.0f, 18.0f));
            g.setColour (r.on ? juce::Colour (0xffe8892b) : inks.quiet.brighter (0.2f));
            g.fillRect (box (x, 106.0f, 14.0f, 9.0f));
        }

        if (r.on)
        {
            // What is in the boot.
            g.setColour (black);
            g.fillRect (box (28.0f, 62.0f, 104.0f, 56.0f));
            g.setColour (inks.third.darker (0.45f));
            g.fillRect (box (31.0f, 64.0f, 98.0f, 54.0f));
            const float push = 1.0f + 0.16f * bass;
            g.setColour (chrome);
            disc (80.0f, 91.0f, 26.5f);
            g.setColour (rubber);
            disc (80.0f, 91.0f, 24.5f);
            g.setColour (juce::Colour (0xff57504a));
            disc (80.0f, 91.0f, 18.0f * push);
            g.setColour (inks.signal);
            disc (80.0f, 91.0f, 7.5f * push);
            for (float x : { 42.0f, 118.0f })
            {
                g.setColour (black);
                disc (x, 104.0f, 8.0f); // the box's ports
            }

            // The lid, seen from below: it hangs on the edge of the window.
            const float open = 26.0f + 1.4f * r.value ("boost") + 9.0f * bass, top = 62.0f - open;
            g.setColour (shade);
            g.fillPath (instrument::polygon ({ at (20.0f, top), at (140.0f, top), at (134.0f, 62.0f), at (26.0f, 62.0f) }));
            g.setColour (rubber);
            g.fillPath (instrument::polygon ({ at (29.0f, top + 6.0f), at (131.0f, top + 6.0f), at (127.0f, 59.0f), at (33.0f, 59.0f) }));
            g.setColour (paint);
            round (18.0f, top - 4.0f, 124.0f, 7.0f, 3.0f);
        }
        else
        {
            g.setColour (shade);
            for (auto line : { box (27.0f, 66.0f, 106.0f, 1.6f), box (27.0f, 66.0f, 1.6f, 52.0f), box (131.4f, 66.0f, 1.6f, 52.0f), box (27.0f, 116.4f, 106.0f, 1.6f) })
                g.fillRect (line);
            g.setColour (rubber);
            disc (80.0f, 108.0f, 3.2f); // the lock
        }

        // Bumper and number plate.
        g.setColour (chrome);
        round (3.0f, 126.0f, 154.0f, 12.0f, 4.0f);
        g.setColour (rubber);
        g.fillRect (box (6.0f, 131.0f, 148.0f, 2.5f));
        const auto plate = box (46.0f, 121.0f, 68.0f, 22.0f);
        g.setColour (black);
        g.fillRoundedRectangle (plate.expanded (1.5f), 3.0f);
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (plate, 2.0f);
        g.setColour (black);
        g.setFont (type::semibold (17.0f * s));
        g.drawText ("HZ-" + juce::String (juce::roundToInt (r.value ("frequency"))).paddedLeft ('0', 3), plate, juce::Justification::centred);
    }

    /** What Boost and Even Out do together, now. */
    void drawLift (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (graph).withTrimmedLeft (26.0f);
        constexpr float lowest = 20.0f, highest = 640.0f, top = 24.0f, bottom = -9.0f; // five octaves
        auto x = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log2 (hz / lowest) / std::log2 (highest / lowest); };
        auto y = [&] (float db) { return plot.getY() + plot.getHeight() * (top - juce::jlimit (bottom, top, db)) / (top - bottom); };

        g.setFont (type::regular (type::small));
        for (float db : { 0.0f, 6.0f, 12.0f, 18.0f })
        {
            g.setColour (inks.line);
            g.fillRect (plot.getX(), y (db) - 0.5f, plot.getWidth(), db > 0.0f ? 1.0f : 2.0f);
            g.setColour (inks.quiet);
            g.drawText ((db > 0.0f ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 28.0f, y (db) - 7.0f, 24.0f, 14.0f), juce::Justification::centredLeft);
        }
        for (float hz : { 40.0f, 80.0f, 160.0f, 320.0f })
        {
            g.setColour (inks.line);
            g.fillRect (x (hz) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (inks.quiet);
            g.drawText (juce::String ((int) hz) + (hz < 50.0f ? " Hz" : ""), juce::Rectangle<float> (44.0f, 14.0f).withCentre ({ x (hz), graph.getBottom() - 9.0f }), juce::Justification::centred);
        }

        const auto& effect = r.as<Takakontti>();
        const float lift = r.on ? effect.getLiftDb() : 0.0f, centre = r.value ("frequency");
        juce::Path curve;
        constexpr int points = 120;
        for (int k = 0; k <= points; ++k)
        {
            const float hz = lowest * std::pow (highest / lowest, (float) k / (float) points);
            const juce::Point<float> pt (x (hz), y (Takakontti::liftAt (hz, centre, lift)));
            if (k == 0)
                curve.startNewSubPath (pt);
            else
                curve.lineTo (pt);
        }
        g.setColour (inks.signal);
        g.strokePath (curve, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
        g.fillEllipse (instrument::circle ({ x (centre), y (lift) }, 5.0f));
        instrument::caption (g, graph, inks, "How much the lows are lifted, dB", (lift >= 0.05f ? "+" : "") + EffectBase::format (lift, EffectBase::Unit::dB));
    }

    /** The lifted lows, and the overtones that small speakers can play. */
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (area);
        const auto& effect = r.as<Takakontti>();
        const std::pair<const char*, float> columns[] { { "Bass", effect.getBassDb() }, { "Overtones", effect.getOvertonesDb() } };
        g.setFont (type::regular (type::small));
        for (int k = 0; k < 2; ++k)
        {
            const auto column = plot.withWidth (0.5f * plot.getWidth()).translated ((float) k * 0.5f * plot.getWidth(), 0.0f);
            const float level = r.on ? columns[k].second : -100.0f, height = (plot.getHeight() - 20.0f) * share (level);
            g.setColour (inks.quiet);
            g.fillRect (column.getCentreX() - 16.0f, plot.getBottom(), 32.0f, 1.0f);
            g.drawText (columns[k].first, column.withTop (plot.getBottom() + 3.0f).withHeight (14.0f), juce::Justification::centred);
            if (level > -60.0f)
                g.drawText (EffectBase::fixed (level, 0), column.withHeight (14.0f), juce::Justification::centred);
            g.setColour (inks.signal);
            g.fillRect (column.getCentreX() - 14.0f, plot.getBottom() - height, 28.0f, height);
        }
    }
} // namespace

/** Takakontti: a subwoofer in the boot of an old car. */
const Look bootLook {
    "Ready to rattle",
    "Boot shut (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // A bumper: chrome with a rubber strip.
        const auto edge = shapes::headerEdge (a, 7.0f);
        g.setColour (inks.second);
        g.fillRect (edge);
        g.setColour (juce::Colour (0xff17120f));
        g.fillRect (edge.withTrimmedTop (2.5f).withHeight (2.0f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawCar (g, a.object, inks, r);
        auto lift = a.graph;
        const auto meters = lift.removeFromRight (170.0f);
        g.setColour (inks.line);
        g.fillRect (meters.reduced (0.0f, 12.0f).withWidth (1.0f));
        drawLift (g, lift, inks, r);
        instrument::caption (g, meters, inks, "Level, dB");
        drawMeters (g, meters, inks, r);
    }
};

} // namespace afax
