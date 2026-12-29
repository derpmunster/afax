#include "Shapes.h"
#include "effects/Viritys.h"
#include "ui/NoteDial.h"

namespace afax
{

namespace
{
    float midiOf (float hz, const Reading& r) { return 69.0f + 12.0f * std::log2 (hz / r.value ("a4")); }
    /** Where a note is on the dial: C at the top, then clockwise. */
    float angleOf (float midi) { return juce::MathConstants<float>::twoPi * midi / 12.0f; }

    /** What the rider sees: the handlebar, two mirrors, and a speedometer with the twelve notes on it. The big hand is
        the note that comes out, the thin one the note that goes in. Find Key turns the ignition key. */
    void drawHandlebar (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getX();
        auto at = [&] (float x, float y) { return juce::Point<float> (left + x * s, o.getY() + y * s); };
        auto disc = [&] (float x, float y, float radius) { g.fillEllipse (instrument::circle (at (x, y), radius * s)); };
        auto line = [&] (std::initializer_list<juce::Point<float>> points, float width)
        {
            juce::Path p;
            p.startNewSubPath (at (points.begin()->x, points.begin()->y));
            for (const auto& pt : points)
                p.lineTo (at (pt.x, pt.y));
            g.strokePath (p, { width * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        };
        const juce::Colour rubber (0xff1b1614), chrome = inks.second, shade = chrome.darker (0.35f), face (0xfff7f1e4);
        const auto& effect = r.as<Viritys>();

        // Mirrors on their stems.
        const float middle = 0.5f * o.getWidth() / s;
        auto both = [&] (std::initializer_list<juce::Point<float>> points, float width)
        {
            line (points, width);
            juce::Path p;
            p.startNewSubPath (at (2.0f * middle - points.begin()->x, points.begin()->y));
            for (const auto& pt : points)
                p.lineTo (at (2.0f * middle - pt.x, pt.y));
            g.strokePath (p, { width * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        };
        g.setColour (shade);
        both ({ { 37.0f, 113.0f }, { 17.0f, 66.0f }, { 17.0f, 40.0f } }, 2.6f);
        for (float x : { 17.0f, 2.0f * middle - 17.0f })
        {
            g.setColour (rubber);
            disc (x, 27.0f, 15.0f);
            g.setColour (r.on ? juce::Colour (0xffb9d3dc) : inks.quiet);
            disc (x, 27.0f, 12.4f);
        }

        // The tank, with a stripe down the middle.
        juce::Path tank;
        tank.addRoundedRectangle (at (middle - 38.0f, 133.0f).x, at (0.0f, 133.0f).y, 76.0f * s, 60.0f * s, 24.0f * s);
        g.setColour (inks.third);
        g.fillPath (tank);
        g.setColour (face);
        g.fillRect (juce::Rectangle<float> (at (middle - 7.0f, 133.0f), at (middle + 7.0f, 164.0f)));

        // The bar, the levers and the grips. The right grip is the throttle: its ribs turn with the level.
        g.setColour (shade);
        both ({ { 8.0f, 106.0f }, { 34.0f, 108.0f }, { 42.0f, 113.0f } }, 2.4f);
        both ({ { 26.0f, 121.0f }, { 48.0f, 114.0f }, { 62.0f, 125.0f }, { middle, 125.0f } }, 8.0f);
        g.setColour (chrome);
        both ({ { 26.0f, 120.0f }, { 48.0f, 113.0f }, { 62.0f, 124.0f }, { middle, 124.0f } }, 4.6f);
        g.setColour (rubber);
        both ({ { 7.0f, 125.0f }, { 28.0f, 119.5f } }, 12.0f);
        const float gas = r.on ? juce::jlimit (0.0f, 1.0f, (r.history[LevelHistory::size - 1].out + 40.0f) / 34.0f) : 0.0f;
        g.setColour (chrome);
        for (float x : { 24.0f, 17.0f, 10.0f })
        {
            const float y = 125.0f - 0.26f * (x - 7.0f) - 3.5f + 5.0f * gas;
            line ({ { 2.0f * middle - x, y - 1.5f }, { 2.0f * middle - x + 0.6f, y + 2.0f } }, 1.8f);
        }

        // The clock.
        const auto dial = NoteDial::Place::in (o);
        const auto c = dial.centre;
        const float radius = dial.radius;
        g.setColour (rubber);
        g.fillEllipse (instrument::circle (c, radius + 5.5f * s));
        g.setColour (chrome);
        g.fillEllipse (instrument::circle (c, radius + 3.0f * s));
        g.setColour (r.on ? face : face.darker (0.25f));
        g.fillEllipse (instrument::circle (c, radius));

        const auto now = r.history[LevelHistory::size - 1];
        const bool sounds = r.on && now.noteOut > 0.0f && now.noteIn > 0.0f;
        const int notes = effect.getAllowedNotes(), current = sounds ? ((juce::roundToInt (midiOf (now.noteOut, r)) % 12) + 12) % 12 : -1;
        const juce::Colour ink (0xff1d1410);
        for (int k = 0; k < 12; ++k)
        {
            const bool allowed = dsp::NoteChooser::isAllowed (k, notes);
            const float a = angleOf ((float) k);
            g.setColour (ink.withAlpha (allowed ? 1.0f : 0.4f));
            shapes::hand (g, c, a, radius - (allowed ? 7.0f : 4.0f) * s, radius - 1.5f * s, allowed ? 2.2f : 1.2f);
            if (! allowed && k != current)
                continue; // a note that isn't in the key has only its mark
            const auto where = juce::Rectangle<float> (24.0f, 15.0f).withCentre (dial.ofNote (k));
            if (k == current)
            {
                g.setColour (inks.signal);
                g.fillRoundedRectangle (where.withSizeKeepingCentre (22.0f, 16.0f), 3.0f);
            }
            g.setColour (k == current ? face : ink);
            g.setFont (k == current ? type::semibold (type::small) : type::regular (type::small));
            g.drawText (Viritys::keyNames()[k], where, juce::Justification::centred);
        }
        if (sounds)
        {
            g.setColour (ink.withAlpha (0.75f));
            shapes::hand (g, c, angleOf (midiOf (now.noteIn, r)), 0.0f, radius - 24.0f * s, 1.4f);
            g.setColour (inks.signal);
            shapes::hand (g, c, angleOf (midiOf (now.noteOut, r)), -7.0f * s, radius - 24.0f * s, 3.4f);
        }
        g.setColour (ink);
        g.fillEllipse (instrument::circle (c, 5.0f * s));

        // The ignition.
        const bool finding = r.on && r.value ("findkey") > 0.5f;
        g.setColour (rubber);
        disc (middle, 145.0f, 7.5f);
        g.setColour (chrome);
        disc (middle, 145.0f, 5.8f);
        if (finding)
        {
            g.setColour (chrome);
            line ({ { middle, 145.0f }, { middle + 11.0f, 151.0f } }, 3.2f);
            g.fillEllipse (instrument::circle (at (middle + 16.0f, 153.0f), 6.0f * s));
            g.setColour (inks.third);
            g.fillEllipse (instrument::circle (at (middle + 17.0f, 153.5f), 2.2f * s));
        }
        else
        {
            g.setColour (rubber);
            g.fillRect (juce::Rectangle<float> (2.0f * s, 7.0f * s).withCentre (at (middle, 145.0f)));
        }
    }

    /** The tune over the last six seconds, on the notes that are allowed: what comes in, and what goes out. */
    void drawTune (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r)
    {
        float low = 1000.0f, high = -1000.0f;
        for (int k = 0; k < LevelHistory::size; ++k)
            for (float hz : { r.history[k].noteIn, r.history[k].noteOut })
                if (hz > 0.0f)
                {
                    low = juce::jmin (low, midiOf (hz, r));
                    high = juce::jmax (high, midiOf (hz, r));
                }
        // An octave and a half at least, moving in steps of a few notes so that the lines mostly stand still.
        int bottom = low > high ? 48 : 3 * (int) std::floor ((low - 1.0f) / 3.0f), top = low > high ? 66 : 3 * (int) std::ceil ((high + 1.0f) / 3.0f);
        while (top - bottom < 18)
            ((top - bottom) % 2 == 0 ? top : bottom) += (top - bottom) % 2 == 0 ? 3 : -3;
        const auto plot = instrument::plotArea (graph).withTrimmedTop (4.0f).withTrimmedBottom (-10.0f);
        const auto lines = plot.withTrimmedLeft (30.0f);
        auto y = [&] (float note) { return plot.getBottom() - plot.getHeight() * (note - (float) bottom) / (float) (top - bottom); };
        const int notes = r.as<Viritys>().getAllowedNotes();
        const float row = plot.getHeight() / (float) (top - bottom);
        g.setFont (type::regular (type::small));
        float lastName = 1.0e6f;
        for (int note = bottom; note <= top; ++note)
            if (dsp::NoteChooser::isAllowed (note, notes) && (row > 3.2f || note % 12 == 0))
            {
                g.setColour (inks.line);
                g.fillRect (lines.getX(), y ((float) note) - 0.5f, lines.getWidth(), note % 12 == 0 ? 2.0f : 1.0f);
                if (lastName - y ((float) note) < 13.0f)
                    continue;
                lastName = y ((float) note);
                g.setColour (inks.quiet);
                g.drawText (EffectBase::noteName (note), juce::Rectangle<float> (plot.getX(), lastName - 7.0f, 28.0f, 14.0f), juce::Justification::centredLeft);
            }

        auto tune = [&] (float LevelHistory::Moment::* which, float glides)
        {
            juce::Path p;
            float before = 0.0f;
            for (int k = 0; k < LevelHistory::size; ++k)
            {
                const float hz = r.history[k].*which;
                if (hz > 0.0f)
                {
                    const juce::Point<float> pt (lines.getX() + lines.getWidth() * (float) k / (float) (LevelHistory::size - 1), y (midiOf (hz, r)));
                    if (before > 0.0f && std::abs (12.0f * std::log2 (hz / before)) < glides)
                        p.lineTo (pt);
                    else
                    {
                        p.startNewSubPath (pt);
                        p.lineTo (pt.translated (0.5f, 0.0f)); // one moment alone is a dot
                    }
                }
                before = hz;
            }
            return p;
        };
        auto pen = [] (float width) { return juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        g.setColour (inks.quiet);
        g.strokePath (tune (&LevelHistory::Moment::noteIn, 7.0f), pen (1.8f));
        g.setColour (inks.signal);
        g.strokePath (tune (&LevelHistory::Moment::noteOut, 7.0f), pen (3.4f));

        const auto now = r.history[LevelHistory::size - 1];
        juce::String right ("No note right now");
        if (now.noteIn > 0.0f && now.noteOut > 0.0f)
        {
            const float in = midiOf (now.noteIn, r);
            const int nearest = juce::roundToInt (in), cents = juce::roundToInt (100.0f * (in - (float) nearest));
            right = EffectBase::noteName (nearest) + (cents == 0 ? juce::String() : (cents > 0 ? " +" : " ") + juce::String (cents)) + " in, "
                    + EffectBase::noteName (juce::roundToInt (midiOf (now.noteOut, r))) + " out";
        }
        instrument::caption (g, graph, inks, "Sung, and tuned", right);
    }
} // namespace

/** Viritys: a moped that has been tuned a little more than the law allows. */
const Look mopedLook {
    "Kick it to start",
    "Parked at the kiosk (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // Racing stripes.
        const auto edge = shapes::headerEdge (a, 8.0f);
        g.setColour (inks.third);
        g.fillRect (edge.withHeight (3.0f));
        g.setColour (juce::Colour (0xfff7f1e4));
        g.fillRect (edge.withTrimmedTop (5.0f));
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r)
    {
        drawHandlebar (g, a.object, inks, r);
        drawTune (g, a.graph, inks, r);
    }
};

} // namespace afax
