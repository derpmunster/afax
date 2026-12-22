#include "Shapes.h"
#include "effects/Peikko.h"

namespace afax
{

namespace
{
    juce::Path svg (const char* d) { return juce::Drawable::parseSVGPath (d); }

    /** A troll that stands at 0, 0 and is 110 tall with its hair. */
    struct Troll
    {
        static constexpr float height = 110.0f;

        const juce::Path tail = svg ("M27 -30 Q46 -24 44 -8 Q43 -2 38 -3"),
                         tuft = svg ("M34 -7 L45 -5 L38 4Z"),
                         body = svg ("M-26 0 L-28 -34 Q-28 -62 0 -62 Q28 -62 28 -34 L26 0 L9 0 L7 -9 L-7 -9 L-9 0Z"),
                         arms = svg ("M-26 -36 Q-41 -26 -35 -9 M26 -36 Q40 -27 35 -12"),
                         ears = svg ("M-24 -74 L-46 -86 L-25 -61Z M24 -74 L46 -86 L25 -61Z"),
                         head = svg ("M-26 -58 Q-30 -94 0 -95 Q30 -94 26 -58 Q15 -47 0 -47 Q-15 -47 -26 -58Z"),
                         hair = svg ("M-28 -70 L-31 -92 L-20 -88 L-18 -105 L-7 -94 L1 -110 L8 -94 L19 -104 L20 -88 L31 -92 L28 -70 Q17 -84 0 -83 Q-17 -84 -28 -70Z");

        struct Colours { juce::Colour body, dark, skin, hair, eyes, pupils, mouth; };

        /** `open`: how wide its mouth is, 0 to 1. */
        void draw (juce::Graphics& g, juce::Point<float> feet, float scale, const Colours& c, float open) const
        {
            const auto t = juce::AffineTransform::scale (scale).translated (feet);
            auto line = [&] (const juce::Path& p, float width) { g.strokePath (p, { width * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }, t); };
            auto spot = [&] (float x, float y, float rx, float ry) { g.fillEllipse (juce::Rectangle<float> (2.0f * rx, 2.0f * ry).withCentre ({ x, y }).transformedBy (t)); };
            g.setColour (c.dark);
            line (tail, 4.5f);
            g.setColour (c.hair);
            g.fillPath (tuft, t);
            g.setColour (c.body);
            g.fillPath (body, t);
            line (arms, 9.0f);
            g.setColour (c.skin);
            g.fillPath (ears, t);
            g.fillPath (head, t);
            g.setColour (c.hair);
            g.fillPath (hair, t);
            for (float x : { -11.0f, 11.0f })
            {
                g.setColour (c.eyes);
                spot (x, -73.0f, 4.6f, 4.6f);
                g.setColour (c.pupils);
                spot (x * 0.91f, -72.5f, 1.9f, 1.9f);
            }
            g.setColour (c.dark);
            spot (0.0f, -65.5f, 6.5f, 8.0f);
            juce::Path mouth;
            mouth.startNewSubPath (-13.0f, -53.0f);
            mouth.quadraticTo (0.0f, -50.0f - 7.0f * open, 13.0f, -53.0f);
            mouth.quadraticTo (0.0f, -46.0f + 3.0f * open, -13.0f, -53.0f);
            mouth.closeSubPath();
            g.setColour (c.mouth);
            g.fillPath (mouth, t);
            line (mouth, 1.6f);
        }
    };

