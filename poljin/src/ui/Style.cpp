// The plain look. The knob, the lamp and the cards are from Takatalvi's window at 38f3e2b, without its glow.
#include "Style.h"
#include "PedalArt.h"

namespace poljin::ui {

using juce::Justification;
using juce::MathConstants;

namespace {

Style* chosen = nullptr;
const juce::Colour ampPaint { 0xff1a2234 };

juce::Colour paintOf (const Ground& g)
{
    if (! g.pedal) return ampPaint;
    const auto c = caseColour (*g.pedal);
    return g.lit ? c : c.withMultipliedSaturation (0.5f).withMultipliedBrightness (0.6f);
}

void chevron (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
{
    juce::Path p;
    p.startNewSubPath (c + juce::Point<float> (-3.5f, -1.75f));
    p.lineTo (c + juce::Point<float> (0, 1.75f));
    p.lineTo (c + juce::Point<float> (3.5f, -1.75f));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.6f));
}

} // namespace

Style& style() noexcept { static Style plain; return chosen != nullptr ? *chosen : plain; }
void useStyle (Style* s) noexcept { chosen = s; }

juce::Colour Style::ink (Ink i) const { return i == Ink::Strong ? colours::frost : i == Ink::Normal ? colours::soft : colours::dim; }

//==============================================================================
void Style::bar (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (colours::dusk);
    g.fillRect (area);
    g.setColour (colours::line);
    g.fillRect (area.withTop (area.getBottom() - 1.0f));
    write (g, "POLJIN", area.withTrimmedLeft (24.0f), font (17.0f, true).withExtraKerningFactor (0.18f), colours::frost);
}

void Style::strip (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (colours::well);
    g.fillRect (area);
    g.setColour (colours::line);
    g.fillRect (area.withTop (area.getBottom() - 1.0f));
}

void Style::board (juce::Graphics& g, const BoardView& v)
{
    g.fillAll (colours::night);
    if (v.landing)
    {
        g.setColour (colours::accent.withAlpha (0.10f));
        g.fillRoundedRectangle (*v.landing, 8.0f);
        g.setColour (colours::accent);
        g.drawRoundedRectangle (*v.landing, 8.0f, 2.0f);
    }
    g.setColour (colours::soft);
    g.strokePath (v.signal.createPathWithRoundedCorners (6.0f), juce::PathStrokeType (2.0f));

    juce::Path strings; // the guitar's
    for (const float bow : { -7.0f, -2.5f, 2.5f, 7.0f })
    {
        strings.startNewSubPath (v.input.x, v.input.y - 20.0f);
        strings.quadraticTo (v.input.x + bow * 2.0f, v.input.y, v.input.x, v.input.y + 20.0f);
    }
    g.strokePath (strings, juce::PathStrokeType (1.2f));
    write (g, "Input", { v.input.x - 23.0f, v.input.y + 24.0f, 46.0f, 18.0f }, font (13.0f), colours::soft, Justification::centred);
    juce::Path arrow;
    arrow.addTriangle (v.output.x - 6.0f, v.output.y - 7.0f, v.output.x - 6.0f, v.output.y + 7.0f, v.output.x + 6.0f, v.output.y);
    g.fillPath (arrow);
    write (g, "Output", { v.output.x - 24.0f, v.output.y + 24.0f, 48.0f, 18.0f }, font (13.0f), colours::soft, Justification::centred);

    g.setColour (colours::dusk);
    g.fillRect (v.shelf);
    g.setColour (v.overShelf ? colours::accent : colours::line);
    g.fillRect (v.shelf.withHeight (v.overShelf ? 2.0f : 1.0f));
}

