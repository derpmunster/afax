#pragma once
#include "Common.h"

/** B: one printed winter landscape. The signal is a ski track through it, there are no boxes: each effect is a piece
    of the same snow, and the amp is the red cottage on the way. Four inks on white paper, and red is what is on. */
namespace poljin::looks {

class Fells final : public ui::Style
{
    static constexpr juce::uint32 navy = 0xff16283c, snow = 0xfff8fafb, sky = 0xffd3e1ea, far = 0xffb5cad8, mid = 0xff8fabbe, slate = 0xff4a6479, red = 0xffc2371f, barn = 0xff9c2f1c, timber = 0xff33424f, pale = 0xffd9e3ea;

    /** The same fells for everybody: x is on the board. */
    static float ridge (float x, int layer)
    {
        const float o = static_cast<float> (layer);
        const float big = std::sin (x / (118 - 31 * o) + 1.3f + 2.1f * o), small = std::sin (x / (47 - 12 * o) + 0.7f * o), tiny = std::sin (x / 17 + 3 * o);
        return 0.55f + 0.32f * big + 0.13f * small + 0.035f * tiny;
    }
    static Path fell (float from, float to, float foot, float tall, int layer)
    {
        Path p;
        p.startNewSubPath (from, foot);
        for (float x = from; x < to; x += 4) p.lineTo (x, foot - tall * ridge (x, layer));
        p.lineTo (to, foot - tall * ridge (to, layer));
        p.lineTo (to, foot);
        p.closeSubPath();
        return p;
    }
    /** x and y are on whatever is drawn, and `shift` is how far that is from the board's left edge. */
    static void land (Graphics& g, float left, float right, float top, float bottom, float shift, bool lit)
    {
        const auto draw = [&] (juce::uint32 c, float foot, float tall, int layer)
        {
            auto p = fell (left + shift, right + shift, foot, tall, layer);
            p.applyTransform (juce::AffineTransform::translation (-shift, 0));
            g.setColour (lit ? Colour (c) : Colour (c).withMultipliedSaturation (0.2f));
            g.fillPath (p);
        };
        g.setColour (Colour (sky));
        g.fillRect (left, top, right - left, bottom - top);
        draw (far, top + horizon, 42, 0);
        draw (mid, top + horizon, 25, 1);
        g.setColour (Colour (snow));
        g.fillRect (left, top + horizon - 0.5f, right - left, bottom - top - horizon + 0.5f);
    }
    static constexpr float horizon = 76;

    static void spruce (Graphics& g, P foot, float tall, Colour c)
    {
        Path p;
        for (int k = 0; k < 4; ++k)
        {
            const float top = foot.y - tall * (1 - 0.2f * static_cast<float> (k)), w = tall * (0.10f + 0.055f * static_cast<float> (k));
            p.addTriangle (foot.x - w, top + tall * 0.34f, foot.x + w, top + tall * 0.34f, foot.x, top);
        }
        p.addRectangle (foot.x - 1, foot.y - tall * 0.1f, 2, tall * 0.1f);
        g.setColour (c);
        g.fillPath (p);
    }

    static bool warm (const ui::Ground& g) { return g.on == ui::Stand::Amp || g.on == ui::Stand::Cabinet; }
    static Colour words (const ui::Ground& g, bool dim) { return warm (g) ? Colour (dim ? 0xffd5d0cc : 0xffffffff) : Colour (dim ? 0xff61778a : navy); }

public:
    Colour ink (Ink i) const override { return Colour (i == Ink::Quiet ? slate : navy); }

    void bar (Graphics& g, Area a) override
    {
        g.setColour (Colour (snow));
        g.fillRect (a);
        g.setColour (Colour (navy));
        g.fillRect (a.withTop (a.getBottom() - 2));
        write (g, "POLJIN", a.withTrimmedLeft (24), font (17, true).withExtraKerningFactor (0.18f), Colour (navy));
    }

