#include "Shapes.h"
#include "effects/Takakontti.h"

namespace afax
{

namespace
{
    /** 0 at -48 dB and below, 1 at full scale. */
    float share (float db) { return juce::jlimit (0.0f, 1.0f, 1.0f + db / 48.0f); }

    juce::Path svg (const char* d) { return juce::Drawable::parseSVGPath (d); }

    /** A Finnish number plate: the blue EU band with its twelve stars and FIN, then the letters. */
    void drawPlate (juce::Graphics& g, juce::Rectangle<float> plate, const juce::String& text)
    {
        const juce::Colour black (0xff111111);
        const float h = plate.getHeight();
        g.setColour (black);
        g.fillRoundedRectangle (plate.expanded (0.06f * h), 0.16f * h);
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (plate, 0.12f * h);
        auto band = plate.withWidth (0.56f * h);
        g.setColour (juce::Colour (0xff0b3f9e));
        g.fillRect (band.reduced (0.0f, 0.04f * h));
        g.setColour (juce::Colour (0xffffd21f));
        for (int k = 0; k < 12; ++k)
            g.fillEllipse (instrument::circle (instrument::onCircle ({ band.getCentreX(), band.getY() + 0.35f * h }, juce::MathConstants<float>::twoPi * (float) k / 12.0f, 0.2f * h), 0.04f * h));
        g.setColour (juce::Colours::white);
        g.setFont (type::semibold (0.36f * h));
        g.drawText ("FIN", band.withTrimmedTop (0.6f * h).expanded (4.0f, 0.0f), juce::Justification::centred, false);
        g.setColour (black);
        g.setFont (type::semibold (0.84f * h));
        g.drawText (text, plate.withTrimmedLeft (band.getWidth()).expanded (2.0f, 0.0f), juce::Justification::centred, false);
    }

