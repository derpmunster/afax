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
    /** With `shared`, the steps go into that history: every effect in a chain uses the main one's. */
    explicit UndoHistory (juce::AudioProcessor&, UndoHistory* shared = nullptr);
    ~UndoHistory() override;

    bool undo();
    bool redo();
    bool canUndo() const { return root.manager.canUndo(); }
    bool canRedo() const { return root.manager.canRedo(); }
    juce::String getUndoDescription() const { return root.manager.getUndoDescription(); }
    juce::String getRedoDescription() const { return root.manager.getRedoDescription(); }
    void clear() { root.manager.clearUndoHistory(); }

    /** Adds a step of another kind to the one being recorded. */
    void perform (juce::UndoableAction* action) { root.manager.perform (action); }

    /** Steps hold on to this for as long as they can be undone, so that the parameters of an
        effect that was taken out of the chain are still there when it comes back. */
    void setOwner (std::weak_ptr<void> o) { owner = std::move (o); }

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

    /** Edits until this goes out of scope are not recorded. */
    class ScopedMute
    {
    public:
        explicit ScopedMute (UndoHistory& h) : guard (h.root.applying, true) {}

    private:
        juce::ScopedValueSetter<bool> guard;
        JUCE_DECLARE_NON_COPYABLE (ScopedMute)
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
    UndoHistory& root; // where the steps are kept: this one, or the main effect's
    std::weak_ptr<void> owner;
    juce::UndoManager manager { 30000, 50 };
    std::unordered_map<int, float> gestureStart;
    int groupDepth = 0;
    juce::String groupName;
    bool applying = false;
};

} // namespace afax
