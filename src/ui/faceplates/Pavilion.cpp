#include "Shapes.h"
#include "effects/Hanuri.h"

namespace afax
{

namespace
{
    constexpr int mostEchoes = 9;

    /** The echoes that are louder than -36 dB, as the controls have it. */
    int echoesOf (const Reading& r)
    {
        const float back = r.value ("feedback") / 100.0f;
        if (back < 0.0159f)
            return 1;
        return back >= 1.0f ? mostEchoes : juce::jlimit (1, mostEchoes, 1 + (int) (-36.0f / juce::Decibels::gainToDecibels (back)));
    }

    /** An accordion on the stage of a dance pavilion by a lake. The bellows are open as far as the voices are moved right now,
        the buttons show by how many half steps, and one lamp is lit for every echo. */
    void drawStage (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getCentreX() - 82.0f * s;
        auto at = [&] (float x, float y) { return juce::Point<float> (left + x * s, o.getY() + y * s); };
        auto rect = [&] (float x, float y, float w, float h, juce::Colour c, float corner = 0.0f)
        {
            g.setColour (c);
            const juce::Rectangle<float> box (at (x, y), at (x + w, y + h));
            if (corner > 0.0f) g.fillRoundedRectangle (box, corner * s); else g.fillRect (box);
        };
        auto disc = [&] (float x, float y, float radius, juce::Colour c) { g.setColour (c); g.fillEllipse (instrument::circle (at (x, y), radius * s)); };
        auto quad = [&] (juce::Point<float> a, juce::Point<float> b, juce::Point<float> c, juce::Point<float> d, juce::Colour col) { g.setColour (col); g.fillPath (instrument::polygon ({ a, b, c, d })); };

        const juce::Colour night (0xff24405a), lake (0xff6f9fb5), wood (0xffe9dcc0), seam (0xffcdbb98), spruce (0xff173a30), floor (0xff9a6440), gap (0xff7b4c2f),
                           cloth (0xff1b1214), pearl (0xffd9334a), pearlDark (0xff93162c), ivory (inks.second), chrome (0xffc9cdd0), lit (0xffffcf5c);

        // The lake on a summer night, and the forest on the other shore, between the posts of the pavilion.
        rect (0.0f, 0.0f, 164.0f, 140.0f, night);
        rect (0.0f, 78.0f, 164.0f, 40.0f, lake);
        for (int k = 0; k < 15; ++k)
        {
            const float x = 5.0f + 11.0f * (float) k, tall = 14.0f + (float) ((k * 7) % 5) * 4.0f;
            quad (at (x - 7.0f, 79.0f), at (x, 79.0f - tall), at (x, 79.0f - tall), at (x + 7.0f, 79.0f), spruce);
        }
        // The railing, a lattice of white wood, with the posts and the roof.
        rect (0.0f, 104.0f, 164.0f, 4.0f, wood);
        for (float x = -10.0f; x < 164.0f; x += 12.0f)
        {
            g.setColour (wood);
            g.drawLine ({ at (x, 108.0f), at (x + 24.0f, 140.0f) }, 1.8f * s);
            g.drawLine ({ at (x + 24.0f, 108.0f), at (x, 140.0f) }, 1.8f * s);
        }
        rect (3.0f, 12.0f, 7.0f, 128.0f, wood);
        rect (154.0f, 12.0f, 7.0f, 128.0f, wood);
        rect (0.0f, 0.0f, 164.0f, 14.0f, wood);
        rect (0.0f, 13.0f, 164.0f, 1.4f, seam);
        rect (0.0f, 140.0f, 164.0f, 24.0f, floor);
        for (float y : { 145.0f, 151.5f, 159.0f })
            rect (0.0f, y, 164.0f, 0.9f, gap);

        // The lamps on their wire.
        const int echoes = r.on && r.value ("level") > 0.0f ? echoesOf (r) : 0;
        auto wire = [] (float x) { const float u = (x - 82.0f) / 72.0f; return 30.0f - 11.0f * u * u; };
        juce::Path cable;
        cable.startNewSubPath (at (10.0f, wire (10.0f)));
        for (float x = 14.0f; x <= 154.0f; x += 4.0f)
            cable.lineTo (at (x, wire (x)));
        g.setColour (cloth);
        g.strokePath (cable, juce::PathStrokeType (1.2f * s));
        for (int k = 0; k < mostEchoes; ++k)
        {
            const float x = 18.0f + 16.0f * (float) k, y = wire (x);
            rect (x - 1.6f, y, 3.2f, 3.0f, cloth);
            disc (x, y + 6.4f, 4.3f, k < echoes ? lit : juce::Colour (0xff54687a));
        }

        // The accordion: the bass side moves, the side with the buttons stays.
        const auto& effect = r.as<Hanuri>();
        const float cents[2] { r.on ? effect.getCents (0) : 0.0f, r.on ? effect.getCents (1) : 0.0f };
        const float most = juce::jmin (1250.0f, juce::jmax (std::abs (cents[0]), std::abs (cents[1])));
        const float open = std::log2 (1.0f + most / 5.0f) / std::log2 (251.0f); // a few cents are seen, and an octave still fits
        constexpr float right = 104.0f, top = 56.0f, bottom = 134.0f;
        const float wideTop = 14.0f + 60.0f * open, wideBottom = 14.0f + 42.0f * open;
        auto along = [&] (float u, float v) // 0 at the buttons' side to 1; v from the top to the bottom
        {
            const float sag = 5.0f * open * std::sin (juce::MathConstants<float>::pi * u);
            return at (right - u * (wideTop + v * (wideBottom - wideTop)), top + 3.0f + v * (bottom - top - 6.0f) + sag * (0.3f + v));
        };
        constexpr int folds = 9;
        for (int k = 0; k < folds; ++k)
        {
            const float a = (float) k / folds, c = ((float) k + 0.5f) / folds, b = ((float) k + 1.0f) / folds;
            quad (along (a, 0.0f), along (c, -0.05f), along (c, 1.05f), along (a, 1.0f), pearlDark.darker (0.25f));
            quad (along (c, -0.05f), along (b, 0.0f), along (b, 1.0f), along (c, 1.05f), pearlDark);
            g.setColour (chrome);
            for (float v : { -0.05f, 1.05f })
                g.fillEllipse (instrument::circle (along (c, v), 1.1f * s));
        }
        {
            const auto a = along (1.0f, -0.06f), b = along (1.0f, 1.06f);
            const float w = 22.0f * s;
            quad (a, b, { b.x - w, b.y - 2.0f * s }, { a.x - w, a.y + 2.0f * s }, pearl);
            quad (a.translated (-0.06f * w, 0.0f), b.translated (-0.06f * w, 0.0f), b.translated (-0.2f * w, 0.0f), a.translated (-0.2f * w, 0.0f), chrome);
            for (int row = 0; row < 7; ++row)
                for (int k = 0; k < 2; ++k)
                {
                    const float v = ((float) row + 1.0f) / 8.0f;
                    g.setColour (ivory);
                    g.fillEllipse (instrument::circle ({ a.x + v * (b.x - a.x) - w * (0.42f + 0.32f * (float) k), a.y + v * (b.y - a.y) }, 1.9f * s));
                }
        }
        rect (right, top - 3.0f, 44.0f, bottom - top + 6.0f, pearl, 4.0f);
        rect (right + 2.0f, top - 3.0f, 3.0f, bottom - top + 6.0f, chrome);
        rect (right + 8.0f, top + 1.0f, 32.0f, bottom - top - 2.0f, cloth, 3.0f);
        // 25 buttons, an octave down at the bottom left to an octave up at the top right.
        const int pressed[2] { juce::roundToInt (cents[0] / 100.0f) + 12, juce::roundToInt (cents[1] / 100.0f) + 12 };
        for (int k = 0; k < 25; ++k)
        {
            const bool on = r.on && (k == pressed[0] || k == pressed[1]);
            disc (right + 12.0f + 6.0f * (float) (k % 5), bottom - 6.5f - 14.5f * (float) (k / 5) - 1.6f * (float) (k % 5), 2.6f, on ? lit : ivory);
        }
    }

