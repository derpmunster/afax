#include "Shapes.h"
#include "effects/Majakka.h"

namespace afax
{

namespace
{
    /** A lighthouse at night. The beam goes round with the tremolo and points at you at its loudest, or in Pan to
        where the sound is. The sea on either
        side is as bright as the lows there are loud, and the sky as bright as the highs. */
    void drawLighthouse (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getCentreX() - 82.0f * s;
        auto at = [&] (float x, float y) { return juce::Point<float> (left + x * s, o.getY() + y * s); };
        auto rect = [&] (float x, float y, float w, float h, juce::Colour c) { g.setColour (c); g.fillRect (juce::Rectangle<float> (at (x, y), at (x + w, y + h))); };
        auto poly = [&] (std::initializer_list<juce::Point<float>> pts, juce::Colour c) { g.setColour (c); g.fillPath (instrument::polygon (pts)); };

        const juce::Colour night (0xff071c2a), litSky (0xff2f6d86), deep (0xff04141c), litSea (0xff2c8a93), day (0xffa8d3df), daySea (0xff3d8595),
                           white (0xfff4efe4), shade (0xffcfc8ba), red (inks.second), rock (0xff3a3a3e), rockTop (0xff57565a), lamp (inks.signal), glass (0xff16323c);
        const auto& effect = r.as<Majakka>();
        const auto beam = effect.getBeam();
        const double turns = effect.getTurns();
        const float angle = juce::MathConstants<float>::twoPi * (float) (turns - std::floor (turns) + (double) beam.start - (beam.style == Majakka::pan ? 0.25 : 0.0)); // Pan points to where the sound is
        const float aside = std::sin (angle), towards = std::cos (angle);
        const bool shining = r.on && beam.isLit (turns);
        constexpr float horizon = 112.0f;

        for (int side = 0; side < 2; ++side)
        {
            const float x = side == 0 ? -1.0f : 82.0f;
            rect (x, 0.0f, 83.0f, horizon, r.on ? night.interpolatedWith (litSky, effect.getOpening (2 + side)) : day);
            rect (x, horizon, 83.0f, 60.0f, r.on ? deep.interpolatedWith (litSea, effect.getOpening (side)) : daySea);
        }
        if (r.on)
            for (auto [x, y] : { std::pair { 14.0f, 18.0f }, { 33.0f, 62.0f }, { 48.0f, 30.0f }, { 22.0f, 90.0f }, { 116.0f, 16.0f }, { 142.0f, 34.0f }, { 128.0f, 78.0f }, { 152.0f, 94.0f } })
                rect (x, y, 1.8f, 1.8f, white);
        else
        {
            g.setColour (white);
            g.fillEllipse (instrument::circle (at (132.0f, 32.0f), 12.0f * s));
        }
        g.setColour ((r.on ? litSea : white).withAlpha (1.0f));
        for (auto [x, y, w] : { std::tuple { 8.0f, 124.0f, 18.0f }, { 34.0f, 133.0f, 12.0f }, { 14.0f, 145.0f, 14.0f }, { 122.0f, 122.0f, 14.0f }, { 140.0f, 135.0f, 16.0f }, { 126.0f, 148.0f, 20.0f } })
            g.fillRect (juce::Rectangle<float> (at (x, y), at (x + w, y + 1.6f)));

        // The beam, behind the tower while it points away from you.
        constexpr float middle = 82.0f, height = 43.0f;
        auto drawBeam = [&]
        {
            if (std::abs (aside) > (towards > 0.0f ? 0.3f : 0.03f))
            {
                const float end = middle + 118.0f * aside, half = 4.0f + 8.0f * (1.0f + towards);
                poly ({ at (middle, height - 2.5f), at (end, height - half), at (end, height + half), at (middle, height + 2.5f) }, night.interpolatedWith (lamp, 0.62f + 0.38f * towards));
            }
        };
        if (shining && towards < 0.0f)
            drawBeam();

        // The rock and the tower.
        poly ({ at (30.0f, 142.0f), at (48.0f, 127.0f), at (66.0f, 121.0f), at (100.0f, 121.0f), at (118.0f, 129.0f), at (134.0f, 142.0f), at (134.0f, 146.0f), at (30.0f, 146.0f) }, rock);
        poly ({ at (48.0f, 127.0f), at (66.0f, 121.0f), at (100.0f, 121.0f), at (118.0f, 129.0f), at (92.0f, 126.0f) }, rockTop);
        auto edgeAt = [] (float y) { return 9.0f + 6.0f * (y - 56.0f) / 68.0f; }; // half the tower's width
        constexpr float bands[] { 56.0f, 69.6f, 83.2f, 96.8f, 110.4f, 124.0f };
        for (int k = 0; k < 5; ++k)
        {
            const float y0 = bands[k], y1 = bands[k + 1];
            const auto colour = k % 2 == 0 ? white : red;
            poly ({ at (middle - edgeAt (y0), y0), at (middle + edgeAt (y0), y0), at (middle + edgeAt (y1), y1), at (middle - edgeAt (y1), y1) }, colour);
            poly ({ at (middle + 0.45f * edgeAt (y0), y0), at (middle + edgeAt (y0), y0), at (middle + edgeAt (y1), y1), at (middle + 0.45f * edgeAt (y1), y1) }, k % 2 == 0 ? shade : red.darker (0.25f));
        }
        rect (middle - 3.0f, 113.0f, 6.0f, 11.0f, glass);
        rect (middle - 2.0f, 74.0f, 4.0f, 6.0f, r.on ? lamp : glass); // somebody is up
        rect (middle - 13.0f, 53.0f, 26.0f, 3.5f, glass);
        for (float x : { -12.5f, -6.5f, 5.0f, 11.0f })
            rect (middle + x, 48.0f, 1.5f, 5.0f, glass);
        rect (middle - 7.0f, 34.0f, 14.0f, 19.0f, glass);
        rect (middle - 5.0f, 36.0f, 10.0f, 15.0f, shining ? lamp : glass.brighter (0.25f));
        poly ({ at (middle - 10.0f, 34.0f), at (middle - 5.0f, 26.5f), at (middle + 5.0f, 26.5f), at (middle + 10.0f, 34.0f) }, red);
        rect (middle - 1.0f, 19.0f, 2.0f, 8.0f, red);

        if (shining && towards >= 0.0f)
        {
            drawBeam();
            g.setColour (white);
            g.fillEllipse (instrument::circle (at (middle, height), (2.0f + 11.0f * towards * towards) * s));
        }
    }

