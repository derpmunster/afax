#pragma once

#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include <unordered_map>

namespace afax
{

/** Undo/redo for parameter edits made in the editor.

    Records one step per completed edit gesture (a knob drag, a menu pick, a button
    click), so host automation never fills the history. Preset loads and line changes
    are grouped into a single step with ScopedGroup. Message thread only. */
class UndoHistory final : private juce::AudioProcessorParameter::Listener
{
public:
    explicit UndoHistory (juce::AudioProcessor&);
    ~UndoHistory() override;

    bool undo();
    bool redo();
    bool canUndo() const { return manager.canUndo(); }
    bool canRedo() const { return manager.canRedo(); }
    juce::String getUndoDescription() const { return manager.getUndoDescription(); }
    juce::String getRedoDescription() const { return manager.getRedoDescription(); }
    void clear() { manager.clearUndoHistory(); }

    /** Every parameter edit until this goes out of scope becomes one undo step. */
    class ScopedGroup
    {
    public:
        ScopedGroup (UndoHistory&, const juce::String& name);
        ~ScopedGroup();

    private:
        UndoHistory& history;
        JUCE_DECLARE_NON_COPYABLE (ScopedGroup)
    };

    /** Switches an effect between its old and its new sound (Effect::setOldSound), as part of the
        step that is being recorded. */
    static void changeOldSound (UndoHistory&, Effect&, bool old);

    /** Sets a parameter as one complete edit gesture, so the history records it. */
    static void setAsGesture (juce::AudioProcessorParameter&, float normalisedValue);

private:
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override;

    class Action;
    class SoundAction;

    juce::AudioProcessor& processor;
    juce::UndoManager manager { 30000, 50 };
    std::unordered_map<int, float> gestureStart;
    int groupDepth = 0;
    juce::String groupName;
    bool applying = false;
};

} // namespace afax
