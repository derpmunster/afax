#include "NoteDial.h"
#include "Instrument.h"
#include "Type.h"

namespace afax
{

NoteDial::NoteDial (const Viritys& v, ParamPanel::Picked p) : effect (v), picked (std::move (p))
{
    setAccessible (false); // Advanced has a switch for each note
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

NoteDial::Place NoteDial::Place::in (juce::Rectangle<float> picture) noexcept
{
    const float s = picture.getHeight() / 164.0f;
    return { { picture.getCentreX(), picture.getY() + 64.0f * s }, 49.0f * s, s };
}

juce::Point<float> NoteDial::Place::ofNote (int note) const noexcept
{
    return instrument::onCircle (centre, juce::MathConstants<float>::twoPi * (float) note / 12.0f, radius - 15.0f * unit);
}

int NoteDial::Place::noteAt (juce::Point<float> p) const noexcept
{
    const float away = p.getDistanceFrom (centre);
    if (away > radius + 5.5f * unit || away < 0.45f * radius)
        return -1;
    return (juce::roundToInt (12.0f * std::atan2 (p.x - centre.x, centre.y - p.y) / juce::MathConstants<float>::twoPi) + 12) % 12;
}

bool NoteDial::hitTest (int x, int y)
{
    return Place::in (getLocalBounds().toFloat()).noteAt ({ (float) x, (float) y }) >= 0;
}

void NoteDial::paint (juce::Graphics& g)
{
    if (pointed < 0)
        return;
    const auto where = juce::Rectangle<float> (24.0f, 17.0f).withCentre (Place::in (getLocalBounds().toFloat()).ofNote (pointed));
    const juce::Colour ink (0xff1d1410);
    g.setColour (ink.withAlpha (0.55f));
    g.drawRoundedRectangle (where, 3.0f, 1.2f);
    if (! isAllowed (pointed)) // the dial leaves the name out
    {
        g.setFont (type::regular (type::small));
        g.drawText (Viritys::keyNames()[pointed], where, juce::Justification::centred);
    }
}

void NoteDial::mouseUp (const juce::MouseEvent& e)
{
    const int note = noteUnder (e);
    if (note < 0 || ! e.mouseWasClicked() || e.mods.isPopupMenu())
        return;
    picked (effect.getControlId (Viritys::firstNote + note), isAllowed (note) ? 0 : 1);
    pointed = -1;
    pointAt (note);
}

void NoteDial::pointAt (int note)
{
    if (note == pointed)
        return;
    pointed = note;
    if (note >= 0)
        setTooltip (Viritys::keyNames()[note] + (isAllowed (note) ? " is allowed. Click to leave it out." : " is left out. Click to allow it."));
    repaint();
}

} // namespace afax
