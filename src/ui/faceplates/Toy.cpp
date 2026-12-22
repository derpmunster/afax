#include "Shapes.h"

#include <complex>

namespace afax
{

/** Väpättäjä: a propeller cap. The propeller turns once per sweep. */
const Look toyLook {
    "Spinning",
    "Toys put away (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        g.setColour (inks.second);
        g.fillRect (shapes::headerEdge (a, 5.0f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const auto o = a.object;
        const float s = o.getHeight() / 164.0f;
        const auto c = juce::Point<float> (o.getX() + 82.0f * s, o.getBottom() - 26.0f * s);
        auto dome = [&] (float left, float right, juce::Colour colour)
        {
            // One panel of the cap, between two seams (-1 to 1 across).
            juce::Path p;
            const float w = 68.0f * s, h = 86.0f * s;
            p.startNewSubPath (c.x + w * left, c.y);
            p.cubicTo (c.x + w * left, c.y - h * 0.62f, c.x + w * left * 0.62f, c.y - h, c.x, c.y - h);
            p.cubicTo (c.x + w * right * 0.62f, c.y - h, c.x + w * right, c.y - h * 0.62f, c.x + w * right, c.y);
            p.closeSubPath();
            g.setColour (colour);
            g.fillPath (p);
        };
        const juce::Colour yellow (0xffffd23a);
        dome (-1.0f, 1.0f, yellow);
        dome (-1.0f, 0.42f, inks.second);
        dome (-0.42f, 0.42f, juce::Colours::white);
        dome (0.0f, 0.42f, inks.third);
        // The band and the peak, seen from the front.
        g.setColour (inks.second);
        g.fillRect (c.x - 68.0f * s, c.y - 7.0f * s, 136.0f * s, 8.0f * s);
        juce::Path peak;
        peak.startNewSubPath (c.x - 58.0f * s, c.y + 1.0f * s);
        peak.lineTo (c.x + 58.0f * s, c.y + 1.0f * s);
        peak.quadraticTo (c.x + 50.0f * s, c.y + 24.0f * s, c.x, c.y + 25.0f * s);
        peak.quadraticTo (c.x - 50.0f * s, c.y + 24.0f * s, c.x - 58.0f * s, c.y + 1.0f * s);
        g.setColour (yellow);
        g.fillPath (peak);

        // The propeller from the side: a blade looks shorter as it turns towards you.
        const auto hub = juce::Point<float> (c.x, o.getY() + 26.0f * s);
        g.setColour (juce::Colours::white);
        g.fillRect (hub.x - 3.0f * s, hub.y, 6.0f * s, 30.0f * s);
        const float turn = std::cos (juce::MathConstants<float>::twoPi * (r.on ? r.gauge : 0.0f));
        for (int side : { -1, 1 })
        {
            const float length = 74.0f * s * turn * (float) side;
            juce::Path blade;
            blade.startNewSubPath (hub.x, hub.y - 3.0f * s);
            blade.quadraticTo (hub.x + length * 0.7f, hub.y - 20.0f * s, hub.x + length, hub.y - 6.0f * s);
            blade.quadraticTo (hub.x + length * 0.8f, hub.y + 9.0f * s, hub.x, hub.y + 3.0f * s);
            blade.closeSubPath();
            g.setColour (side < 0 ? inks.second : yellow);
            g.fillPath (blade);
        }
        g.setColour (juce::Colours::white);
        g.fillEllipse (instrument::circle (hub, 7.0f * s));

        // The comb of notches at this point of the sweep (the same delay the effect uses).
        const bool throughZero = r.value ("style") > 2.5f;
        const float depth = r.value ("depth") / 100.0f, centre = r.value ("manual") * 0.001f;
        const float lfo = std::sin (juce::MathConstants<float>::twoPi * r.gauge);
        const float delay = throughZero ? std::abs (centre * depth * lfo) : centre * (1.0f + depth * 0.95f * (0.5f * lfo + 0.5f)) * 0.5f;
        const float feedback = juce::jlimit (-0.9f, 0.9f, r.value ("feedback") / 100.0f);
        const float sign = r.value ("style") < 0.5f && feedback < 0.0f ? -1.0f : 1.0f;
        instrument::caption (g, a.graph, inks, "Notches right now", "Delay " + juce::String (delay * 1000.0f, 2) + " ms");
        instrument::frequencyAxis (g, a.graph, inks);
        instrument::response (g, a.graph, inks, inks.signal, [&] (float hz)
        {
            const auto z = std::polar (1.0f, -juce::MathConstants<float>::twoPi * hz * delay);
            return juce::Decibels::gainToDecibels (0.5f * std::abs (1.0f + sign * z / (1.0f - feedback * z)), -60.0f);
        });
    }
};

} // namespace afax