    /** When each echo comes and how far from the note that was played. */
    void drawEchoes (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        const auto& effect = r.as<Hanuri>();
        const int count = echoesOf (r);
        const bool climbs = r.value ("climb") > 0.5f, silent = ! r.on || r.value ("level") <= 0.0f;
        const float every = juce::jmax (0.5f, effect.getEchoMs()), later = r.value ("offset"), back = juce::jmin (1.0f, r.value ("feedback") / 100.0f);
        float cents[2] { effect.getCents (0), effect.getCents (1) };
        auto place = [&] (int side, int k) { return juce::Point<float> (every * (float) k + (side == 1 ? later * (climbs ? (float) k : 1.0f) : 0.0f), cents[side] * (climbs ? (float) k : 1.0f)); };

        const float last = juce::jmax (place (0, count).x, place (1, count).x) * 1.08f;
        float seconds = 0.05f, mark = 0.01f; // the picture's length and the marks along it, in steps that rarely change
        for (auto [to, step] : { std::pair { 0.05f, 0.01f }, { 0.1f, 0.02f }, { 0.25f, 0.05f }, { 0.5f, 0.1f }, { 1.0f, 0.2f }, { 2.5f, 0.5f }, { 5.0f, 1.0f }, { 10.0f, 2.0f }, { 25.0f, 5.0f } })
        {
            seconds = to;
            mark = step;
            if (0.001f * last <= to)
                break;
        }
        float reach = 0.0f;
        for (int side = 0; side < 2; ++side)
            reach = juce::jmax (reach, std::abs (place (side, count).y));
        float range = 10.0f;
        for (float to : { 10.0f, 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1200.0f, 2400.0f, 3600.0f, 4800.0f, 7200.0f, 12000.0f })
        {
            range = to;
            if (reach <= to)
                break;
        }

        const auto plot = instrument::plotArea (graph).withTrimmedLeft (44.0f).withTrimmedRight (8.0f);
        auto x = [&] (float ms) { return plot.getX() + plot.getWidth() * 0.001f * ms / seconds; };
        // Echoes that all climb or all fall have the whole height for it.
        const float ends[2] { place (0, count).y, place (1, count).y };
        const bool up = ends[0] > 0.0f && ends[1] > 0.0f, down = ends[0] < 0.0f && ends[1] < 0.0f;
        const float zero = plot.getY() + plot.getHeight() * (up ? 0.94f : down ? 0.06f : 0.5f), high = plot.getHeight() * (up || down ? 0.88f : 0.44f);
        auto y = [&] (float c) { return zero - high * juce::jlimit (-1.0f, 1.0f, c / range); };
        g.setFont (type::regular (type::small));
        for (int k = 0; (float) k * mark <= seconds * 1.001f; ++k)
        {
            const float t = (float) k * mark;
            g.setColour (inks.line);
            g.fillRect (x (1000.0f * t) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (inks.quiet);
            const auto text = k == 0 ? juce::String ("0") : seconds < 1.0f ? juce::String (juce::roundToInt (1000.0f * t)) + " ms" : juce::String (t, mark < 1.0f ? 1 : 0) + " s";
            g.drawText (text, juce::Rectangle<float> (50.0f, 14.0f).withCentre ({ x (1000.0f * t), graph.getBottom() - 9.0f }), juce::Justification::centred);
        }
        for (float c : { range, 0.5f * range, 0.0f, -0.5f * range, -range })
        {
            if ((up && c < 0.0f) || (down && c > 0.0f) || (! up && ! down && juce::exactlyEqual (std::abs (c), 0.5f * range)))
                continue;
            g.setColour (inks.line);
            g.fillRect (plot.getX(), y (c) - (std::abs (c) > 0.0f ? 0.5f : 1.0f), plot.getWidth(), std::abs (c) > 0.0f ? 1.0f : 2.0f);
            g.setColour (inks.quiet);
            g.drawText (EffectBase::format (range >= 100.0f ? 0.01f * c : c, range >= 100.0f ? EffectBase::Unit::interval : EffectBase::Unit::cents),
                        juce::Rectangle<float> (plot.getX() - 48.0f, y (c) - 7.0f, 42.0f, 14.0f), juce::Justification::centredLeft);
        }

        if (r.value ("killdry") < 0.5f)
        {
            g.setColour (inks.ink);
            g.fillEllipse (instrument::circle ({ x (0.0f), y (0.0f) }, 5.0f));
        }
        if (! silent)
        {
            // The right voice is a ring, so the two are told apart where they lie on each other.
            for (int side = 0; side < 2; ++side)
            {
                g.setColour (side == 0 ? inks.signal : inks.third);
                juce::Path line;
                line.startNewSubPath (x (0.0f), y (0.0f));
                for (int k = 1; k <= count; ++k)
                    line.lineTo (x (place (side, k).x), y (place (side, k).y));
                g.strokePath (line, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
                for (int k = 1; k <= count; ++k)
                {
                    const float loud = std::pow (back, (float) (k - 1)), size = 3.0f + 5.0f * std::sqrt (loud);
                    const auto spot = instrument::circle ({ x (place (side, k).x), y (place (side, k).y) }, side == 0 ? size : size + 2.0f);
                    if (side == 0) g.fillEllipse (spot); else g.drawEllipse (spot, 2.0f);
                }
            }
        }
        instrument::caption (g, graph, inks, "Each echo, and how far its pitch has moved", "Dot: left, ring: right");
    }
} // namespace

/** Hanuri: an accordion on a summer night's dance. */
const Look pavilionLook {
    "May I have this dance?",
    "Coffee break for the band (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Bunting along the eaves.
        const auto edge = shapes::headerEdge (a, 9.0f);
        int k = 0;
        for (float x = edge.getX(); x < edge.getRight(); x += 14.0f, ++k)
        {
            g.setColour (k % 2 == 0 ? inks.second : juce::Colour (0xffd9334a));
            g.fillPath (instrument::polygon ({ { x, edge.getY() }, { x + 14.0f, edge.getY() }, { x + 7.0f, edge.getBottom() - 1.0f } }));
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawStage (g, a.object, inks, r);
        drawEchoes (g, a.graph, inks, r);
    }
};

} // namespace afax