void Style::tile (juce::Graphics& g, const TileView& v)
{
    const auto area = v.area.reduced (0.5f);
    const float corner = v.ground.pedal ? 8.0f : 3.0f;
    const auto top = paintOf (v.ground), body = top.interpolatedWith (colours::dusk, 0.62f);
    juce::Path shape;
    shape.addRoundedRectangle (area, corner);
    g.setColour (body);
    g.fillPath (shape);
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);
        g.setColour (top);
        g.fillRect (v.header);
        if (v.ground.pedal)
            drawPedalArt (g, *v.ground.pedal, v.picture, v.ground.lit ? colours::soft : colours::faint, top);
    }
    write (g, v.name, v.nameArea, font (17.0f, true), v.ground.lit ? colours::frost : colours::dim);
    write (g, v.kind, v.kindArea, font (13.0f), v.ground.lit ? colours::soft : colours::dim);
    g.setColour (v.ground.pedal ? top.brighter (v.ground.lit ? 0.55f : 0.25f) : v.ground.lit ? colours::dim : colours::faint);
    g.strokePath (shape, juce::PathStrokeType (v.ground.pedal ? 1.0f : 1.4f));
}

void Style::tileFrame (juce::Graphics& g, const TileView& v)
{
    if (! v.lifted && ! v.chosen) return;
    g.setColour (v.lifted ? colours::accent : v.keys ? colours::frost : colours::faint);
    g.drawRoundedRectangle (v.area.reduced (1.0f), v.ground.pedal ? 8.0f : 3.0f, 2.0f);
}

void Style::card (juce::Graphics& g, const CardView& v)
{
    const auto front = v.area.reduced (0.5f).withTrimmedTop (4.0f).withTrimmedRight (4.0f);
    const auto c = caseColour (v.type), body = c.interpolatedWith (colours::dusk, 0.62f);
    const auto foot = front.withTop (front.getBottom() - 39.0f);
    const auto face = [&] (juce::Rectangle<float> r, bool top)
    {
        juce::Path shape;
        shape.addRoundedRectangle (r, 5.0f);
        g.setColour (body);
        g.fillPath (shape);
        if (top)
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (shape);
            g.setColour (c);
            g.fillRect (r.withBottom (foot.getY()));
            drawPedalArt (g, v.type, r.withBottom (foot.getY()), colours::soft, c);
        }
        g.setColour (v.over && v.left > 0 ? colours::frost : c.brighter (0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    };
    if (v.left == 0)
    {
        juce::Path outline, dashes;
        outline.addRoundedRectangle (front, 5.0f);
        const float pattern[] { 3.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashes, outline, pattern, 2);
        g.setColour (colours::edge);
        g.fillPath (dashes);
    }
    if (v.left == 2) face (front.translated (4.0f, -4.0f), false);
    if (v.left > 0) face (front, true);
    write (g, text (poljin::pedalInfo (v.type).name), foot.withHeight (21.0f), font (13.0f, true), v.left > 0 ? colours::frost : colours::dim, Justification::centred);
    write (g, v.left > 0 ? juce::String (v.left) + " left" : juce::String ("In use"), foot.withTrimmedTop (19.0f), font (13.0f), v.left > 0 ? colours::soft : colours::dim, Justification::centred);
    if (v.chosen)
    {
        g.setColour (v.keys ? colours::frost : colours::faint);
        g.drawRoundedRectangle (front.reduced (0.5f), 5.0f, 2.0f);
    }
}

//==============================================================================
void Style::knob (juce::Graphics& g, const KnobView& v)
{
    const auto c = v.ring.getCentre();
    const float radius = v.ring.getWidth() * 0.5f - 3.2f; // the tip of the arc stays inside
    const float from = MathConstants<float>::pi * 1.25f, all = MathConstants<float>::pi * 1.5f;
    const juce::PathStrokeType stroke { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded };
    g.setColour (colours::well);
    g.fillEllipse (v.ring.reduced (4.0f));
    juce::Path track, lit;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, from, from + all, true);
    g.setColour (colours::edge);
    g.strokePath (track, stroke);
    lit.addCentredArc (c.x, c.y, radius, radius, 0.0f, from + all * juce::jmin (v.rest, v.part), from + all * juce::jmax (v.rest, v.part) + 0.001f, true);
    g.setColour (v.busy ? colours::accent : v.dim ? colours::faint : colours::soft);
    g.strokePath (lit, stroke);
    if (v.hasRest)
    {
        g.setColour (v.dim && ! v.busy ? colours::faint : colours::dim);
        g.drawLine ({ c.getPointOnCircumference (radius + 2.6f, from + all * v.rest), c.getPointOnCircumference (radius - 3.6f, from + all * v.rest) }, 1.6f);
    }
    const auto light = v.dim && ! v.busy ? colours::dim : colours::frost;
    g.setColour (light);
    g.fillEllipse (juce::Rectangle<float> (5.6f, 5.6f).withCentre (c.getPointOnCircumference (radius, from + all * v.part)));
    write (g, v.value, v.ring, font (juce::jlimit (13.0f, 15.0f, v.ring.getWidth() * 0.32f), true), light, Justification::centred);
    write (g, v.name, v.nameArea, font (v.nameSize), v.busy ? colours::frost : v.dim ? colours::dim : colours::soft, Justification::centred);
    if (v.keys) drawFocusRing (g, v.area, 5.0f);
}