    void board (Graphics& g, const ui::BoardView& v) override
    {
        const float second = v.row[1].getY() - 6;
        land (g, 0, v.area.getWidth(), 0, second, 0, true);
        land (g, 0, v.area.getWidth(), second, v.shelf.getY(), 610, true);
        // the ski track, just under the horizon
        const float down = horizon + 4 - v.input.y + v.row[0].getY() - 8;
        auto track = v.signal;
        track.applyTransform (juce::AffineTransform::translation (0, down));
        g.setColour (Colour (slate));
        g.strokePath (track, juce::PathStrokeType (6));
        g.setColour (Colour (snow));
        g.strokePath (track, juce::PathStrokeType (3));
        for (const auto& [c, name] : { std::pair { v.input, "Input" }, { v.output, "Output" } })
        {
            const P at { c.x, c.y + down };
            g.setColour (Colour (navy)); // a pole beside the track
            g.fillRect (at.x - 1, at.y - 24, 2.0f, 24.0f);
            Path sign;
            sign.addTriangle (at.x + 1, at.y - 24, at.x + 1, at.y - 13, at.x + 13, at.y - 18.5f);
            g.setColour (Colour (red));
            g.fillPath (sign);
            write (g, name, Area (48, 18).withCentre (at + P (0, 15)), font (13), Colour (navy), Justification::centred);
        }
        g.setColour (Colour (pale)); // where one place ends and the next begins
        for (int row = 0; row < 2; ++row)
            for (float x = v.row[row].getX() + 151; x < v.row[row].getRight(); x += 156)
                if (v.signal.getBounds().getBottom() > v.row[row].getY() && (row == 0 || v.output.y > v.row[1].getY()) && (row == 1 || v.output.y > v.row[1].getY() || x < v.output.x - 40))
                    g.fillRect (x - 0.75f, v.row[row].getY() + horizon + 8, 1.5f, v.row[row].getHeight() - horizon - 16);
        if (v.landing) { g.setColour (Colour (red)); g.drawRect (*v.landing, 2.5f); }

        g.setColour (Colour (sky));
        g.fillRect (v.shelf);
        g.setColour (Colour (v.overShelf ? red : navy));
        g.fillRect (v.shelf.withHeight (2));
    }

