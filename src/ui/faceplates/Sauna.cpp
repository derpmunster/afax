#include "Shapes.h"

namespace afax
{

namespace
{
    void boards (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour wood, float height, int seed)
    {
        juce::Random rng (seed);
        for (float y = area.getY(); y < area.getBottom(); y += height)
        {
            const auto board = juce::Rectangle<float> (area.getX(), y, area.getWidth(), height).getIntersection (area);
            g.setColour (wood.interpolatedWith (rng.nextBool() ? juce::Colours::black : juce::Colour (0xff9a6a40), 0.03f + 0.05f * rng.nextFloat()));
            g.fillRect (board);
            g.setColour (wood.darker (0.35f));
            g.fillRect (board.withTop (board.getBottom() - 1.0f));
        }
    }
}

/** Löyly: a smoke sauna. The stove steams, and the thermometer follows Warmth. */
const Look saunaLook {
    "The stove is hot",
    "Cooling off outside (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        boards (g, a.body, inks.plate, 64.0f, 7);
        g.setColour (inks.plate);
        g.fillRect (a.window.withBottom (a.body.getY()));
        g.setColour (inks.plate.darker (0.2f));
        g.fillRect (a.footer);
        g.setColour (inks.header);
        g.fillRect (a.header);
        g.setColour (inks.knob); // the edge of the bench
        g.fillRect (shapes::headerEdge (a, 4.0f));
        g.setColour (inks.line);
        g.fillRect (a.body.withHeight (1.0f));
        g.setColour (inks.header);
        g.fillRect (a.footer.withHeight (3.0f));
        g.setColour (inks.plate.darker (0.55f));
        g.fillRect (a.graph);
        if (a.object.isEmpty())
            return;

        // The thermometer's scale, 60 to 110 degrees.
        const auto o = a.object;
        const auto scale = juce::Rectangle<float> (o.getRight() - 42.0f, o.getY(), 42.0f, o.getHeight());
        g.setColour (inks.knob);
        g.fillRect (scale);
        g.setColour (inks.header);
        g.setFont (type::medium (type::small));
        for (int t = 60; t <= 110; t += 10)
        {
            const float y = scale.getBottom() - 26.0f - (scale.getHeight() - 42.0f) * (float) (t - 60) / 50.0f;
            g.fillRect (scale.getX() + 16.0f, y - 0.6f, 5.0f, 1.2f);
            g.drawText (juce::String (t), juce::Rectangle<float> (scale.getX() + 22.0f, y - 7.0f, 19.0f, 14.0f), juce::Justification::centredLeft);
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto o = a.object;
        const float s = o.getHeight() / 164.0f, warmth = r.value ("warmth") / 100.0f;
        // Mercury.
        const auto scale = juce::Rectangle<float> (o.getRight() - 42.0f, o.getY(), 42.0f, o.getHeight());
        const float bottom = scale.getBottom() - 26.0f, top = bottom - (scale.getHeight() - 42.0f) * warmth;
        const juce::Colour red (0xffc4321f);
        g.setColour (r.on ? red : inks.header);
        g.fillRect (scale.getX() + 8.5f, top, 4.0f, bottom - top + 8.0f);
        g.fillEllipse (instrument::circle ({ scale.getX() + 10.5f, bottom + 12.0f }, 6.5f));

        // The stove, its stones, and steam that rises further with Grain.
        const auto stove = juce::Rectangle<float> (o.getX(), o.getBottom() - 78.0f * s, 104.0f * s, 78.0f * s);
        const juce::Colour iron (0xff16110e), stone (0xff8d8680);
        g.setColour (iron);
        g.fillRect (stove.withTrimmedBottom (6.0f * s));
        g.fillRect (stove.getX() + 8.0f * s, stove.getBottom() - 8.0f * s, 8.0f * s, 8.0f * s);
        g.fillRect (stove.getRight() - 16.0f * s, stove.getBottom() - 8.0f * s, 8.0f * s, 8.0f * s);
        const auto door = juce::Rectangle<float> (46.0f * s, 34.0f * s).withCentre (stove.getCentre().translated (0.0f, 4.0f * s));
        g.setColour (r.on ? inks.third.interpolatedWith (inks.signal, warmth) : inks.header);
        g.fillRect (door);
        g.setColour (iron);
        for (float f : { 0.25f, 0.5f, 0.75f })
            g.fillRect (door.getX() + door.getWidth() * f - 1.5f * s, door.getY(), 3.0f * s, door.getHeight());
        for (auto [x, y, w, shade] : { std::tuple { 4.0f, -12.0f, 26.0f, 0.0f }, { 27.0f, -13.0f, 28.0f, 0.3f }, { 52.0f, -12.0f, 25.0f, 0.1f }, { 75.0f, -13.0f, 26.0f, 0.35f },
                                       { 16.0f, -26.0f, 26.0f, 0.2f }, { 40.0f, -27.0f, 27.0f, 0.05f }, { 64.0f, -26.0f, 25.0f, 0.25f } })
        {
            g.setColour (stone.darker (shade));
            g.fillRoundedRectangle (stove.getX() + x * s, stove.getY() + y * s, w * s, 15.0f * s, 6.0f * s);
        }
        if (r.on)
        {
            const float rise = (14.0f + 34.0f * juce::jlimit (0.0f, 1.0f, r.value ("grain") / 60.0f)) * s;
            g.setColour (inks.ink.withAlpha (0.85f));
            for (int k = 0; k < 3; ++k)
            {
                const float x = stove.getX() + (28.0f + 24.0f * (float) k) * s, y = stove.getY() - 32.0f * s;
                const float sway = 5.0f * s * std::sin ((float) std::fmod (r.time * 0.25, 1.0) * juce::MathConstants<float>::twoPi + (float) k);
                juce::Path steam;
                steam.startNewSubPath (x, y);
                steam.cubicTo (x - 8.0f * s, y - rise * 0.35f, x + 8.0f * s + sway, y - rise * 0.65f, x + sway, y - rise);
                g.strokePath (steam, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        instrument::caption (g, a.graph, inks, "Waveform, warmed", r.text ("character") + ", warmth " + r.text ("warmth"));
        instrument::waveform (g, a.graph, inks, r, 30.0f);
    }
};

} // namespace afax
