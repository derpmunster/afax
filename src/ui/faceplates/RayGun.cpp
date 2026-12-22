#include "Shapes.h"

#include <complex>

namespace afax
{

/** Piu-Pau: a tin ray gun. Its rings travel with the sweep. */
const Look rayGunLook {
    "Set to stun",
    "Safety on (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Three chrome lines, as pressed into tin.
        auto edge = shapes::headerEdge (a, 8.0f);
        g.setColour (juce::Colour (0xffeef3f3));
        for (float y : { 0.0f, 3.0f, 6.0f })
            g.fillRect (edge.getX(), edge.getY() + y, edge.getWidth(), 1.6f);
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        {
            const juce::Graphics::ScopedSaveState save (g);
            const float s = a.object.getHeight() / 164.0f;
            g.addTransform (juce::AffineTransform::scale (s).translated (a.object.getX(), a.object.getY()));
            const juce::Colour tin (0xfff6f8f6), red (0xffcf3a2c);

            // Rings from the muzzle, further out as the sweep goes on.
            const float phase = r.on ? r.gauge : 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                const float at = std::fmod (phase + (float) k / 3.0f, 1.0f);
                juce::Path ring;
                ring.addEllipse (118.0f + 38.0f * at, 60.0f - (8.0f + 22.0f * at), 5.0f + 4.0f * at, 2.0f * (8.0f + 22.0f * at));
                g.setColour (r.on ? red : inks.signal);
                g.strokePath (ring, juce::PathStrokeType (3.5f - 2.0f * at));
            }

            juce::Path grip;
            grip.startNewSubPath (22, 78);
            grip.lineTo (54, 84);
            grip.lineTo (46, 142);
            grip.quadraticTo (28, 148, 8, 140);
            grip.closeSubPath();
            g.setColour (inks.ink);
            g.fillPath (grip);
            juce::Path guard;
            guard.startNewSubPath (52, 90);
            guard.quadraticTo (74, 118, 78, 84);
            g.strokePath (guard, juce::PathStrokeType (5.0f));
            juce::Path fin;
            fin.addTriangle (20, 42, 2, 12, 52, 34);
            fin.addTriangle (20, 78, 0, 100, 40, 86);
            g.setColour (red);
            g.fillPath (fin);

            juce::Path body;
            body.startNewSubPath (4, 60);
            body.cubicTo (10, 20, 66, 24, 92, 50);
            body.lineTo (92, 70);
            body.cubicTo (66, 96, 10, 100, 4, 60);
            body.closeSubPath();
            g.setColour (tin);
            g.fillPath (body);
            g.setColour (inks.second);
            g.fillRect (92.0f, 54.0f, 20.0f, 12.0f);
            for (float x : { 92.0f, 101.0f, 110.0f })
                g.fillRect (x, 60.0f - (112.0f - x) * 0.55f - 10.0f, 5.0f, 2.0f * ((112.0f - x) * 0.55f + 10.0f));
            g.setColour (red);
            g.fillEllipse (instrument::circle ({ 40, 60 }, 18.0f));
            g.setColour (r.on ? inks.third : inks.second);
            g.fillEllipse (instrument::circle ({ 40, 60 }, 11.0f));
            g.setColour (inks.second);
            for (float x : { 66.0f, 74.0f, 82.0f })
                g.fillRect (x, 50.0f, 3.5f, 20.0f);
        }

        // The phaser's notches now: all-pass stages mixed with the dry sound.
        static constexpr int stageCounts[] { 2, 4, 6, 8, 12, 16, 24 };
        const int stages = stageCounts[juce::jlimit (0, 6, juce::roundToInt (r.value ("stages")))];
        const float centre = r.value ("centre"), depth = r.value ("depth") / 100.0f;
        const float feedback = juce::jlimit (-0.9f, 0.9f, r.value ("feedback") / 100.0f);
        const bool endless = r.value ("style") > 1.5f;
        const float now = endless ? centre * std::pow (2.0f, (r.gauge - 0.5f) * 6.0f * juce::jmax (0.2f, depth))
                                  : centre * std::pow (2.0f, std::sin (juce::MathConstants<float>::twoPi * r.gauge) * 2.5f * depth);
        instrument::caption (g, a.graph, inks, "Notches right now", juce::String (stages) + " stages around " + (now >= 1000.0f ? juce::String (now / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (now)) + " Hz"));
        instrument::frequencyAxis (g, a.graph, inks);
        instrument::response (g, a.graph, inks, inks.signal, [&] (float hz)
        {
            const auto z = std::polar (1.0f, -2.0f * (float) stages * std::atan (hz / now));
            return juce::Decibels::gainToDecibels (0.5f * std::abs (1.0f + z / (1.0f - feedback * z)), -60.0f);
        });
    }
};

} // namespace afax