    /** Eetu's car from behind, an emerald green saloon from 2000. The boot lid stands as high as Boost asks
        for and shakes with the bass, and the cone moves with it. */
    void drawCar (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getX() + 2.0f * s;
        const auto place = juce::AffineTransform::scale (s).translated (left, o.getY());
        auto at = [&] (float x, float y) { return juce::Point<float> (left + x * s, o.getY() + y * s); };
        auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
        auto round = [&] (float x, float y, float w, float h, float corner) { g.fillRoundedRectangle (box (x, y, w, h), corner * s); };
        auto disc = [&] (float x, float y, float radius) { g.fillEllipse (instrument::circle (at (x, y), radius * s)); };
        /** A shape drawn for the left half, and its mirror image. */
        auto both = [&] (const juce::Path& p)
        {
            g.fillPath (p, place);
            g.fillPath (p, juce::AffineTransform::scale (-1.0f, 1.0f).translated (160.0f, 0.0f).followedBy (place));
        };
        auto whole = [&] (const juce::Path& p) { g.fillPath (p, place); };

        // Metallic paint is three flat greens: where the light falls, the colour itself, and the shade.
        auto painted = [&r] (juce::uint32 argb) { const juce::Colour c (argb); return r.on ? c : c.withMultipliedSaturation (0.35f); };
        const juce::Colour black (0xff121413), rubber (0xff262b29), glass (0xff27363a);
        const auto paint = painted (0xff0b6b4b), light = painted (0xff2f9a72), shade = painted (0xff074634);
        const float bass = r.on ? share (r.as<Takakontti>().getBassDb()) : 0.0f;

        static const auto roof = svg ("M22 62 C30 40 36 25 43 19 Q47 15 56 14 Q80 12 104 14 Q113 15 117 19 C124 25 130 40 138 62Z"),
                          window = svg ("M32 57 C38 41 42 31 47 25 Q49 22 55 21 Q80 19 105 21 Q111 22 113 25 C118 31 122 41 128 57 Q80 61 32 57Z"),
                          body = svg ("M10 72 Q13 60 25 57 Q80 52 135 57 Q147 60 150 72 L153 108 Q154 124 152 136 Q151 146 141 147 L19 147 Q9 146 8 136 Q6 124 7 108Z"),
                          shoulder = svg ("M14 69 Q17 61 27 59 Q80 54 133 59 Q143 61 146 69 Q143 64 133 62.5 Q80 58 27 62.5 Q17 64 14 69Z"),
                          lamp = svg ("M9.5 76 Q11 72 15 72 L30 72 Q33 72 33 76 L32 99 Q31.5 103 27 103 L11 103 Q7.6 103 7.8 99Z"),
                          clear = svg ("M8.3 91 L32.4 91 L32 99 Q31.5 103 27 103 L11 103 Q7.6 103 7.8 99Z"),
                          mirror = svg ("M21 50 Q19 44 12 44 Q5 45 6 52 Q7 57 13 57 L22 56Z");

        // Tyres, mirrors, roof and rear window.
        g.setColour (black);
        round (15.0f, 136.0f, 23.0f, 26.0f, 4.0f);
        round (122.0f, 136.0f, 23.0f, 26.0f, 4.0f);
        g.setColour (shade);
        both (mirror);
        g.setColour (paint);
        whole (roof);
        g.setColour (glass);
        whole (window);
        g.setColour (paint);
        whole (body);
        g.setColour (light);
        whole (shoulder);

        // The lamps go round the corners.
        g.setColour (r.on ? juce::Colour (0xffc3201b) : inks.quiet);
        both (lamp);
        g.setColour (r.on ? juce::Colour (0xfff2dcc4) : inks.quiet.brighter (0.5f));
        both (clear);

        if (r.on)
        {
            // What is in the boot.
            g.setColour (black);
            round (35.0f, 60.0f, 90.0f, 56.0f, 4.0f);
            g.setColour (juce::Colour (0xff59605c));
            round (38.0f, 62.0f, 84.0f, 52.0f, 2.0f);
            const float push = 1.0f + 0.16f * bass;
            g.setColour (inks.second);
            disc (80.0f, 88.0f, 24.5f);
            g.setColour (rubber);
            disc (80.0f, 88.0f, 22.5f);
            g.setColour (juce::Colour (0xff6a706d));
            disc (80.0f, 88.0f, 16.5f * push);
            g.setColour (inks.signal);
            disc (80.0f, 88.0f, 7.0f * push);
            g.setColour (black);
            for (float x : { 47.0f, 113.0f })
                disc (x, 102.0f, 6.5f); // the box's ports

            // The lid from below: it hangs on the edge of the window.
            const float open = 26.0f + 1.4f * r.value ("boost") + 9.0f * bass, top = 61.0f - open;
            g.setColour (shade);
            g.fillPath (instrument::polygon ({ at (25.0f, top), at (135.0f, top), at (129.0f, 61.0f), at (31.0f, 61.0f) }));
            g.setColour (rubber);
            g.fillPath (instrument::polygon ({ at (34.0f, top + 7.0f), at (126.0f, top + 7.0f), at (122.0f, 58.0f), at (38.0f, 58.0f) }));
            g.setColour (paint);
            round (22.0f, top - 5.0f, 116.0f, 9.0f, 4.0f);
            g.setColour (light);
            round (26.0f, top - 4.0f, 108.0f, 2.2f, 1.1f);
        }
        else
        {
            g.setColour (shade);
            g.strokePath (svg ("M36 60 L36 108 Q36 114 42 114 L118 114 Q124 114 124 108 L124 60"), juce::PathStrokeType (1.6f * s), place);
            g.setColour (inks.second);
            round (56.0f, 93.0f, 48.0f, 3.0f, 1.0f); // the handle's trim
            g.setColour (rubber);
            disc (80.0f, 103.0f, 2.8f); // the lock
        }

        // A bumper in the car's own colour.
        g.setColour (shade);
        g.fillRect (box (8.0f, 117.0f, 144.0f, 1.8f));
        g.setColour (light);
        g.fillRect (box (9.0f, 119.6f, 142.0f, 1.8f));
        g.setColour (black);
        round (30.0f, 142.0f, 100.0f, 7.0f, 3.0f);
        drawPlate (g, box (37.5f, 122.5f, 85.0f, 19.0f), "LOW-3455");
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
        instrument::caption (g, graph, inks, "How much the lows are lifted, dB",
                             (lift >= 0.05f ? "+" : "") + EffectBase::format (lift, EffectBase::Unit::dB) + " at " + EffectBase::fixed (centre, 0) + " Hz");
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

/** Takakontti: a subwoofer in the boot of Eetu's car. */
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