void Style::lamp (juce::Graphics& g, const Ground&, juce::Rectangle<float> area, bool on, bool over, bool keys)
{
    const auto disc = [c = area.getCentre()] (float d) { return juce::Rectangle<float> (d, d).withCentre (c); };
    g.setColour (colours::night);
    g.fillEllipse (disc (17.0f));
    g.setColour (on ? colours::accent : over ? colours::faint : colours::line);
    g.fillEllipse (disc (10.0f));
    g.setColour (over ? colours::frost : colours::dim);
    g.drawEllipse (disc (17.0f), 1.4f);
    if (keys) drawFocusRing (g, area, 5.0f);
}

void Style::menu (juce::Graphics& g, const MenuView& v)
{
    auto area = v.area.reduced (0.5f);
    g.setColour (v.down ? colours::line : colours::well);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (v.over ? colours::dim : colours::edge);
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
    const auto colour = v.dim ? colours::dim : colours::frost;
    if (v.caption.isNotEmpty()) write (g, v.caption, v.area.withWidth (22.0f), font (13.0f, true), v.dim ? colours::dim : colours::soft, Justification::centred);
    if (v.list)
    {
        chevron (g, { area.getRight() - 9.0f, area.getCentreY() }, v.dim ? colours::faint : colours::soft);
        write (g, v.text, v.area.withTrimmedLeft (v.caption.isEmpty() ? 7.0f : 24.0f).withTrimmedRight (14.0f), font (13.0f), colour);
    }
    else
    {
        const float n = static_cast<float> (v.places), w = 9.0f, gap = 4.0f;
        auto words = v.area.withTrimmedBottom (4.0f);
        if (v.caption.isNotEmpty()) words = words.withTrimmedLeft (22.0f).withTrimmedRight (4.0f);
        float x = words.getCentreX() - (n * w + (n - 1) * gap) * 0.5f;
        for (int i = 0; i < v.places; ++i, x += w + gap)
        {
            g.setColour (i != v.place ? colours::edge : v.dim ? colours::faint : colours::frost);
            g.fillRect (x, area.getBottom() - 4.5f, w, 2.0f);
        }
        write (g, v.text, words, font (13.0f), colour, Justification::centred);
    }
    if (v.keys) drawFocusRing (g, v.area, 5.0f);
}

void Style::level (juce::Graphics& g, const LevelView& v)
{
    write (g, v.name, v.nameArea, font (13.0f), v.dim ? colours::dim : colours::soft);
    write (g, v.value, v.valueArea, font (13.0f), v.dim ? colours::dim : colours::frost, Justification::centredRight);
    g.setColour (colours::edge);
    g.fillRoundedRectangle (v.track, 2.0f);
    const float x = v.track.getX() + v.track.getWidth() * v.part;
    g.setColour (v.dim ? colours::faint : colours::soft);
    g.fillRoundedRectangle (v.track.withRight (x), 2.0f);
    g.setColour (v.over ? colours::accent : v.dim ? colours::dim : colours::frost);
    g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ x, v.track.getCentreY() }));
    if (v.keys) drawFocusRing (g, v.area, 5.0f);
}

