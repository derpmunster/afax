#include "UndoHistory.h"

namespace afax
{

class UndoHistory::Action final : public juce::UndoableAction
{
public:
    Action (UndoHistory& h, juce::AudioProcessorParameter& p, float fromValue, float toValue)
        : history (h), param (p), from (fromValue), to (toValue)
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
        const juce::ScopedValueSetter<bool> guard (history.applying, true);
        setAsGesture (param, v);
    }

    UndoHistory& history;
    juce::AudioProcessorParameter& param;
    float from, to;
    bool alreadyApplied = true;
};

class UndoHistory::SoundAction final : public juce::UndoableAction
{
public:
    SoundAction (Effect& e, bool o) : effect (e), old (o) {}
    bool perform() override { effect.setOldSound (old); return true; }
    bool undo() override { effect.setOldSound (! old); return true; }

private:
    Effect& effect;
    bool old;
};

void UndoHistory::changeOldSound (UndoHistory& history, Effect& effect, bool old)
{
    if (effect.isOldSound() != old)
        history.manager.perform (new SoundAction (effect, old));
}

UndoHistory::UndoHistory (juce::AudioProcessor& p) : processor (p)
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
    const bool ok = manager.undo();
    return ok;
}

bool UndoHistory::redo()
{
    const bool ok = manager.redo();
    return ok;
}

void UndoHistory::parameterGestureChanged (int index, bool starting)
{
    if (applying)
        return;
    // Gestures come from our own editor on the message thread; ignore anything else.
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm == nullptr || ! mm->isThisTheMessageThread())
        return;

    auto* param = processor.getParameters()[index];
    if (param == nullptr)
        return;

    if (starting)
    {
        gestureStart[index] = param->getValue();
        if (groupDepth == 0)
            manager.beginNewTransaction (param->getName (64));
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

    manager.perform (new Action (*this, *param, from, to));
}

UndoHistory::ScopedGroup::ScopedGroup (UndoHistory& h, const juce::String& name) : history (h)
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
