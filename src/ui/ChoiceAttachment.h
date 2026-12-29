#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** Connects a menu to a choice parameter by index. JUCE's own attachment spreads the entries
    evenly between 0 and 1, which isn't where a GrownChoice keeps them. `picked` hears first what
    somebody picks, and returns true if it has set the parameter itself. */
class ChoiceAttachment final : private juce::ComboBox::Listener
{
public:
    ChoiceAttachment (juce::RangedAudioParameter& p, juce::ComboBox& b, juce::UndoManager* undo, std::function<bool (int)> whenPicked = {})
        : box (b), picked (std::move (whenPicked)), attachment (p, [this] (float index) { show (juce::roundToInt (index)); }, undo)
    {
        attachment.sendInitialUpdate();
        box.addListener (this);
    }
    ~ChoiceAttachment() override { box.removeListener (this); }

    /** Shows the parameter again after the menu was changed without it. */
    void refresh() { attachment.sendInitialUpdate(); }

private:
    void show (int index)
    {
        const juce::ScopedValueSetter<bool> guard (showing, true);
        box.setSelectedItemIndex (index, juce::sendNotificationSync);
    }
    void comboBoxChanged (juce::ComboBox*) override
    {
        if (! showing && box.getSelectedItemIndex() >= 0 && ! (picked != nullptr && picked (box.getSelectedItemIndex())))
            attachment.setValueAsCompleteGesture ((float) box.getSelectedItemIndex());
    }

    juce::ComboBox& box;
    std::function<bool (int)> picked;
    bool showing = false;
    juce::ParameterAttachment attachment;
};

} // namespace afax