    /** Night, or morning once Freeze has turned the troll to stone. Its hair reaches up to what Formant is set to. */
    void drawForest (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f;
        const bool stone = r.on && r.as<Peikko>().isFrozen();
        const auto sky = stone ? juce::Colour (0xfff0b775) : inks.field, wood = stone ? juce::Colour (0xffb5764a) : inks.header.darker (0.15f),
                   marks = stone ? inks.header : inks.ink;
        auto at = [&] (float x, float y) { return o.getTopLeft() + juce::Point<float> (x, y) * s; };
        g.setColour (sky);
        g.fillRect (o);
        g.setColour (stone ? juce::Colour (0xfffff3d0) : juce::Colour (0xfff5e9c0));
        g.fillEllipse (instrument::circle (at (30.0f, 30.0f), (stone ? 16.0f : 13.0f) * s));
        g.setColour (wood);
        for (auto [x, h] : { std::pair { 4.0f, 58.0f }, { 24.0f, 42.0f }, { 112.0f, 38.0f }, { 132.0f, 50.0f }, { 150.0f, 66.0f } })
            g.fillPath (instrument::polygon ({ at (x - 15.0f, 146.0f), at (x, 146.0f - h), at (x + 15.0f, 146.0f) }));
        const juce::Colour grass (stone ? 0xff7d8f45 : 0xff4f6f35);
        g.setColour (r.on ? grass : grass.withSaturation (0.0f));
        g.fillRect (juce::Rectangle<float> (o).withTop (at (0.0f, 144.0f).y));

        const float formant = r.value ("formant");
        auto scaleY = [] (float semitones) { return 72.8f + 3.6f * semitones; };
        g.setFont (type::regular (type::small));
        g.setColour (marks);
        for (int f : { -12, -6, 0, 6, 12 })
        {
            const auto p = at (124.0f, scaleY ((float) f));
            const bool named = f % 12 == 0;
            g.fillRect (juce::Rectangle<float> (named ? 10.0f * s : 5.0f * s, named ? 2.0f : 1.3f).withCentre ({ p.x + (named ? 5.0f : 2.5f) * s, p.y }));
            if (named)
                g.drawText ((f > 0 ? "+" : "") + juce::String (f), juce::Rectangle<float> (26.0f * s, 14.0f).withPosition (p.x + 14.0f * s, p.y - 7.0f), juce::Justification::centredLeft);
        }

        if (! r.on)
        {
            // Everybody knows where trolls go. Only the eyes show.
            juce::Path bridge;
            bridge.addRectangle (juce::Rectangle<float> (at (0.0f, 96.0f), at (118.0f, 150.0f)));
            const auto middle = at (60.0f, 152.0f);
            juce::Path arch;
            arch.addPieSegment (juce::Rectangle<float> (84.0f * s, 80.0f * s).withCentre (middle), -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, 0.0f);
            g.setColour (inks.quiet);
            g.fillPath (bridge);
            g.fillRect (juce::Rectangle<float> (at (0.0f, 90.0f), at (118.0f, 98.0f)));
            g.setColour (inks.header);
            g.fillPath (arch);
            g.setColour (inks.ink);
            for (float x : { 50.0f, 70.0f })
                g.fillEllipse (instrument::circle (at (x, 134.0f), 4.5f * s));
            g.setColour (inks.header);
            for (float x : { 51.0f, 71.0f })
                g.fillEllipse (instrument::circle (at (x, 134.5f), 1.9f * s));
            return;
        }

        const auto tip = at (121.0f, scaleY (formant));
        g.setColour (stone ? inks.header : inks.signal);
        g.fillPath (instrument::polygon ({ tip, tip + juce::Point<float> (-8.0f, -5.0f) * s, tip + juce::Point<float> (-8.0f, 5.0f) * s }));

        static const Troll troll;
        const Troll::Colours alive { juce::Colour (0xff8a6d4b), juce::Colour (0xff5f4931), inks.third, inks.second, juce::Colour (0xffffcf4a), juce::Colour (0xff1a1220), juce::Colour (0xff2a1d33) },
                             rock { juce::Colour (0xff77757e), juce::Colour (0xff55535d), juce::Colour (0xff9b99a3), juce::Colour (0xff88868f), juce::Colour (0xffb4b2bb), juce::Colour (0xff9b99a3), juce::Colour (0xff45434c) };
        const float ground = 150.0f, open = juce::jlimit (0.0f, 1.0f, (r.history[LevelHistory::size - 1].out + 36.0f) / 30.0f); // it sings along
        troll.draw (g, at (68.0f, ground), s * (ground - scaleY (formant)) / Troll::height, stone ? rock : alive, stone ? 0.3f : open);
    }

    /** The tune over the last six seconds: what comes in, and what goes out. */
    void drawNotes (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        auto midi = [] (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); };
        float low = 1000.0f, high = -1000.0f;
        for (int k = 0; k < LevelHistory::size; ++k)
            for (float hz : { r.history[k].noteIn, r.history[k].noteOut })
                if (hz > 0.0f)
                {
                    low = juce::jmin (low, midi (hz));
                    high = juce::jmax (high, midi (hz));
                }
        // Whole octaves, so that the lines stand still while the tune moves.
        const int bottom = low > high ? 48 : 12 * (int) std::floor ((low - 1.0f) / 12.0f), top = juce::jmax (bottom + 24, 12 * (int) std::ceil ((high + 1.0f) / 12.0f));
        const auto plot = instrument::plotArea (graph).withTrimmedTop (4.0f).withTrimmedBottom (-8.0f);
        const auto lines = plot.withTrimmedLeft (28.0f);
        auto y = [&] (float note) { return plot.getBottom() - plot.getHeight() * (note - (float) bottom) / (float) (top - bottom); };
        g.setFont (type::regular (type::small));
        for (int note = bottom; note <= top; ++note)
            if (note % 12 == 0 || (note % 12 == 7 && top - bottom <= 36))
            {
                g.setColour (inks.line);
                g.fillRect (lines.getX(), y ((float) note) - 0.5f, lines.getWidth(), 1.0f);
                g.setColour (inks.quiet);
                g.drawText (EffectBase::noteName (note), juce::Rectangle<float> (plot.getX(), y ((float) note) - 7.0f, 26.0f, 14.0f), juce::Justification::centredLeft);
            }

