#pragma once
#include "Common.h"

/** A: a board of planks with painted metal boxes on it. Each effect has a paint and a print of its own, the print
    follows a knob, and the signal is a cable. */
namespace poljin::looks {

class Enamel final : public ui::Style
{
    struct Paint { juce::uint32 coat, print, words, cap; };
    static Paint paintOf (T t)
    {
        static constexpr Paint paints[] {
            { 0xff6b5442, 0xffa58a6c, 0xfffff4e2, 0xff2b2019 }, // Routa: earth
            { 0xff1d4a78, 0xff6fa3cf, 0xfff4f8fc, 0xfff2e9d8 }, // Paine: deep water
            { 0xffb23a2c, 0xfff0a48c, 0xfffff5ee, 0xff2a1210 }, // Isku: red
            { 0xffb4d9e8, 0xff2d6f94, 0xff0d2a3a, 0xff14394d }, // Pakkanen: ice
            { 0xffd5702a, 0xff5b2310, 0xff2a0f05, 0xff2a1a14 }, // Ahjo: glowing iron
            { 0xff8fa35c, 0xff3f4f22, 0xff182007, 0xff26301a }, // Halla: meadow
            { 0xff13404c, 0xff7fc0cc, 0xffeefafc, 0xffd8e6e8 }, // Railo: ice wall
            { 0xffdcd5ea, 0xff6a57a0, 0xff231a3d, 0xff3a2e5e }, // Kide: violet ice
            { 0xff0f6b6b, 0xff8fd3cb, 0xfff1fffd, 0xfff0e8d6 }, // Avanto: black water
            { 0xffc3cad1, 0xff55626f, 0xff18202a, 0xff2d3742 }, // Tuisku: blown snow
            { 0xff4b3a86, 0xff8fe0b4, 0xfff6f2ff, 0xfff0ecfa }, // Revontuli: night sky
            { 0xff232f52, 0xffa9b8e6, 0xfff2f5ff, 0xffe6e9f4 }, // Napa: midwinter
            { 0xffe2ae38, 0xff6a4209, 0xff2c1a02, 0xff33200a }, // Kaiku: autumn hill
            { 0xff93aba4, 0xff2f4a45, 0xff10201d, 0xff24403b }, // Usva: mist
            { 0xff3a3432, 0xffd9a15a, 0xfffff6ea, 0xffe9ddc8 }, // Höyry: soot and brass
        };
        return paints[static_cast<int> (t)];
    }
    struct Set { Colour coat, print, words, cap, capWords, well; };
    static Set of (const ui::Ground& g)
    {
        Set s;
        if (g.pedal)
        {
            const auto p = paintOf (*g.pedal);
            s = { Colour (p.coat), Colour (p.print), Colour (p.words), Colour (p.cap), Colour (p.cap).getPerceivedBrightness() > 0.5f ? Colour (0xff1b1b1f) : Colour (0xfffffaf0), {} };
        }
        else
            s = { Colour (0xff2b2a2c), Colour (0xffd9c9a3), Colour (0xfff7eedb), Colour (0xffd9c9a3), Colour (0xff1d1a14), {} };
        if (! g.lit)
        {
            const auto fade = [] (Colour c) { return c.withMultipliedSaturation (0.25f).withMultipliedBrightness (0.55f); };
            s.coat = fade (s.coat); s.print = fade (s.print); s.words = Colour (0xffcfcac2); s.cap = Colour (0xff3a3836); s.capWords = Colour (0xffcfcac2);
        }
        s.well = s.coat.interpolatedWith (Colour (0xff0c0a09), 0.82f);
        return s;
    }

    static constexpr juce::uint32 wood = 0xff8a5a36, gap = 0xff3d2415, grain = 0xff7a4d2c, light = 0xfffff3df, felt = 0xff2a1a11;

    static void planks (Graphics& g, Area a, float tall)
    {
        g.setColour (Colour (gap));
        g.fillRect (a);
        juce::Random r (7);
        for (float y = a.getY(); y < a.getBottom(); y += tall)
        {
            const auto plank = Area (a.getX(), y, a.getWidth(), tall - 3).getIntersection (a);
            g.setColour (Colour (wood).interpolatedWith (Colour (0xff9c6a42), r.nextFloat() * 0.7f));
            g.fillRect (plank);
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (plank.getSmallestIntegerContainer());
            Path lines;
            for (int i = 0; i < 4; ++i)
            {
                const float y0 = plank.getY() + tall * (0.12f + 0.23f * static_cast<float> (i)), bow = r.nextFloat() * 5 + 2, at = a.getWidth() * r.nextFloat();
                for (float x = 0; x <= a.getWidth() + 24; x += 24)
                {
                    const P p { a.getX() + x, y0 + bow * std::exp (-(x - at) * (x - at) / 16000.0f) + std::sin (x / 170 + static_cast<float> (i)) };
                    if (x <= 0) lines.startNewSubPath (p); else lines.lineTo (p);
                }
            }
            g.setColour (Colour (grain));
            g.strokePath (lines, juce::PathStrokeType (1.2f));
        }
    }

