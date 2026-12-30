#pragma once
#include "Common.h"

/** C: a measuring bench. Every effect is a module in a rack with a small screen that draws what its knobs do to the
    sound, and the color of a knob says what kind of knob it is: how much, which tone, how long, or how loud. */
namespace poljin::looks {

class Bench final : public ui::Style
{
    static constexpr juce::uint32 rack = 0xff59645d, plate = 0xffc3cbbf, ink_ = 0xff161c19, screen = 0xff13201c, grid = 0xff2c4239, trace = 0xffe9f2a6, white = 0xfff5f7f0,
        much = 0xffb5381f, tone = 0xff1f5f8b, time = 0xff8a5a00, loud = 0xff2a302d;

    static Colour jobOf (const juce::String& knob)
    {
        const auto is = [&] (std::initializer_list<const char*> names) { return std::any_of (names.begin(), names.end(), [&] (const char* n) { return knob == n; }); };
        if (is ({ "Level", "Blend", "Dry", "Master" })) return Colour (loud);
        if (is ({ "Time", "Attack", "Release", "Hold", "Decay", "Pre-delay", "Speed", "Swing", "Size", "Rate" })) return Colour (time);
        if (is ({ "Tone", "Tight", "Low", "Mid", "High", "Low cut", "Low mid", "High mid", "Bass", "Middle", "Treble", "Presence", "Body", "Focus", "Frequency", "Color", "Peak" })) return Colour (tone);
        return Colour (much);
    }

    static void line (Graphics& g, Area a, Colour c, const std::function<float (float)>& y, float width = 1.8f)
    {
        Path p;
        for (float x = 0; x <= 1.0001f; x += 1.0f / 120)
        {
            const P q { a.getX() + x * a.getWidth(), a.getBottom() - juce::jlimit (0.0f, 1.0f, y (x)) * a.getHeight() };
            if (x <= 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width));
    }

    /** Sketched, not computed from the engine: the shape and its direction are right, the numbers are not. */
    static void graph (Graphics& g, const ui::TileView& v, Area a, Colour c)
    {
        const auto faint = Colour (0xff6f8a70);
        switch (*v.ground.pedal)
        {
            case T::Paine: // out against in
            {
                const float knee = 0.85f - 0.6f * v.value ("squeeze"), ratio = 0.25f;
                line (g, a, faint, [] (float x) { return x; }, 1.0f);
                line (g, a, c, [=] (float x) { return x < knee ? x : knee + (x - knee) * ratio; });
                break;
            }
            case T::Pakkanen: // a wave, before and after
            {
                const float drive = 1 + 9 * v.value ("drive");
                const auto wave = [] (float x) { return std::sin (x * juce::MathConstants<float>::twoPi * 2); };
                line (g, a, faint, [=] (float x) { return 0.5f + 0.3f * wave (x); }, 1.0f);
                line (g, a, c, [=] (float x) { return 0.5f + 0.44f * std::tanh (drive * wave (x)) / std::tanh (drive); });
                break;
            }
            case T::Kaiku: // the stroke and its echoes
            {
                const float step = 0.08f + 0.22f * v.value ("time"), keep = 0.2f + 0.75f * v.value ("repeats"), blend = 0.35f + 0.65f * v.value ("blend");
                g.setColour (faint);
                g.fillRect (a.getX() + 2, a.getY(), 4.0f, a.getHeight());
                g.setColour (c);
                float tall = blend;
                for (float x = step; x < 0.99f; x += step, tall *= keep)
                    if (tall > 0.03f) g.fillRect (a.getX() + 2 + x * a.getWidth(), a.getBottom() - tall * a.getHeight(), 4.0f, tall * a.getHeight());
                break;
            }
            case T::Usva: // how it dies away
            {
                const float wait = 0.18f * v.value ("delay"), decay = 1.5f + 9 * (1 - v.value ("decay"));
                juce::Random r (3);
                g.setColour (faint);
                g.fillRect (a.getX() + 2, a.getY(), 4.0f, a.getHeight());
                Path p;
                for (float x = 0.06f + wait; x < 1; x += 0.016f)
                {
                    const float tall = std::exp (-(x - wait) * decay) * (0.55f + 0.45f * r.nextFloat()) * a.getHeight();
                    p.addRectangle (a.getX() + x * a.getWidth(), a.getBottom() - tall, 1.3f, tall);
                }
                g.setColour (c);
                g.fillPath (p);
                break;
            }
            default: ui::drawPedalArt (g, *v.ground.pedal, a, c, Colour (screen));
        }
    }

