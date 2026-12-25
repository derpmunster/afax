#include "UndoHistory.h"
#include "Stack.h"

namespace afax
{

class UndoHistory::Action final : public juce::UndoableAction
{
public:
    Action (UndoHistory& h, juce::AudioProcessorParameter& p, float fromValue, float toValue)
        : history (h), owner (h.owner.lock()), param (p), from (fromValue), to (toValue)
    {
    }

    bool perform() override
    {
        if (alreadyApplied) // the user's own edit already set the value
        {
            alreadyApplied = false;
            return true;
        }
        apply (to);
        return true;
    }

    bool undo() override
    {
        apply (from);
        return true;
    }

private:
    void apply (float v)
    {
        const juce::ScopedValueSetter<bool> guard (history.root.applying, true);
        setAsGesture (param, v);
    }

    UndoHistory& history;
    std::shared_ptr<void> owner; // keeps the parameter alive
    juce::AudioProcessorParameter& param;
    float from, to;
    bool alreadyApplied = true;
};

class UndoHistory::SoundAction final : public juce::UndoableAction
{
public:
    SoundAction (std::shared_ptr<void> keep, Effect& e, Effect::Sound s) : owner (std::move (keep)), effect (e), before (e.getSound()), after (s) {}
    bool perform() override { effect.setSound (after); return true; }
    bool undo() override { effect.setSound (before); return true; }

private:
    std::shared_ptr<void> owner;
    Effect& effect;
    const Effect::Sound before, after;
};

void UndoHistory::changeSound (UndoHistory& history, Effect& effect, Effect::Sound sound)
{
    auto change = std::make_unique<SoundAction> (history.owner.lock(), effect, sound);
    const auto before = effect.getSound();
    effect.setSound (sound); // it says for itself whether that makes a difference
    if (effect.getSound() != before)
        history.perform (change.release());
}

UndoHistory::UndoHistory (juce::AudioProcessor& p, UndoHistory* shared) : processor (p), root (shared != nullptr ? shared->root : *this)
{
    for (auto* param : processor.getParameters())
        param->addListener (this);
}

UndoHistory::~UndoHistory()
{
    for (auto* param : processor.getParameters())
        param->removeListener (this);
}

void UndoHistory::setAsGesture (juce::AudioProcessorParameter& param, float v)
{
    param.beginChangeGesture();
    param.setValueNotifyingHost (v);
    param.endChangeGesture();
}

bool UndoHistory::undo()
{
    return root.manager.undo();
}

bool UndoHistory::redo()
{
    return root.manager.redo();
}

void UndoHistory::parameterGestureChanged (int index, bool starting)
{
    if (root.applying)
        return;
    // Gestures come from our own editor on the message thread; ignore anything else.
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm == nullptr || ! mm->isThisTheMessageThread())
        return;

    auto* param = processor.getParameters()[index];
    if (param == nullptr)
        return;
    if (dynamic_cast<StackControl*> (param) != nullptr)
        return; // it only passes on what it moves, and that is recorded there

    if (starting)
    {
        gestureStart[index] = param->getValue();
        if (root.groupDepth == 0)
            root.manager.beginNewTransaction (param->getName (64));
        return;
    }

    const auto it = gestureStart.find (index);
    if (it == gestureStart.end())
        return;
    const float from = it->second;
    gestureStart.erase (it);
    const float to = param->getValue();
    if (std::abs (to - from) < 1.0e-6f)
        return;

    perform (new Action (*this, *param, from, to));
}

UndoHistory::ScopedGroup::ScopedGroup (UndoHistory& h, const juce::String& name) : history (h.root)
{
    if (history.groupDepth++ == 0)
        history.manager.beginNewTransaction (name);
}

UndoHistory::ScopedGroup::~ScopedGroup()
{
    --history.groupDepth;
    if (history.groupDepth == 0)
        history.manager.beginNewTransaction();
}

} // namespace afax