    /** What the name means, as far as a knob has it. */
    static void print (Graphics& g, const ui::TileView& v, const Set& s)
    {
        const auto a = v.picture;
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (a.getSmallestIntegerContainer());
        const auto dark = s.coat.interpolatedWith (s.print, 0.28f);
        g.setColour (dark);
        g.fillRect (a);
        g.setColour (s.print);
        switch (*v.ground.pedal)
        {
            case T::Paine: // two weights press the layers between them, deeper with Squeeze
            {
                const float squeeze = v.value ("squeeze");
                for (int i = 0; i < 7; ++i)
                {
                    const float off = (static_cast<float> (i) - 3) * 5.6f;
                    Path p;
                    for (float x = 0; x <= a.getWidth(); x += 3)
                    {
                        const float d = x - a.getWidth() * 0.5f, k = 1 - (0.25f + 0.7f * squeeze) * std::exp (-d * d / 700.0f);
                        const P q { a.getX() + x, a.getCentreY() + off * k };
                        if (x <= 0) p.startNewSubPath (q); else p.lineTo (q);
                    }
                    g.strokePath (p, juce::PathStrokeType (2.2f));
                }
                break;
            }
            case T::Pakkanen: // icicles grow with Drive
            {
                juce::Random r (12);
                const float drive = v.value ("drive");
                g.fillRect (a);
                g.setColour (Colour (0xfff2fafd));
                g.fillRect (a.withHeight (4));
                for (float x = a.getX() - 3; x < a.getRight();)
                {
                    const float wide = 8 + 8 * r.nextFloat(), tall = 5 + (4 + 24 * r.nextFloat()) * (0.25f + 0.95f * drive);
                    Path p;
                    p.startNewSubPath (x, a.getY() + 3);
                    p.quadraticTo (x + wide * 0.36f, a.getY() + 4 + tall * 0.3f, x + wide * 0.5f, a.getY() + 4 + tall);
                    p.quadraticTo (x + wide * 0.64f, a.getY() + 4 + tall * 0.3f, x + wide, a.getY() + 3);
                    p.closeSubPath();
                    g.fillPath (p);
                    x += wide;
                }
                break;
            }
            case T::Kaiku: // the hill comes back, smaller each time, for as long as Repeats lets it
            {
                const float repeats = v.value ("repeats"), step = 14 + 26 * v.value ("time");
                for (int i = 6; i >= 0; --i)
                {
                    const float k = std::pow (0.35f + 0.6f * repeats, static_cast<float> (i)), x = a.getX() + 20 + step * static_cast<float> (i), tall = 31 * k;
                    if (tall < 2.5f) continue;
                    Path p;
                    p.startNewSubPath (x - tall * 0.75f, a.getBottom());
                    p.lineTo (x - tall * 0.15f, a.getBottom() - tall);
                    p.lineTo (x + tall * 0.12f, a.getBottom() - tall * 0.72f);
                    p.lineTo (x + tall * 0.3f, a.getBottom() - tall * 0.82f);
                    p.lineTo (x + tall * 0.85f, a.getBottom());
                    p.closeSubPath();
                    g.setColour (dark.interpolatedWith (s.print, 0.35f + 0.65f * k));
                    g.fillPath (p);
                    g.setColour (dark);
                    g.strokePath (p, juce::PathStrokeType (1.4f));
                }
                break;
            }
            case T::Usva: // mist rises over the trees with Blend
            {
                juce::Random r (5);
                for (float x = a.getX() + 3; x < a.getRight(); x += 9.5f)
                {
                    const float tall = 17 + 16 * r.nextFloat(), half = tall * 0.24f;
                    Path p;
                    for (int k = 0; k < 3; ++k)
                    {
                        const float top = a.getBottom() - tall * (1 - 0.24f * static_cast<float> (k)), w = half * (0.55f + 0.24f * static_cast<float> (k));
                        p.addTriangle (x - w, top + tall * 0.44f, x + w, top + tall * 0.44f, x, top);
                    }
                    p.addRectangle (x - 1, a.getBottom() - 8, 2, 8);
                    g.fillPath (p);
                }
                mist (g, a, v.value ("blend"), Colour (0xffeef3f1));
                break;
            }
            default: ui::drawPedalArt (g, *v.ground.pedal, a, s.print, dark);
        }
    }

public:
    Colour ink (Ink i) const override { return i == Ink::Quiet ? Colour (0xfff0dcbf) : Colour (light); }