/** Half a speaker seen from above: the middle of the cone on the left, its edge on the right, the room below. */
void Style::speaker (juce::Graphics& g, const SpeakerView& v)
{
    const auto a = v.area;
    g.setColour (colours::well);
    g.fillRoundedRectangle (a, 4.0f);
    const float front = v.travel.getY() - 13.0f, left = v.travel.getX(), right = v.travel.getRight();
    const auto main = v.dim ? colours::faint : colours::soft;
    if (v.words.isNotEmpty())
        write (g, v.words, a.withBottom (front).reduced (6.0f, 0.0f), font (13.0f), colours::soft, Justification::centred);
    else
    {
        juce::Path back, cone, cap;
        back.startNewSubPath (a.getX() + 4.0f, a.getY() + 4.0f);
        back.lineTo (a.getRight() - 4.0f, a.getY() + 4.0f);
        if (v.openBack)
        {
            const float dashes[] { 5.0f, 5.0f };
            juce::PathStrokeType (1.6f).createDashedStroke (back, juce::Path (back), dashes, 2);
            g.setColour (main);
            g.fillPath (back);
        }
        else
        {
            g.setColour (main);
            g.strokePath (back, juce::PathStrokeType (1.6f));
        }
        cone.startNewSubPath (a.getX() + 1.0f, a.getY() + 12.0f);
        cone.lineTo (left + 10.0f, a.getY() + 12.0f);
        cone.lineTo (right - 6.0f, front - 2.0f);
        cone.lineTo (a.getRight() - 1.0f, front - 2.0f);
        cap.startNewSubPath (a.getX() + 1.0f, front - 7.0f);
        cap.quadraticTo (left + 12.0f, front - 7.0f, left + 18.0f, a.getY() + 14.0f);
        g.strokePath (cone, juce::PathStrokeType (2.0f));
        g.strokePath (cap, juce::PathStrokeType (1.4f));
    }
    g.setColour (colours::edge);
    g.fillRect (a.getX() + 1.0f, front, a.getWidth() - 2.0f, 1.0f);
}

void Style::mic (juce::Graphics& g, const Ground&, juce::Rectangle<float> area, int number, bool dim, bool busy, bool keys)
{
    const auto r = area.withSizeKeepingCentre (18.0f, 18.0f);
    g.setColour (busy ? colours::accent : dim ? colours::dim : number == 1 ? colours::frost : colours::well);
    g.fillEllipse (r);
    g.setColour (busy ? colours::accent : dim ? colours::dim : colours::frost);
    g.drawEllipse (r.reduced (0.7f), 1.4f);
    write (g, juce::String (number), r, font (13.0f, true), busy || dim || number == 1 ? colours::night : colours::frost, Justification::centred);
    if (keys) drawFocusRing (g, area, 5.0f);
}

void Style::button (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& words, bool enabled, bool over, bool down, bool keys)
{
    g.setColour (down ? colours::line : colours::panel);
    g.fillRoundedRectangle (area.reduced (0.5f), 6.0f);
    g.setColour (enabled ? colours::edge : colours::line);
    g.drawRoundedRectangle (area.reduced (0.5f), 6.0f, 1.2f);
    write (g, words, area, font (13.0f, true), ! enabled ? colours::faint : over ? colours::frost : colours::soft, Justification::centred);
    if (keys) drawFocusRing (g, area, 6.0f);
}

//==============================================================================
/** To be read from two meters: the note, a strip with a needle, and words. In tune, the box in the middle fills, a check mark
    stands by the words and the needle is as wide as the box, so that nobody has to tell colors apart. */
