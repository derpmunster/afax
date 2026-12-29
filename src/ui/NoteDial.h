#pragma once

#include "ParamPanel.h"
#include "effects/Viritys.h"

namespace afax
{

/** The twelve notes on Viritys's speedometer: a click on one of them allows it, or leaves it out. The faceplate draws the
    dial itself; this lies on top of it and shows which note the mouse is on. */
class NoteDial final : public juce::Component, public juce::SettableTooltipClient
{
public:
    NoteDial (const Viritys&, ParamPanel::Picked);

    /** Where the dial is in the picture of the handlebar, and how large. */
    struct Place
    {
        juce::Point<float> centre;
        float radius = 0.0f, unit = 0.0f; // `unit`: a pixel at the usual size
        static Place in (juce::Rectangle<float> picture) noexcept;
        /** The middle of a note's name; 0 is C. */
        juce::Point<float> ofNote (int note) const noexcept;
        /** The note at a point, or -1. */
        int noteAt (juce::Point<float>) const noexcept;
    };

    bool hitTest (int x, int y) override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { pointAt (noteUnder (e)); }
    void mouseExit (const juce::MouseEvent&) override { pointAt (-1); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    int noteUnder (const juce::MouseEvent& e) const { return Place::in (getLocalBounds().toFloat()).noteAt (e.position); }
    void pointAt (int note);
    bool isAllowed (int note) const { return dsp::NoteChooser::isAllowed (note, effect.getAllowedNotes()); }

    const Viritys& effect;
    ParamPanel::Picked picked;
    int pointed = -1;
};

} // namespace afax