    static void drawScreen (Graphics& g, Area a)
    {
        g.setColour (Colour (screen));
        g.fillRect (a);
        g.setColour (Colour (grid));
        for (float x = a.getX() + a.getWidth() / 8; x < a.getRight() - 1; x += a.getWidth() / 8) g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        for (int i = 1; i < 3; ++i) g.fillRect (a.getX(), a.getY() + a.getHeight() * static_cast<float> (i) / 3, a.getWidth(), 1.0f);
    }

    static void module (Graphics& g, Area a, bool lit)
    {
        g.setColour (Colour (plate).withMultipliedBrightness (lit ? 1.0f : 0.8f));
        g.fillRect (a);
        g.setColour (Colour (ink_));
        g.drawRect (a, 1.4f);
    }

public:
    Colour ink (Ink i) const override { return Colour (i == Ink::Quiet ? 0xffe3e9df : white); }

    void bar (Graphics& g, Area a) override
    {
        g.setColour (Colour (ink_));
        g.fillRect (a);
        write (g, "POLJIN", a.withTrimmedLeft (24), font (17, true).withExtraKerningFactor (0.18f), Colour (white));
    }

    void board (Graphics& g, const ui::BoardView& v) override
    {
        g.fillAll (Colour (rack));
        for (const auto& row : v.row) // rails, and the holes where a module goes
        {
            g.setColour (Colour (0xff434d47));
            g.fillRect (row.withX (0).withWidth (v.area.getWidth()));
            for (float x = row.getX(); x < row.getRight() - 1; x += 156)
            {
                g.setColour (Colour (0xff4c5750));
                g.fillRect (Area (x, row.getY(), 146, row.getHeight()));
            }
        }
        g.setColour (Colour (trace));
        g.strokePath (v.signal, juce::PathStrokeType (3));
        for (const auto& [c, name] : { std::pair { v.input, "Input" }, { v.output, "Output" } })
        {
            g.setColour (Colour (ink_));
            g.fillEllipse (disc (c, 26));
            g.setColour (Colour (trace));
            g.drawEllipse (disc (c, 21), 3);
            write (g, name, Area (48, 18).withCentre (c + P (0, 26)), font (13), Colour (white), Justification::centred);
        }
        if (v.landing) { g.setColour (Colour (trace)); g.drawRect (*v.landing, 3); }
        g.setColour (Colour (ink_));
        g.fillRect (v.shelf);
        if (v.overShelf) { g.setColour (Colour (trace)); g.fillRect (v.shelf.withHeight (3)); }
    }

    void tile (Graphics& g, const ui::TileView& v) override
    {
        module (g, v.area, v.ground.lit);
        if (v.ground.pedal)
        {
            const auto s = v.picture.reduced (5, 0).withTrimmedTop (1);
            drawScreen (g, s);
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (s.getSmallestIntegerContainer());
            graph (g, v, s.reduced (3, 4), v.ground.lit ? Colour (trace) : Colour (0xff8a9a86));
        }
        write (g, v.name, v.nameArea.withX (8), font (17, true), Colour (ink_));
        write (g, v.kind, v.kindArea.withX (8), font (13), Colour (ink_));
    }

    void tileFrame (Graphics& g, const ui::TileView& v) override
    {
        if (! v.lifted && ! v.chosen) return;
        g.setColour (Colour (v.lifted ? trace : white));
        g.drawRect (v.area, v.lifted || v.keys ? 3.0f : 2.0f);
    }

    void card (Graphics& g, const ui::CardView& v) override
    {
        const auto a = v.area.reduced (1).withTrimmedTop (4).withTrimmedRight (4);
        const auto foot = a.withTop (a.getBottom() - 39);
        if (v.left == 2) module (g, a.translated (4, -4), false);
        if (v.left > 0)
        {
            module (g, a, true);
            const auto s = a.withBottom (foot.getY() + 1).reduced (4);
            g.setColour (Colour (screen));
            g.fillRect (s);
            ui::drawPedalArt (g, v.type, s, Colour (trace), Colour (screen));
        }
        else { g.setColour (Colour (rack)); g.drawRect (a, 1.4f); }
        const auto c = Colour (v.left > 0 ? ink_ : 0xffb5bfb1);
        write (g, ui::text (poljin::pedalInfo (v.type).name), foot.withHeight (21), font (13, true), c, Justification::centred);
        write (g, v.left > 0 ? juce::String (v.left) + " left" : juce::String ("In use"), foot.withTrimmedTop (19), font (13), c, Justification::centred);
        if (v.chosen || v.over) { g.setColour (Colour (trace)); g.drawRect (a, v.chosen ? 3.0f : 2.0f); }
    }

