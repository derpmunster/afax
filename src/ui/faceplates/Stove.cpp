#include "Shapes.h"
#include "effects/Hella.h"

namespace afax
{

namespace
{
    const juce::Colour enamel (0xfffbf8ee), edge (0xffcfc8b2), iron (0xff24211f), glowing (0xffff5a1c), cold (0xff8fc3e0), pot (0xffb3261e);

    /** The stove from the front. Each knob has its ring: Low and High in front, Mid behind, and on the fourth the pot that
        Drive heats. A ring glows with what it adds and goes blue with what it takes away; the inner coils of Low are Low Cut. */
    void drawStove (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f;
        auto at = [&] (float x, float y) { return o.getTopLeft() + juce::Point<float> (x, y) * s; };
        auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };

        // The wall and its tiles.
        g.setColour (inks.second);
        g.fillRect (o);
        g.setColour (edge);
        for (float y = 6.0f; y < 70.0f; y += 22.0f)
            g.fillRect (box (0.0f, y, 164.0f, 1.2f));
        for (float x = 16.0f; x < 164.0f; x += 33.0f)
            g.fillRect (box (x, 0.0f, 1.2f, 70.0f));

        // The top, the front and the oven.
        g.setColour (enamel);
        g.fillPath (instrument::polygon ({ at (22.0f, 63.0f), at (142.0f, 63.0f), at (160.0f, 112.0f), at (4.0f, 112.0f) }));
        g.fillRect (box (4.0f, 115.0f, 156.0f, 49.0f));
        g.setColour (edge);
        g.fillRect (box (4.0f, 111.5f, 156.0f, 4.0f));
        g.setColour (iron);
        g.fillRect (box (18.0f, 142.0f, 128.0f, 22.0f));
        g.setColour (inks.third);
        g.fillRect (box (18.0f, 137.0f, 128.0f, 3.0f)); // the handle

        auto ring = [&] (float x, float y, float width, float outer, float inner)
        {
            const float flat = 0.34f;
            auto oval = [&] (float w) { return juce::Rectangle<float> (w * s, w * flat * s).withCentre (at (x, y)); };
            g.setColour (iron);
            g.fillEllipse (oval (width));
            for (int k = 0; k < 4; ++k)
            {
                const float db = k < 2 ? outer : inner, share = std::min (1.0f, std::pow (std::abs (db) / 12.0f, 0.6f));
                g.setColour (iron.brighter (0.35f).interpolatedWith (db > 0.0f ? glowing : cold, r.on ? share : 0.0f));
                g.drawEllipse (oval (width * (0.88f - 0.21f * (float) k)), (k % 2 == 0 ? 2.6f : 2.2f) * s * width / 56.0f);
            }
        };
        const float low = r.value ("low"), cut = r.value ("lowcut"), mid = r.value ("mid"), high = r.value ("high"), drive = r.value ("drive");
        ring (54.0f, 75.0f, 44.0f, mid, mid);
        ring (112.0f, 75.0f, 44.0f, 0.12f * drive, 0.12f * drive);
        ring (43.0f, 98.0f, 58.0f, low, cut > 0.0f ? -cut : low);
        ring (121.0f, 98.0f, 58.0f, high, high);

