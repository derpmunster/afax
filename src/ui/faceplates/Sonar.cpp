#include "Shapes.h"
#include "effects/Diilei.h"
#include <bit>
#include <vector>

namespace afax
{

/** Kaikuu: a submarine's sonar. The beam turns once per echo, and the graph shows every echo to come. */
const Look sonarLook {
    "Listening",
    "At periscope depth (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // A riveted brass strip along the hull.
        const auto strip = shapes::headerEdge (a, 7.0f);
        g.setColour (inks.second);
        g.fillRect (strip);
        g.setColour (inks.second.darker (0.7f));
        for (float x = strip.getX() + 12.0f; x < strip.getRight(); x += 25.0f)
            g.fillEllipse (instrument::circle ({ x, strip.getCentreY() }, 1.6f));
        if (a.object.isEmpty())
            return;

        const auto c = a.object.getCentre();
        const float r = a.object.getHeight() * 0.5f;
        g.setColour (inks.second);
        g.fillEllipse (instrument::circle (c, r));
        g.setColour (inks.second.darker (0.6f));
        for (int k = 0; k < 8; ++k)
            g.fillEllipse (instrument::circle (instrument::onCircle (c, juce::MathConstants<float>::twoPi * ((float) k + 0.5f) / 8.0f, r - 5.0f), 2.2f));
        g.setColour (inks.field.darker (0.4f));
        g.fillEllipse (instrument::circle (c, r - 10.0f));
        g.setColour (inks.line);
        for (float f : { 0.33f, 0.66f, 1.0f })
            g.drawEllipse (instrument::circle (c, (r - 14.0f) * f), 1.0f);
        for (int k = 0; k < 4; ++k)
            g.drawLine ({ instrument::onCircle (c, juce::MathConstants<float>::pi * (float) k / 4.0f, r - 14.0f),
                          instrument::onCircle (c, juce::MathConstants<float>::pi * (float) (k + 4) / 4.0f, r - 14.0f) }, 1.0f);
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        const float delay = juce::jmax (0.001f, r.status.getFloatValue() * 0.001f);
        const float feedback = r.value ("feedback") / 100.0f, level = r.value ("level") / 100.0f;
        const float phase = (float) std::fmod (r.time / delay, 1.0);

        // The scope: the beam, and one contact it lights as it passes.
        const auto c = a.object.getCentre();
        const float radius = a.object.getHeight() * 0.5f - 14.0f;
        const float beam = juce::MathConstants<float>::twoPi * (r.on ? phase : 0.0f);
        if (r.on)
            for (int k = 0; k < 4; ++k)
            {
                juce::Path wedge;
                wedge.addPieSegment (instrument::circle (c, radius), beam - 0.22f * (float) (k + 1), beam - 0.22f * (float) k, 0.0f);
                g.setColour (inks.signal.withAlpha (0.42f - 0.1f * (float) k));
                g.fillPath (wedge);
            }
        g.setColour (inks.signal);
        g.drawLine ({ c, instrument::onCircle (c, beam, radius) }, 2.0f);
        // A machine with several heads has a contact for each head that plays.
        const int mode = juce::roundToInt (r.value ("mode"));
        const bool machine = mode >= Diilei::firstMachine, drum = mode == Diilei::drumEcho;
        const int heads = machine ? dsp::EchoMachine::headsFor (juce::roundToInt (r.value ("heads")), drum) : 1;
        const auto& headsAt = drum ? dsp::EchoMachine::drumHeads : dsp::EchoMachine::tapeHeads;
        for (size_t k = 0; k < headsAt.size(); ++k)
        {
            if ((heads >> k & 1) == 0)
                continue;
            const float contact = machine ? std::fmod (headsAt[k] + 0.12f, 1.0f) : 0.12f; // of a turn
            const float since = phase >= contact ? phase - contact : phase + 1.0f - contact;
            g.setColour (r.on ? inks.third.withAlpha (juce::jmax (0.35f, 1.0f - since)) : inks.quiet);
            g.fillEllipse (instrument::circle (instrument::onCircle (c, juce::MathConstants<float>::twoPi * contact, radius * 0.62f), 4.5f));
        }

        // Every echo: when it comes and how loud it still is.
        const auto plot = instrument::plotArea (a.graph);
        const float seconds = delay * 6.0f <= 2.0f ? 2.0f : 4.0f;
        instrument::timeAxis (g, a.graph, inks, seconds, seconds > 2.0f ? 1.0f : 0.5f);
        const auto name = r.value ("sync") > 0.5f ? r.text ("note") + ", " : juce::String();
        instrument::caption (g, a.graph, inks, "Echoes", name + juce::String (juce::roundToInt (delay * 1000.0f)) + juce::String (machine ? " ms to the last head" : " ms apart"));
        g.setColour (inks.ink);
        g.fillRect (plot.getX(), plot.getY(), 5.0f, plot.getHeight()); // the sound itself
        auto echo = [&] (float at, float gain, float width)
        {
            const float h = plot.getHeight() * juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (gain, -60.0f) / 48.0f);
            if (at <= seconds && h > 1.0f)
                g.fillRect (juce::Rectangle<float> (width, h).withCentre ({ plot.getX() + plot.getWidth() * at / seconds, 0.0f }).withBottomY (plot.getBottom()).getIntersection (plot));
        };
        if (machine)
        {
            // Every head sends its echo round again, so the echoes grow out of each other. In steps of a thousandth of the
            // way to the last head, every head has a place of its own.
            const int steps = (int) (1000.0f * juce::jmin (40.0f, seconds / delay));
            std::vector<float> loud ((size_t) steps + 1);
            const float share = 1.0f / (float) std::popcount ((unsigned) heads), again = dsp::EchoMachine::loopGain (feedback, heads, drum);
            g.setColour (inks.signal);
            for (int at = 1; at <= steps; ++at)
            {
                float sum = 0.0f;
                for (size_t k = 0; k < headsAt.size(); ++k)
                    if (const int from = at - juce::roundToInt (1000.0f * headsAt[k]); (heads >> k & 1) != 0 && from >= 0)
                        sum += share * (from == 0 ? 1.0f : again * loud[(size_t) from]);
                loud[(size_t) at] = juce::jmin (1.0f, sum);
                echo (0.001f * (float) at * delay, juce::jmin (1.0f, level * sum / std::sqrt (share)), 3.0f);
            }
            return;
        }
        const auto& pattern = Diilei::patterns[(size_t) juce::jlimit (0, (int) Diilei::patterns.size() - 1, juce::roundToInt (r.value ("pattern")))];
        const float scale = Diilei::patternGain (pattern);
        g.setColour (inks.signal);
        float amp = level * scale;
        for (int k = 0; (float) k * delay <= seconds && k < 200; ++k)
        {
            for (int t = 0; t < pattern.count; ++t) // the thinner lines are the pattern's extra repeats
                echo (((float) k + pattern.taps[(size_t) t].at) * delay, amp * pattern.taps[(size_t) t].gain, 2.0f);
            echo ((float) (k + 1) * delay, amp * pattern.mainGain, 5.0f);
            amp = juce::jmin (1.0f, amp * feedback);
        }
    }
};

} // namespace afax