    void tile (Graphics& g, const ui::TileView& v) override
    {
        const auto a = v.area;
        if (warm (v.ground)) return building (g, v);
        const float x0 = static_cast<float> (v.at.x);
        if (v.lifted) land (g, 0, a.getWidth(), -8, a.getHeight(), x0, v.ground.lit);
        const auto dark = Colour (v.ground.lit ? navy : mid);
        const float foot = horizon - 8;
        const juce::Graphics::ScopedSaveState state (g);
        switch (*v.ground.pedal)
        {
            case T::Paine: // snow weighs the spruce down, more with Squeeze
            {
                const float squeeze = v.value ("squeeze");
                for (const auto& [x, tall] : { std::pair { 92.0f, 26.0f }, { 112.0f, 34.0f }, { 131.0f, 24.0f } })
                {
                    const float t = tall * (1.15f - 0.5f * squeeze);
                    Path p, load;
                    for (int k = 0; k < 4; ++k)
                    {
                        const float top = foot - t * (1 - 0.2f * static_cast<float> (k)), w = tall * (0.12f + 0.06f * static_cast<float> (k)) * (0.85f + 0.5f * squeeze), droop = t * 0.34f;
                        p.addTriangle (x - w, top + droop, x + w, top + droop, x, top);
                        load.startNewSubPath (x - w * 0.95f, top + droop * 0.95f);
                        load.quadraticTo (x - w * 0.3f, top + droop * 0.5f, x, top);
                        load.quadraticTo (x + w * 0.3f, top + droop * 0.5f, x + w * 0.95f, top + droop * 0.95f);
                    }
                    g.setColour (dark);
                    g.fillPath (p);
                    g.setColour (Colour (snow));
                    g.strokePath (load, juce::PathStrokeType (0.8f + 2.6f * squeeze, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                break;
            }
            case T::Pakkanen: // icicles from the top of the sheet, longer with Drive
            {
                juce::Random r (3);
                const float drive = v.value ("drive");
                Path ice;
                for (float x = 88; x < 146;)
                {
                    const float wide = 7 + 5 * r.nextFloat(), tall = (6 + 26 * r.nextFloat()) * (0.3f + 0.9f * drive);
                    ice.startNewSubPath (x, 40);
                    ice.quadraticTo (x + wide * 0.38f, 40 + tall * 0.35f, x + wide * 0.5f, 40 + tall);
                    ice.quadraticTo (x + wide * 0.62f, 40 + tall * 0.35f, x + wide, 40);
                    ice.closeSubPath();
                    x += wide;
                }
                g.setColour (dark); // a snowy branch carries them
                g.fillRect (84.0f, 38.0f, 62.0f, 2.5f);
                g.setColour (Colour (snow));
                g.fillPath (ice);
                g.setColour (dark);
                g.strokePath (ice, juce::PathStrokeType (1.1f));
                g.setColour (Colour (snow));
                g.fillRoundedRectangle (84, 35, 62, 3.6f, 1.8f);
                break;
            }
            case T::Kaiku: // one peak, again and again, as many as Repeats leaves
            {
                const float keep = 0.35f + 0.6f * v.value ("repeats"), step = 8 + 16 * v.value ("time");
                for (int i = 6; i >= 0; --i)
                {
                    const float k = std::pow (keep, static_cast<float> (i)), tall = 34 * k, x = 66 + step * static_cast<float> (i);
                    if (tall < 3) continue;
                    Path p, cap;
                    const float base = horizon - 1;
                    p.addTriangle (x - tall * 0.8f, base, x + tall * 0.8f, base, x, base - tall);
                    cap.addTriangle (x - tall * 0.26f, base - tall * 0.67f, x + tall * 0.26f, base - tall * 0.67f, x, base - tall);
                    g.setColour (Colour (far).interpolatedWith (dark, 0.25f + 0.75f * k));
                    g.fillPath (p);
                    g.setColour (Colour (snow));
                    g.fillPath (cap);
                    g.strokePath (p, juce::PathStrokeType (1));
                }
                break;
            }
            case T::Usva: // mist climbs up the wood with Blend
            {
                juce::Random r (8);
                for (float x = 8; x < 146; x += 10.5f) spruce (g, { x, horizon - 8 }, (x < 62 ? 14.0f : 20.0f) + 10 * r.nextFloat(), dark);
                mist (g, { 0, 40, 146, horizon - 42 }, v.value ("blend"), Colour (snow));
                break;
            }
            default: ui::drawPedalArt (g, *v.ground.pedal, v.picture.withTrimmedBottom (4).withTrimmedLeft (70), dark, Colour (far));
        }
        write (g, v.name, v.nameArea, font (17, true), words (v.ground, ! v.ground.lit));
        write (g, v.kind, v.kindArea, font (13), words (v.ground, ! v.ground.lit));
    }

    /** The amp is a red cottage, the cabinet the grey barn beside it. Snow lies on both, and both stand in it. */
    void building (Graphics& g, const ui::TileView& v)
    {
        const auto a = v.area;
        const bool amp = v.ground.on == ui::Stand::Amp;
        auto wall = Colour (amp ? barn : timber);
        if (! v.ground.lit) wall = Colour (0xff5d6a75);
        const auto body = a.withTrimmedTop (30).withTrimmedBottom (3).reduced (1, 0);
        g.setColour (wall);
        g.fillRect (body);
        g.setColour (wall.darker (0.18f)); // boards upright on the cottage, logs on the barn
        if (amp) for (float x = body.getX() + 12; x < body.getRight() - 4; x += 12) g.fillRect (x, body.getY(), 1.0f, body.getHeight());
        else for (float y = body.getY() + 14; y < body.getBottom(); y += 14) g.fillRect (body.getX(), y, body.getWidth(), 1.0f);
        g.setColour (Colour (snow));
        if (amp) for (const float x : { body.getX(), body.getRight() - 3 }) g.fillRect (x, body.getY(), 3.0f, body.getHeight());
        Path roof;
        roof.startNewSubPath (0, 32);
        roof.lineTo (9, 2);
        roof.lineTo (a.getWidth() - 9, 2);
        roof.lineTo (a.getWidth(), 32);
        roof.closeSubPath();
        g.fillPath (roof);
        g.setColour (Colour (navy));
        g.strokePath (roof, juce::PathStrokeType (1.4f));
        g.setColour (Colour (snow)); // drift at the foot of the wall
        Path drift;
        drift.startNewSubPath (0, a.getHeight() + 1);
        drift.quadraticTo (a.getWidth() * 0.3f, a.getHeight() - 7, a.getWidth() * 0.55f, a.getHeight() - 3);
        drift.quadraticTo (a.getWidth() * 0.8f, a.getHeight() - 1, a.getWidth(), a.getHeight() - 5);
        drift.lineTo (a.getWidth(), a.getHeight() + 1);
        drift.closeSubPath();
        g.fillPath (drift);
        write (g, v.name, v.nameArea.translated (5, 0), font (17, true), Colour (navy));
    }

    void tileFrame (Graphics& g, const ui::TileView& v) override
    {
        if (! v.lifted && ! v.chosen) return;
        g.setColour (Colour (v.lifted ? red : navy));
        g.drawRect (v.area.reduced (1), v.lifted || v.keys ? 2.5f : 1.2f);
    }

    void card (Graphics& g, const ui::CardView& v) override
    {
        const auto a = v.area.reduced (1).withTrimmedTop (4).withTrimmedRight (4);
        const auto foot = a.withTop (a.getBottom() - 39);
        const auto sheet = [&] (Area r) { g.setColour (Colour (snow)); g.fillRect (r); g.setColour (Colour (navy)); g.drawRect (r, 1.2f); };
        if (v.left == 2) sheet (a.translated (4, -4));
        if (v.left > 0)
        {
            sheet (a);
            const auto picture = a.withBottom (foot.getY()).reduced (3).withTrimmedBottom (-2);
            g.setColour (Colour (sky));
            g.fillRect (picture);
            ui::drawPedalArt (g, v.type, picture, Colour (navy), Colour (sky));
        }
        else { g.setColour (Colour (mid)); g.drawRect (a, 1.2f); }
        const auto c = Colour (v.left > 0 ? navy : slate);
        write (g, ui::text (poljin::pedalInfo (v.type).name), foot.withHeight (21), font (13, true), c, Justification::centred);
        write (g, v.left > 0 ? juce::String (v.left) + " left" : juce::String ("In use"), foot.withTrimmedTop (19), font (13), c, Justification::centred);
        if (v.chosen || v.over) { g.setColour (Colour (red)); g.drawRect (a, v.chosen ? 3.0f : 1.8f); }
    }

    void knob (Graphics& g, const ui::KnobView& v) override
    {
        const auto c = v.ring.getCentre();
        const float r = v.ring.getWidth() * 0.5f;
        const bool on = warm (v.ground);
        const auto line = words (v.ground, v.dim);
        g.setColour (on ? Colour (snow) : Colour (0xffffffff));
        g.fillEllipse (disc (c, 2 * r - 2));
        arc (g, c, r - 3, 0, 1, 4, Colour (pale));
        arc (g, c, r - 3, v.rest, v.part, 4, v.busy ? Colour (red) : v.dim ? Colour (mid) : Colour (navy));
        const float at = turnFrom + turnAll * v.part;
        g.setColour (v.busy ? Colour (red) : v.dim ? Colour (mid) : Colour (navy));
        g.drawLine ({ c.getPointOnCircumference (r + 1.5f, at), c.getPointOnCircumference (r - 5.5f, at) }, 3.4f);
        write (g, v.value, v.ring, font (13, true), Colour (v.dim ? slate : navy), Justification::centred);
        write (g, v.name, v.nameArea, font (v.nameSize), line, Justification::centred);
        if (v.keys) focus (g, v.area, line);
    }

    void lamp (Graphics& g, const ui::Ground&, Area a, bool lit, bool over, bool keys) override
    {
        const auto c = a.getCentre(); // the low sun
        g.setColour (Colour (lit ? red : snow));
        g.fillEllipse (disc (c, 18));
        g.setColour (Colour (over || ! lit ? navy : red));
        g.drawEllipse (disc (c, 18), 1.6f);
        if (keys) focus (g, a, Colour (navy));
    }

    void menu (Graphics& g, const ui::MenuView& v) override
    {
        drawMenu (g, v, { Colour (snow), Colour (warm (v.ground) ? snow : slate), Colour (v.dim ? slate : navy), Colour (v.dim ? slate : red), Colour (far), 0 });
    }

    void level (Graphics& g, const ui::LevelView& v) override
    {
        const auto c = words (v.ground, v.dim);
        drawLevel (g, v, { c, warm (v.ground) ? Colour (slate) : Colour (far), c, Colour (v.over ? red : snow), c });
    }

    void speaker (Graphics& g, const ui::SpeakerView& v) override
    {
        g.setColour (Colour (snow));
        g.fillRect (v.area);
        drawSpeaker (g, v, Colour (far), Colour (v.dim ? mid : navy), Colour (slate), Colour (navy), Colour (navy));
        g.setColour (Colour (far));
        g.fillRect (v.area.getX(), v.travel.getY() - 13, v.area.getWidth(), 1.5f);
    }

    void mic (Graphics& g, const ui::Ground&, Area a, int number, bool dim, bool busy, bool keys) override
    {
        const bool filled = busy || (number == 1 && ! dim);
        drawMic (g, a, number, busy ? Colour (red) : filled ? Colour (navy) : Colour (snow), Colour (busy ? red : dim ? mid : navy), filled ? Colour (0xffffffff) : Colour (dim ? slate : navy), keys);
    }

    void button (Graphics& g, Area a, const juce::String& words_, bool enabled, bool over, bool down, bool keys) override
    {
        g.setColour (Colour (down ? far : snow));
        g.fillRect (a);
        g.setColour (Colour (! enabled ? far : over ? red : navy));
        g.drawRect (a.reduced (0.5f), 1.4f);
        write (g, words_, a, font (13, true), Colour (enabled ? navy : mid), Justification::centred);
        if (keys) focus (g, a, Colour (navy));
    }
};

} // namespace poljin::looks
