#include "Shapes.h"

namespace afax
{

namespace
{
    /** How deep the bucket hangs: decay on a log scale, 0.2 s at the rim to 20 s at the water. */
    float depthOf (float seconds) { return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (0.2f, seconds) / 0.2f) / std::log (100.0f)); }
    juce::Rectangle<float> shaftIn (juce::Rectangle<float> o) { return o.withTrimmedLeft (o.getWidth() * 0.24f).withTrimmedRight (o.getWidth() * 0.34f).withTrimmedTop (o.getHeight() * 0.2f); }
}

/** Kaivo: a cut through a stone well. The longer the decay, the deeper the bucket. */
const Look wellLook {
    "Still water",
    "Lid on (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // A rope along the header.
        const auto rope = shapes::headerEdge (a, 7.0f);
        shapes::stripes (g, rope, juce::Colour (0xffb8965c), juce::Colour (0xff8f7040), 4.0f);
        if (a.object.isEmpty())
            return;

        const auto o = a.object;
        const auto shaft = shaftIn (o);
        const juce::Colour stone (0xff78828b);
        // Ground on both sides, grass on top.
        g.setColour (juce::Colour (0xff4a3f35));
        g.fillRect (o.withTop (shaft.getY() + 16.0f));
        g.setColour (inks.second);
        g.fillRect (o.getX(), shaft.getY() + 12.0f, o.getWidth(), 5.0f);
        // The shaft and its stones.
        g.setColour (juce::Colour (0xff10161c));
        g.fillRect (shaft);
        const float wall = 13.0f, course = shaft.getHeight() / 9.0f;
        for (int row = 0; row < 9; ++row)
            for (int side = 0; side < 2; ++side)
            {
                g.setColour ((row + side) % 3 == 0 ? stone.darker (0.25f) : (row + side) % 3 == 1 ? stone : stone.brighter (0.12f));
                g.fillRect (juce::Rectangle<float> (side == 0 ? shaft.getX() - wall : shaft.getRight(), shaft.getY() + course * (float) row, wall, course).reduced (0.8f));
            }
        // Water.
        g.setColour (inks.signal.interpolatedWith (juce::Colour (0xff1d3f60), 0.55f));
        g.fillRect (shaft.withTop (shaft.getBottom() - 18.0f));
        // Windlass.
        g.setColour (juce::Colour (0xff8f7040));
        g.fillRect (shaft.getX() - 9.0f, o.getY() + 4.0f, 5.0f, shaft.getY() - o.getY() - 4.0f);
        g.fillRect (shaft.getRight() + 4.0f, o.getY() + 4.0f, 5.0f, shaft.getY() - o.getY() - 4.0f);
        g.fillRect (shaft.getX() - 15.0f, o.getY() + 6.0f, shaft.getWidth() + 30.0f, 8.0f);
        // Depth marks, in seconds of decay.
        g.setFont (type::regular (type::small));
        for (auto [seconds, text] : { std::pair { 0.5f, "0.5" }, { 1.0f, "1" }, { 2.0f, "2" }, { 5.0f, "5" }, { 10.0f, "10" }, { 20.0f, "20 s" } })
        {
            const float y = shaft.getY() + 14.0f + (shaft.getHeight() - 44.0f) * depthOf (seconds);
            g.setColour (inks.ink);
            g.fillRect (shaft.getRight() + wall + 3.0f, y - 0.75f, 7.0f, 1.5f);
            g.drawText (text, juce::Rectangle<float> (shaft.getRight() + wall + 14.0f, y - 7.0f, 30.0f, 14.0f), juce::Justification::centredLeft);
        }
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto shaft = shaftIn (a.object);
        const bool frozen = r.value ("freeze") > 0.5f;
        const int shape = juce::roundToInt (r.value ("tail")); // 0 natural, 1 gated, 2 reverse
        const float decay = r.value ("decay") * (r.value ("long") > 0.5f ? 4.0f : 1.0f), preDelay = r.value ("predelay") * 0.001f;
        const float length = r.value ("taillength") * 0.001f;
        const float y = shaft.getY() + 14.0f + (shaft.getHeight() - 44.0f) * depthOf (shape > 0 ? length : frozen ? 20.0f : decay), x = shaft.getCentreX();
        g.setColour (juce::Colour (0xffb8965c));
        g.fillRect (x - 1.0f, a.object.getY() + 14.0f, 2.0f, y - a.object.getY() - 22.0f);
        g.setColour (r.on ? inks.third : inks.signal);
        g.fillPath (instrument::polygon ({ { x - 11.0f, y - 6.0f }, { x + 11.0f, y - 6.0f }, { x + 8.0f, y + 14.0f }, { x - 8.0f, y + 14.0f } }));
        g.drawLine (x - 10.0f, y - 6.0f, x, y - 13.0f, 1.8f);
        g.drawLine (x + 10.0f, y - 6.0f, x, y - 13.0f, 1.8f);

        // How the sound fades: a ripple that takes the decay time to fall by 60 dB. A gated tail stops
        // at its length, a reversed one swells up to it.
        const auto plot = instrument::plotArea (a.graph);
        const float fade = shape > 0 ? length : decay;
        const float seconds = shape > 0 ? 2.5f : fade > 20.0f ? 80.0f : fade > 7.5f ? 20.0f : fade > 3.7f ? 8.0f : 4.0f;
        const float step = seconds > 20.0f ? 20.0f : seconds > 8.0f ? 5.0f : seconds > 4.0f ? 2.0f : seconds > 2.5f ? 1.0f : 0.5f;
        instrument::timeAxis (g, a.graph, inks, seconds, step);
        const auto what = shape == 1 ? "Gated, " + r.text ("taillength") : shape == 2 ? "Reverse, " + r.text ("taillength")
                          : frozen   ? juce::String ("Frozen")
                          : decay > 20.0f ? "Decay " + juce::String (juce::roundToInt (decay)) + " s (Long)"
                                          : "Decay " + juce::String (decay, 1) + " s";
        instrument::caption (g, a.graph, inks, "How the sound fades", what + ", pre-delay " + r.text ("predelay"));
        juce::Path upper, lower;
        const float middle = plot.getCentreY();
        for (float px = 0.0f; px <= plot.getWidth(); px += 1.0f)
        {
            const float t = seconds * px / plot.getWidth() - preDelay;
            // In dB, so that a long quiet tail can be seen: full height at 0 dB, nothing at -60 dB.
            const float left = 1.0f - t / fade;
            float level = left;
            if (shape == 1)
                level = left < 0.0f ? 0.0f : 0.94f + 0.06f * left; // barely fades, then the gate shuts
            else if (shape == 2)
                level = left < 0.0f ? 0.0f : 1.0f - 0.53f * left;  // up from -32 dB
            else if (frozen)
                level = 1.0f;
            level = t < 0.0f ? 0.0f : juce::jmax (0.0f, level);
            const float h = plot.getHeight() * 0.48f * level * (0.62f + 0.38f * std::sin (px * 0.33f));
            if (px <= 0.0f)
            {
                upper.startNewSubPath (plot.getX(), middle - h);
                lower.startNewSubPath (plot.getX(), middle + h);
            }
            else
            {
                upper.lineTo (plot.getX() + px, middle - h);
                lower.lineTo (plot.getX() + px, middle + h);
            }
        }
        for (auto* p : { &upper, &lower })
        {
            p->lineTo (plot.getRight(), middle);
            p->lineTo (plot.getX(), middle);
            p->closeSubPath();
            g.setColour (inks.signal);
            g.fillPath (*p);
        }
        g.setColour (inks.signal);
        g.fillRect (plot.getX(), middle - 0.75f, plot.getWidth(), 1.5f);
    }
};

} // namespace afax