        // The pot, and steam as far as Drive bends the sound.
        const float boil = r.on ? r.as<Hella>().getBoil() : 0.0f;
        g.setColour (pot);
        g.fillRoundedRectangle (box (97.0f, 46.0f, 30.0f, 29.0f), 3.0f * s);
        g.fillRect (box (125.0f, 51.0f, 19.0f, 4.5f)); // its handle
        g.fillRect (box (109.5f, 36.5f, 5.0f, 4.0f));
        g.setColour (iron);
        const float lift = boil > 0.35f ? 2.0f * boil * std::abs (std::sin ((float) std::fmod (r.time * 5.0, 1000.0))) : 0.0f; // the lid rattles
        g.fillRoundedRectangle (box (95.0f, 40.5f - lift, 34.0f, 5.0f), 2.0f * s);
        if (boil > 0.03f)
        {
            g.setColour (juce::Colour (0xff8d8a7c));
            const float rise = 6.0f + 30.0f * boil;
            for (int k = 0; k < 3; ++k)
            {
                const float x = 102.0f + 10.0f * (float) k, sway = 3.0f * std::sin ((float) std::fmod (r.time * 0.4, 1.0) * juce::MathConstants<float>::twoPi + 1.7f * (float) k);
                juce::Path steam;
                steam.startNewSubPath (at (x, 35.0f));
                steam.cubicTo (at (x - 6.0f, 35.0f - 0.35f * rise), at (x + 6.0f + sway, 35.0f - 0.65f * rise), at (x + sway, 35.0f - rise));
                g.strokePath (steam, juce::PathStrokeType (2.6f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // Low, Mid, High and Drive, where their knobs stand.
        for (auto [x, turn] : { std::pair { 28.0f, 0.5f + low / 32.0f }, { 64.0f, 0.5f + mid / 32.0f }, { 100.0f, 0.5f + high / 32.0f }, { 136.0f, drive / 100.0f } })
        {
            const auto c = at (x, 126.0f);
            g.setColour (iron);
            g.fillEllipse (instrument::circle (c, 8.0f * s));
            g.setColour (enamel);
            shapes::hand (g, c, instrument::dialAngle (turn), 1.0f * s, 7.0f * s, 2.4f * s);
        }
    }

    /** The curve of all knobs, and thinner beside it what Low and Low Cut would do alone. */
    void drawCurve (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (graph).withTrimmedLeft (26.0f).withTrimmedTop (6.0f);
        constexpr float lowest = 20.0f, highest = 20000.0f;
        constexpr int points = 150;
        const auto& effect = r.as<Hella>();
        const auto all = effect.getCurve (Hella::Part::all, lowest, highest, points);
        float most = 0.0f;
        for (float db : all)
            most = std::max (most, std::abs (db));
        const float range = most > 11.5f ? 18.0f : 12.0f;
        auto x = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lowest) / std::log (highest / lowest); };
        auto y = [&] (float db) { return plot.getCentreY() - 0.5f * plot.getHeight() * juce::jlimit (-1.0f, 1.0f, db / range); };
        auto line = [&] (const std::vector<float>& db)
        {
            juce::Path p;
            for (int k = 0; k < points; ++k)
            {
                const juce::Point<float> pt (plot.getX() + plot.getWidth() * (float) k / (float) (points - 1), y (db[(size_t) k]));
                if (k == 0)
                    p.startNewSubPath (pt);
                else
                    p.lineTo (pt);
            }
            return p;
        };

        g.setFont (type::regular (type::small));
        for (float db = -range; db <= range; db += 6.0f)
        {
            g.setColour (std::abs (db) < 1.0f ? inks.quiet : inks.line);
            g.fillRect (plot.getX(), y (db) - 0.5f, plot.getWidth(), 1.0f);
            g.setColour (inks.quiet);
            g.drawText ((db > 0.0f ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 28.0f, y (db) - 7.0f, 24.0f, 14.0f), juce::Justification::centredLeft);
        }
        for (float hz : { 50.0f, 200.0f, 1000.0f, 5000.0f, 15000.0f })
        {
            g.setColour (inks.line);
            g.fillRect (x (hz) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (inks.quiet);
            g.drawText (hz < 1000.0f ? juce::String ((int) hz) + " Hz" : juce::String ((int) hz / 1000) + " kHz",
                        juce::Rectangle<float> (48.0f, 14.0f).withCentre ({ x (hz), graph.getBottom() - 9.0f }), juce::Justification::centred);
        }
        const bool both = r.value ("low") > 0.05f && r.value ("lowcut") > 0.05f;
        if (both)
        {
            g.setColour (inks.quiet);
            for (auto part : { Hella::Part::lowAlone, Hella::Part::lowCutAlone })
                g.strokePath (line (effect.getCurve (part, lowest, highest, points)), juce::PathStrokeType (1.4f));
        }
        g.setColour (inks.signal);
        g.strokePath (line (all), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
        instrument::caption (g, graph, inks, both ? "The curve, dB; thin: Low and Low Cut alone" : "The curve, dB", r.text ("model"));
    }
} // namespace

/** Hella: a kitchen stove from the seventies. */
const Look stoveLook {
    "All rings cold",
    "Dinner is served (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // The hem of a checked tea towel.
        const auto hem = shapes::headerEdge (a, 8.0f);
        g.setColour (pot);
        for (float x = hem.getX(); x < hem.getRight(); x += 8.0f)
            g.fillRect (juce::Rectangle<float> (x, hem.getY() + 4.0f, 4.0f, 4.0f).getIntersection (hem));
        g.setColour (pot.withAlpha (0.45f));
        for (float x = hem.getX(); x < hem.getRight(); x += 8.0f)
        {
            g.fillRect (juce::Rectangle<float> (x, hem.getY(), 4.0f, 4.0f).getIntersection (hem));
            g.fillRect (juce::Rectangle<float> (x + 4.0f, hem.getY() + 4.0f, 4.0f, 4.0f).getIntersection (hem));
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawStove (g, a.object, inks, r);
        drawCurve (g, a.graph, inks, r);
    }
};

} // namespace afax