    void bar (Graphics& g, Area a) override
    {
        g.setColour (Colour (felt));
        g.fillRect (a);
        write (g, "POLJIN", a.withTrimmedLeft (24), font (17, true).withExtraKerningFactor (0.18f), Colour (light));
    }

    void board (Graphics& g, const ui::BoardView& v) override
    {
        planks (g, v.area.withBottom (v.shelf.getY()), 67);
        const auto cable = v.signal.createPathWithRoundedCorners (8);
        g.setColour (Colour (0xff17120f));
        g.strokePath (cable, juce::PathStrokeType (7));
        const auto plug = [&] (P c)
        {
            g.setColour (Colour (0xff17120f));
            g.fillEllipse (disc (c, 24));
            g.setColour (Colour (0xffd8d5cf));
            g.fillEllipse (disc (c, 16));
            g.setColour (Colour (0xff17120f));
            g.fillEllipse (disc (c, 7));
        };
        plug (v.input);
        plug (v.output);
        for (const auto& [c, words] : { std::pair { v.input, "Input" }, { v.output, "Output" } })
        {
            const auto label = Area (48, 19).withCentre (c + P (0, 27));
            g.setColour (Colour (felt));
            g.fillRoundedRectangle (label, 3);
            write (g, words, label, font (13), Colour (light), Justification::centred);
        }
        if (v.landing) { g.setColour (Colour (light)); g.drawRoundedRectangle (*v.landing, 11, 3); }
        g.setColour (Colour (felt));
        g.fillRect (v.shelf);
        g.setColour (Colour (v.overShelf ? light : 0xff4d3222));
        g.fillRect (v.shelf.withHeight (3));
    }

    void tile (Graphics& g, const ui::TileView& v) override
    {
        const auto s = of (v.ground);
        const float corner = v.ground.pedal ? 11.0f : 4.0f;
        Path shape;
        shape.addRoundedRectangle (v.area, corner);
        g.setColour (s.coat.darker (0.55f)); // the side of the box
        g.fillPath (shape);
        g.setColour (s.coat);
        g.fillRoundedRectangle (v.area.withTrimmedBottom (4), corner);
        if (v.ground.pedal) print (g, v, s);
        else
        {
            g.setColour (s.print);
            g.fillRoundedRectangle (Area (6, 6, v.area.getWidth() - 42, 25), 2);
        }
        write (g, v.name, v.nameArea, font (17, true), v.ground.pedal ? s.words : s.capWords);
        write (g, v.kind, v.kindArea, font (13), s.words);
    }

    void tileFrame (Graphics& g, const ui::TileView& v) override
    {
        if (! v.lifted && ! v.chosen) return;
        g.setColour (Colour (light));
        g.drawRoundedRectangle (v.area.reduced (1.5f), v.ground.pedal ? 11.0f : 4.0f, v.lifted || v.keys ? 3.0f : 1.5f);
    }

    void card (Graphics& g, const ui::CardView& v) override
    {
        const auto s = of ({ ui::Stand::Pedal, v.type, true });
        const auto a = v.area.reduced (1).withTrimmedTop (5).withTrimmedRight (3);
        if (v.left == 0)
        {
            g.setColour (Colour (0xff4d3222));
            g.drawRoundedRectangle (a, 7, 1.5f);
        }
        if (v.left == 2) { g.setColour (s.coat.darker (0.45f)); g.fillRoundedRectangle (a.translated (3, -5), 7); }
        const auto foot = a.withTop (a.getBottom() - 39);
        if (v.left > 0)
        {
            Path shape;
            shape.addRoundedRectangle (a, 7);
            g.setColour (s.coat);
            g.fillPath (shape);
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (shape);
            const auto dark = s.coat.interpolatedWith (s.print, 0.28f);
            g.setColour (dark);
            g.fillRect (a.withBottom (foot.getY()));
            ui::drawPedalArt (g, v.type, a.withBottom (foot.getY()), s.print, dark);
        }
        const auto words = v.left > 0 ? s.words : Colour (0xffc9ad8f);
        write (g, ui::text (poljin::pedalInfo (v.type).name), foot.withHeight (21), font (13, true), words, Justification::centred);
        write (g, v.left > 0 ? juce::String (v.left) + " left" : juce::String ("In use"), foot.withTrimmedTop (19), font (13), words, Justification::centred);
        if (v.chosen || v.over) { g.setColour (Colour (light)); g.drawRoundedRectangle (a, 7, v.chosen ? 3.0f : 1.5f); }
    }