    void knob (Graphics& g, const ui::KnobView& v) override
    {
        const auto c = v.ring.getCentre();
        const float r = v.ring.getWidth() * 0.5f;
        const auto job = v.dim ? Colour (0xff77817a) : jobOf (v.name);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = turnFrom + turnAll * static_cast<float> (i) / 10;
            g.setColour (Colour (ink_));
            g.drawLine ({ c.getPointOnCircumference (r + 0.5f, a), c.getPointOnCircumference (r - 3, a) }, i % 5 == 0 ? 2.0f : 1.0f);
        }
        const float at = turnFrom + turnAll * v.part;
        Path hand; // one shape: a round cap with a nose
        hand.addTriangle (c.getPointOnCircumference (r, at), c.getPointOnCircumference (r - 7.5f, at - 0.42f), c.getPointOnCircumference (r - 7.5f, at + 0.42f));
        g.setColour (v.busy ? job.brighter (0.3f) : job);
        g.fillPath (hand);
        g.fillEllipse (disc (c, 2 * r - 9));
        write (g, v.value, v.ring, font (13, true), Colour (0xffffffff), Justification::centred);
        write (g, v.name, v.nameArea, font (v.nameSize), Colour (ink_), Justification::centred);
        if (v.keys) focus (g, v.area, Colour (ink_));
    }

    void lamp (Graphics& g, const ui::Ground&, Area a, bool lit, bool over, bool keys) override
    {
        const auto r = a.withSizeKeepingCentre (18, 22); // a rocker: the lit half is the one that is pressed
        g.setColour (Colour (ink_));
        g.fillRect (r);
        g.setColour (Colour (lit ? trace : 0xff56625b));
        g.fillRect (r.reduced (3).withHeight (7));
        g.setColour (Colour (lit ? 0xff56625b : plate));
        g.fillRect (r.reduced (3).withTop (r.getCentreY() + 1));
        if (over) { g.setColour (Colour (white)); g.drawRect (r, 1.5f); }
        if (keys) focus (g, a, Colour (ink_));
    }

    void menu (Graphics& g, const ui::MenuView& v) override
    {
        const auto c = Colour (v.dim ? 0xffa9b8a4 : trace);
        drawMenu (g, v, { Colour (screen), Colour (ink_), c, c, Colour (0xff46604f), 0 });
    }

    void level (Graphics& g, const ui::LevelView& v) override
    {
        const bool dark = v.ground.on == ui::Stand::Bar;
        const auto c = Colour (dark ? white : v.dim ? 0xff4a554e : ink_);
        drawLevel (g, v, { c, Colour (dark ? 0xff56625b : 0xff8a958b), c, Colour (v.over ? trace : white), Colour (ink_) });
    }

    void speaker (Graphics& g, const ui::SpeakerView& v) override
    {
        drawScreen (g, v.area);
        const auto c = Colour (v.dim ? 0xff8a9a86 : trace);
        drawSpeaker (g, v, Colour (screen), Colour (0xff4d6a55), Colour (0xff7f9c74), c, c);
        for (int i = 0; i < (v.secondDim ? 1 : 2); ++i) // where each stands, read from the two edges
        {
            const float front = v.travel.getY() - 13;
            g.setColour (Colour (0xff8fa67f));
            g.fillRect (v.mic[i].x - 0.5f, front, 1.0f, v.mic[i].y - front);
            g.fillRect (v.area.getX(), v.mic[i].y - 0.5f, v.mic[i].x - v.area.getX(), 1.0f);
        }
        g.setColour (c);
        g.fillRect (v.area.getX(), v.travel.getY() - 13, v.area.getWidth(), 1.5f);
    }

    void mic (Graphics& g, const ui::Ground&, Area a, int number, bool dim, bool busy, bool keys) override
    {
        const auto c = Colour (dim ? 0xff8a9a86 : busy ? white : trace);
        const bool filled = number == 1 || busy;
        drawMic (g, a, number, filled ? c : Colour (screen), c, filled ? Colour (screen) : c, keys);
    }

    void button (Graphics& g, Area a, const juce::String& words, bool enabled, bool over, bool down, bool keys) override
    {
        g.setColour (Colour (down ? 0xff56625b : 0xff343c38));
        g.fillRect (a);
        write (g, words, a, font (13, true), Colour (! enabled ? 0xff7d897f : over ? trace : white), Justification::centred);
        if (keys) focus (g, a, Colour (white));
    }
};

} // namespace poljin::looks