void Style::tuner (juce::Graphics& g, const TunerView& v)
{
    g.fillAll (colours::night);
    const auto c = v.area.getCentre();
    write (g, v.silence, v.area.withHeight (28.0f).translated (0, 22.0f).reduced (140.0f, 0), font (18.0f), colours::soft, Justification::centred);

    if (v.playing)
    {
        const auto big = font (250.0f, true), small = font (80.0f, true);
        const auto octave = juce::String (v.octave);
        const float w = juce::GlyphArrangement::getStringWidth (big, v.note) + 4.0f, o = juce::GlyphArrangement::getStringWidth (small, octave) + 4.0f;
        const juce::Rectangle<float> note { c.x - w * 0.5f, 70.0f, w, 270.0f }; // the letter stays in the middle, whatever the octave
        write (g, v.note, note, big, colours::frost, Justification::centred);
        write (g, octave, { note.getRight() + 10.0f, 230.0f, o, 90.0f }, small, colours::soft);
    }
    else
        write (g, "Play one string", { c.x - 400.0f, 150.0f, 800.0f, 90.0f }, font (64.0f, true), colours::soft, Justification::centred);

    const auto strip = juce::Rectangle<float> (900.0f, 90.0f).withCentre ({ c.x, 430.0f });
    const auto at = [&] (float cents) { return strip.getCentreX() + cents / 50.0f * strip.getWidth() * 0.5f; };
    const auto box = strip.withLeft (at (-3.0f)).withRight (at (3.0f)).expanded (0, 10.0f);
    g.setColour (colours::well);
    g.fillRoundedRectangle (strip.expanded (12.0f, 0), 8.0f);
    g.setColour (colours::edge);
    g.drawRoundedRectangle (strip.expanded (12.0f, 0), 8.0f, 1.4f);
    for (int cents = -50; cents <= 50; cents += 10)
        if (cents != 0)
        {
            const float tall = cents % 50 == 0 ? 50.0f : 26.0f;
            g.fillRect (juce::Rectangle<float> (3.0f, tall).withCentre ({ at (static_cast<float> (cents)), strip.getCentreY() }));
        }
    const bool good = v.playing && v.inTune;
    if (good) { g.setColour (colours::accent); g.fillRoundedRectangle (box, 6.0f); }
    else if (v.playing)
    {
        g.setColour (colours::frost);
        g.fillRoundedRectangle (juce::Rectangle<float> (14.0f, strip.getHeight()).withCentre ({ at (v.cents), strip.getCentreY() }), 5.0f);
    }
    g.setColour (v.playing ? colours::frost : colours::faint);
    g.drawRoundedRectangle (box, 6.0f, good ? 5.0f : 3.0f);
    const auto end = [&] (const char* s, float x) { write (g, s, juce::Rectangle<float> (120.0f, 26.0f).withCentre ({ x, strip.getBottom() + 24.0f }), font (20.0f), colours::soft, Justification::centred); };
    end ("Flat", at (-46.0f));
    end ("Sharp", at (46.0f));

    if (! v.playing) return;
    const auto f = font (52.0f, true);
    const float needed = juce::GlyphArrangement::getStringWidth (f, v.words) + 4.0f, mark = good ? 70.0f : 0.0f;
    const juce::Rectangle<float> words { c.x - (needed + mark) * 0.5f + mark, 530.0f, needed, 70.0f };
    write (g, v.words, words, f, colours::frost);
    if (good)
    {
        juce::Path check;
        const float x = words.getX() - mark + 4.0f, y = words.getCentreY();
        check.startNewSubPath (x, y + 2.0f);
        check.lineTo (x + 16.0f, y + 18.0f);
        check.lineTo (x + 46.0f, y - 18.0f);
        g.setColour (colours::accent);
        g.strokePath (check, juce::PathStrokeType (9.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
}

void Style::step (juce::Graphics& g, const StepView& v)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (v.area.reduced (0.5f), 8.0f);
    g.setColour (colours::dim);
    g.drawRoundedRectangle (v.area.reduced (1.0f), 8.0f, 1.6f);
    auto in = v.area.reduced (18.0f, 12.0f);
    write (g, v.title, in.removeFromTop (26.0f), font (17.0f, true), colours::frost);
    write (g, v.words, in.removeFromTop (24.0f), font (14.0f), colours::soft);
    if (! v.progress) return;
    const auto track = in.removeFromTop (22.0f).withSizeKeepingCentre (in.getWidth(), 8.0f);
    g.setColour (colours::edge);
    g.fillRoundedRectangle (track, 4.0f);
    g.setColour (colours::accent);
    g.fillRoundedRectangle (track.withWidth (track.getWidth() * juce::jlimit (0.0f, 1.0f, *v.progress)), 4.0f);
}

} // namespace poljin::ui
