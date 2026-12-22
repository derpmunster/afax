#pragma once

#include "UndoHistory.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** Line changes: four snapshots of the current settings for quick A/B/C/D comparison.

    Edits always go to the active line. Picking another line stores the active one and
    recalls the new one; an empty line starts as a copy of the current settings.
    A line holds the effect choice, that effect's parameters, Input, Mix, Output and Focus.
    Bypass, Delta and Level Match are monitoring switches and are left alone.
    Message thread only; saved with the session. */
class Lines
{
public:
    static constexpr int numLines = 4;

    Lines (juce::AudioProcessorValueTreeState&, UndoHistory&, std::vector<std::unique_ptr<Effect>>&);

    int getActive() const;
    bool isStored (int line) const;
    void select (int line);
    void copyActiveTo (int line);

    /** Safe to call from any thread (hosts save and load state off the message thread). */
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    struct Value
    {
        juce::String id;
        float normalised;
    };
    using Snapshot = std::vector<Value>;

    Snapshot capture() const;
    void recall (const Snapshot&, const juce::String& undoName);

    juce::AudioProcessorValueTreeState& state;
    UndoHistory& undo;
    std::vector<std::unique_ptr<Effect>>& effects;
    juce::CriticalSection lock;
    std::array<Snapshot, numLines> lines;
    int active = 0;
};

} // namespace afax