        auto tune = [&] (float LevelHistory::Moment::* which)
        {
            juce::Path p;
            float before = 0.0f;
            for (int k = 0; k < LevelHistory::size; ++k)
            {
                const float hz = r.history[k].*which;
                if (hz > 0.0f)
                {
                    const float note = midi (hz);
                    const juce::Point<float> pt (lines.getX() + lines.getWidth() * (float) k / (float) (LevelHistory::size - 1), y (note));
                    if (before > 0.0f && std::abs (note - midi (before)) < 7.0f)
                        p.lineTo (pt);
                    else
                        p.startNewSubPath (pt);
                }
                before = hz;
            }
            return p;
        };
        auto pen = [] (float width) { return juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        g.setColour (inks.quiet);
        g.strokePath (tune (&LevelHistory::Moment::noteIn), pen (2.2f));
        g.setColour (inks.signal);
        g.strokePath (tune (&LevelHistory::Moment::noteOut), pen (3.0f));

        auto name = [&midi] (float hz) { return EffectBase::noteName (juce::roundToInt (midi (hz))); };
        const auto now = r.history[LevelHistory::size - 1];
        instrument::caption (g, graph, inks, "The note in and the note out",
                             now.noteIn > 0.0f && now.noteOut > 0.0f ? name (now.noteIn) + " in, " + name (now.noteOut) + " out" : juce::String ("No note right now"));
    }

    /** The pieces of the last four seconds. The further down, the further back they were taken from; a tall
        mark is a hit. */
    void drawPieces (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        static constexpr double seconds = 4.0;
        static constexpr float furthest = 2.0f;
        const auto plot = instrument::plotArea (graph).withTrimmedTop (12.0f).withTrimmedBottom (-4.0f);
        const auto lines = plot.withTrimmedLeft (36.0f);
        auto y = [&] (float back) { return plot.getY() + plot.getHeight() * std::sqrt (juce::jlimit (0.0f, 1.0f, back / furthest)); };
        g.setFont (type::regular (type::small));
        for (auto [back, text] : { std::pair { 0.0f, "0" }, { 0.1f, "0.1 s" }, { 0.5f, "0.5 s" }, { 1.0f, "1 s" }, { 2.0f, "2 s" } })
        {
            g.setColour (inks.line);
            g.fillRect (lines.getX(), y (back) - 0.5f, lines.getWidth(), 1.0f);
            g.setColour (inks.quiet);
            g.drawText (text, juce::Rectangle<float> (plot.getX(), y (back) - 7.0f, 34.0f, 14.0f), juce::Justification::centredLeft);
        }

        const auto& engine = r.as<Peikko>().getPieces();
        std::array<dsp::GrainShifter::Piece, 500> pieces;
        const int n = engine.readPieces (pieces.data(), (int) pieces.size());
        const double now = engine.getClock();
        auto x = [&] (double time) { return lines.getRight() - lines.getWidth() * (float) juce::jlimit (0.0, 1.0, (now - time) / seconds); };
        int perSecond = 0;
        g.setColour (inks.signal);
        for (int k = 0; k < n; ++k)
        {
            const auto& piece = pieces[(size_t) k];
            const double end = k + 1 < n ? pieces[(size_t) k + 1].start : now;
            perSecond += piece.start > now - 1.0 && piece.start <= now ? 1 : 0;
            if (end < now - seconds || piece.start > now)
                continue;
            const float left = x (piece.start), width = juce::jmax (1.5f, x (end) - left - 1.5f);
            g.fillRect (left, y (piece.back) - 2.0f, width, 4.0f);
            if (piece.onHit && piece.start > now - seconds)
                g.fillRect (left, y (piece.back) - 9.0f, 2.5f, 18.0f);
        }
        instrument::caption (g, graph, inks, "The pieces, and how far back each one comes from",
                             perSecond > 0 ? juce::String (perSecond) + (perSecond == 1 ? " piece" : " pieces") + " a second" : juce::String ("In one piece"));
    }
} // namespace

/** Peikko: a troll in the forest at night. Formant makes it grow, and Freeze lets the sun up. */
const Look forestLook {
    "Listening under the moon",
    "Under the bridge (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Moss along the edge of the header.
        g.setColour (inks.second);
        g.fillRect (shapes::headerEdge (a, 3.0f));
        static constexpr float heights[] { 7.0f, 5.0f, 6.0f, 4.0f, 7.0f, 5.0f, 4.0f, 6.0f };
        int k = 0;
        const float foot = a.header.getBottom() - 2.0f;
        for (float x = a.header.getX(); x < a.header.getRight(); x += 11.0f)
            g.fillPath (instrument::polygon ({ { x, foot }, { x + 6.0f, foot - heights[k++ % 8] }, { x + 12.0f, foot } }));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawForest (g, a.object, inks, r);
        if (juce::roundToInt (r.value ("mode")) == 0)
            drawNotes (g, a.graph, inks, r);
        else
            drawPieces (g, a.graph, inks, r);
    }
};

} // namespace afax
