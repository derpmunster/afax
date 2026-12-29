#pragma once

#include "Instrument.h"

namespace afax
{

/** One effect's faceplate: its material, and an instrument taken from its theme. Layout, type and
    controls are the same for all of them (see Theme and EditorView). */
struct Look
{
    struct Areas
    {
        juce::Rectangle<float> window, header, body, footer;
        juce::Rectangle<float> object, graph; // the instrument's two parts; empty in Advanced
    };

    const char* idleStatus;   // shown when the effect has no status of its own
    const char* bypassStatus; // shown when bypassed

    /** The plate and whatever on it never moves. Drawn once into an image and reused. */
    void (*drawPlate) (juce::Graphics&, const Areas&, const Inks&);

    /** The moving parts of the instrument, or nullptr when the effect's own curve is the instrument. */
    void (*drawInstrument) (juce::Graphics&, const Areas&, const Inks&, const Reading&) = nullptr;

    bool drawsGraph = true;      // false: a component (the level history) sits in the graph's place
    bool showsReduction = false; // the instrument shows the gain reduction, so Simple needs no bar for it
};

const Look& getLook (EffectId);

/** The control that matters most, drawn larger in Simple (empty: all equal). */
juce::String mainControlOf (EffectId);

/** The parts of a plate that every look has: the plate, the header band, the two dividing lines
    and the field behind the graph. */
void drawPlainPlate (juce::Graphics&, const Look::Areas&, const Inks&);

// One file each in ui/faceplates.
extern const Look blizzardLook, bookLook, bootLook, cupLook, denimLook, doorLook, examLook, forestLook, garageLook, ledgerLook, lighthouseLook, mopedLook, officeLook, pavilionLook, quietLook, rayGunLook,
                  recyclingLook, saunaLook, siteLook, sonarLook, stoveLook, tankLook, toyLook, wellLook;

} // namespace afax
