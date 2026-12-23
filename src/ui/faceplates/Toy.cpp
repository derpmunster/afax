#include "Shapes.h"

#include "effects/Flainsari.h"

namespace afax
{

/** Väpättäjä: a propeller cap. The propeller turns once per sweep, and with the horn of the rotary speaker. */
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

        // The comb of notches at this point of the sweep.
        const auto& flanger = r.as<Flainsari>();
        const int sweep = juce::roundToInt (r.value ("sweep"));
        const bool rotary = juce::roundToInt (r.value ("style")) == Flainsari::rotary;
        const auto where = rotary ? "Turning " + juce::String (flanger.turnsNow(), 1) + " times a second"
                         : sweep == Flainsari::endlessUp ? juce::String ("Always rising")
                         : sweep == Flainsari::endlessDown ? juce::String ("Always falling")
                         : sweep == Flainsari::backAndForth || flanger.isSweeping() ? "Delay " + juce::String (flanger.delayNow(), 2) + " ms"
                         : r.value ("start") > 0.5f ? juce::String ("Sweep done") : juce::String ("Waiting for Start");
        instrument::caption (g, a.graph, inks, rotary ? "Loudness right now" : "Notches right now", where);
        instrument::frequencyAxis (g, a.graph, inks);
        instrument::response (g, a.graph, inks, inks.signal, [&] (float hz) { return flanger.responseNow (hz); });
    }
};

} // namespace afax