    void knob (Graphics& g, const ui::KnobView& v) override
    {
        const auto s = of (v.ground);
        const auto c = v.ring.getCentre();
        const float r = v.ring.getWidth() * 0.5f;
        for (int i = 0; i <= 10; ++i) // the printed scale
        {
            const float a = turnFrom + turnAll * static_cast<float> (i) / 10;
            g.setColour (s.words);
            g.drawLine ({ c.getPointOnCircumference (r - 0.5f, a), c.getPointOnCircumference (r - (i % 5 == 0 ? 3.6f : 2.6f), a) }, i % 5 == 0 ? 1.8f : 1.0f);
        }
        const auto cap = v.dim ? s.cap.interpolatedWith (s.coat, 0.35f) : s.cap;
        g.setColour (cap);
        g.fillEllipse (disc (c, 2 * r - 8.5f));
        const float at = turnFrom + turnAll * v.part;
        g.setColour (s.capWords);
        g.drawLine ({ c.getPointOnCircumference (r - 4.2f, at), c.getPointOnCircumference (r - 6.8f, at) }, 4.0f);
        write (g, v.value, v.ring, font (13, true), s.capWords, Justification::centred);
        write (g, v.name, v.nameArea, font (v.nameSize), s.words, Justification::centred);
        if (v.busy) { g.setColour (s.words); g.drawEllipse (disc (c, 2 * r - 7), 1.6f); }
        if (v.keys) focus (g, v.area, s.words);
    }

    void lamp (Graphics& g, const ui::Ground& on, Area a, bool lit, bool over, bool keys) override
    {
        const auto c = a.getCentre();
        g.setColour (Colour (0xff1a1614)); // the switch, and the lamp in it
        g.fillEllipse (disc (c, 23));
        g.setColour (over ? Colour (0xffffffff) : Colour (0xffc9c6c0));
        g.fillEllipse (disc (c, 20));
        g.setColour (Colour (0xff1a1614));
        g.fillEllipse (disc (c, 12));
        g.setColour (lit ? Colour (0xffff5a36) : Colour (0xff4a3a36));
        g.fillEllipse (disc (c, 8.5f));
        if (keys) focus (g, a, of (on).words);
    }

    void menu (Graphics& g, const ui::MenuView& v) override
    {
        const auto s = of (v.ground);
        drawMenu (g, v, { s.well, s.well, v.dim ? Colour (0xffb9b2a8) : Colour (0xfffffaf0), v.dim ? Colour (0xffb9b2a8) : Colour (0xffff7a56), Colour (0xff8d857c), 4 });
    }

    void level (Graphics& g, const ui::LevelView& v) override
    {
        const auto words = v.dim ? Colour (0xffb9b2a8) : Colour (light);
        drawLevel (g, v, { words, Colour (0xff6d5747), words, v.over ? Colour (0xffffffff) : Colour (0xffd9c9a3), Colour (0xff17120f) });
    }

    void speaker (Graphics& g, const ui::SpeakerView& v) override
    {
        g.setColour (Colour (0xffb99b68)); // the floor in front of it
        g.fillRect (v.area);
        drawSpeaker (g, v, Colour (0xff17120f), Colour (v.dim ? 0xff6d6257 : 0xffd9c9a3), Colour (0xff7a6a4c), Colour (0xffd9c9a3), Colour (light));
        g.setColour (Colour (0xff17120f));
        g.fillRect (v.area.getX(), v.travel.getY() - 13, v.area.getWidth(), 3.0f);
    }

    void mic (Graphics& g, const ui::Ground&, Area a, int number, bool dim, bool busy, bool keys) override
    {
        drawMic (g, a, number, dim ? Colour (0xff8f7a55) : busy ? Colour (0xffff5a36) : number == 1 ? Colour (0xff17120f) : Colour (0xfffff3df), Colour (0xff17120f),
                 ! dim && ! busy && number == 1 ? Colour (light) : Colour (0xff17120f), keys);
    }

    void button (Graphics& g, Area a, const juce::String& words, bool enabled, bool over, bool down, bool keys) override
    {
        g.setColour (Colour (down ? 0xff5e4330 : 0xff432b1d));
        g.fillRoundedRectangle (a, 4);
        write (g, words, a, font (13, true), ! enabled ? Colour (0xff927a66) : over ? Colour (0xffffffff) : Colour (light), Justification::centred);
        if (keys) focus (g, a, Colour (light));
    }

};

} // namespace poljin::looks