    /** The whole way round, and where the beam is on it. */
    void drawTurns (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        const auto plot = instrument::plotArea (graph).withTrimmedLeft (34.0f);
        const auto& effect = r.as<Majakka>();
        auto beam = effect.getBeam();
        const int shown = beam.flashes == Majakka::everyTurn ? 2 : beam.flashes == Majakka::threeThreeTwo ? 8 : 4;
        const bool bands = beam.style == Majakka::harmonic, sides = beam.style == Majakka::pan || beam.width > 0.005f;
        auto x = [&] (double turns) { return plot.getX() + plot.getWidth() * (float) (turns / shown); };
        auto y = [&] (float open) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, open); };

        g.setFont (type::regular (type::small));
        for (int k = 0; k <= 2; ++k)
        {
            const float open = 0.5f * (float) k;
            g.setColour (inks.line);
            g.fillRect (plot.getX(), y (open) - 0.5f, plot.getWidth(), 1.0f);
            g.setColour (inks.quiet);
            g.drawText (juce::String (50 * k) + " %", juce::Rectangle<float> (plot.getX() - 34.0f, y (open) - 7.0f, 32.0f, 14.0f), juce::Justification::centredLeft);
        }
        for (int k = 0; k <= shown; ++k)
        {
            g.setColour (inks.line);
            g.fillRect (x (k) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
            g.setColour (inks.quiet);
            if (k < shown)
                g.drawText (k == 0 ? "Turn 1" : juce::String (k + 1), juce::Rectangle<float> (x (k), graph.getBottom() - 16.0f, plot.getWidth() / (float) shown, 14.0f), juce::Justification::centred);
        }

        // One pattern to let the lamp of Optical warm up, and one to draw.
        const int points = juce::roundToInt (plot.getWidth() / 2.0f);
        const double each = (double) shown / points;
        const float seconds = (float) (each / juce::jmax (0.02f, effect.getHz()));
        std::array<juce::Path, 4> lines;
        for (int k = -points; k <= points; ++k)
        {
            float open[4];
            beam.at (k * each, seconds).through().store (open);
            for (size_t i = 0; i < 4 && k >= 0; ++i)
                if (k == 0) lines[i].startNewSubPath (x (0.0), y (open[i])); else lines[i].lineTo (x (k * each), y (open[i]));
        }
        const bool draw[4] { true, sides, bands, bands && sides };
        const juce::Colour lows (inks.signal), highs (inks.third), colours[4] { lows, bands ? lows : highs, highs, highs };
        for (int i = 3; i >= 0; --i)
            if (draw[i])
            {
                g.setColour (r.on ? colours[i] : inks.quiet);
                g.strokePath (lines[(size_t) i], juce::PathStrokeType (bands && i % 2 == 1 ? 1.4f : 2.8f, juce::PathStrokeType::curved));
            }
        if (r.on)
        {
            const double turns = effect.getTurns(), here = turns - shown * std::floor (turns / shown);
            g.setColour (inks.ink);
            g.fillRect (x (here) - 0.75f, plot.getY(), 1.5f, plot.getHeight());
            for (int i = 3; i >= 0; --i)
                if (draw[i])
                    g.fillEllipse (instrument::circle ({ x (here), y (effect.getOpening (i)) }, bands && i % 2 == 1 ? 3.0f : 4.5f));
        }
        instrument::caption (g, graph, inks, "How much gets through",
                             bands ? (sides ? "Yellow: lows, blue: highs, thin: right side" : "Yellow: lows, blue: highs") : sides ? "Yellow: left, blue: right" : "");
    }
} // namespace

/** Majakka: a lighthouse whose beam goes round. */
const Look lighthouseLook {
    "Calm sea",
    "Daylight, lamp off (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // The tower's red band.
        g.setColour (inks.second);
        g.fillRect (shapes::headerEdge (a, 6.0f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawLighthouse (g, a.object, inks, r);
        drawTurns (g, a.graph, inks, r);
    }
};

} // namespace afax
