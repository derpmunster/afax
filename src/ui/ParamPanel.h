#pragma once

#include "ChoiceAttachment.h"
#include "Theme.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** "Chorus Level" as "Chorus level"; short forms such as LFO and Q keep their capitals. */
juce::String sentenceCase (const juce::String&);

/** The name above a control. */
class ControlLabel final : public juce::Component
{
public:
    ControlLabel() { setInterceptsMouseClicks (false, false); }
    void setText (const juce::String& t) { text = t; repaint(); }
    const juce::String& getText() const noexcept { return text; }
    void setJustification (juce::Justification j) { justification = j; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
    juce::Justification justification { juce::Justification::centred };
};

/** Names the parameter a control belongs to, so the editor can open the host's menu for it. */
inline const juce::Identifier paramIdProperty { "paramId" };

/** Toggle for a parameter. Right-clicks are left for the host's parameter menu. */
struct ParamButton final : public juce::TextButton
{
    using juce::TextButton::TextButton;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseUp (e); }
};

/** Builds the controls for one effect from its ParamSpec list and lays them out.
    In every row the names share one line, the middles of the controls another and the values a
    third, whatever kind of control it is. Simple: one row (two when there are more than eight),
    with the effect's main control larger. Advanced: each parameter group as its own named row
    (or a grid when ungrouped), scrollable when needed. */
class ParamPanel final : public juce::Component
{
public:
    /** `picked` hears first what somebody picks in a menu or with a switch, see Effect::pick. */
    using Picked = std::function<bool (const juce::String& controlId, int value)>;
    ParamPanel (juce::AudioProcessorValueTreeState& state, const Effect&, bool advanced, const juce::String& mainControl, Picked picked);
    ~ParamPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Shows on each knob where Amount and Motion hold it right now, or the position it stands for. A control that is
        out of use makes room for the others in Simple, and is faint in Advanced, where everything keeps its place. */
    void showMovement (const Effect&);
    /** Shows what isn't simply a parameter, see Effect::getShown. */
    void showOthers (const Effect&);

    /** Height the content needs at the given width (for scrolling). */
    int getContentHeight (int width) const;
    static constexpr int minGroupRow = 92;

private:
    struct Control
    {
        ParamSpec spec;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::TextButton> toggle;
        std::unique_ptr<ControlLabel> label;
        bool isMain = false;
        int span = 1; // columns in Advanced
        float menuWidth = 0.0f; // what a menu needs for its longest entry
        int number = -1;        // in the effect
        bool used = true;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<ChoiceAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
        juce::Component* main() const
        {
            return slider ? (juce::Component*) slider.get() : combo ? (juce::Component*) combo.get() : (juce::Component*) toggle.get();
        }
    };

    static void layoutRow (const std::vector<Control*>& row, juce::Rectangle<int> area, const std::vector<float>& widths, float knob, float mainKnob);
    static std::vector<float> spanWidths (const std::vector<Control*>& row, float column);
    std::vector<std::vector<size_t>> packGroups (int width) const;
    int groupSize (size_t groupIndex) const; // in columns
    std::vector<std::vector<Control*>> gridRows (int columns) const;

    static constexpr int cellWidth = 98, groupLabelWidth = 92, groupGap = 12, labelHeight = 18, rowPadding = 5;
    static constexpr int menuMargin = 3, maxGroupRow = 124, minGridRow = 100, maxGridRow = 150;

    bool advanced;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<juce::String> groupOrder;
    std::vector<juce::Rectangle<int>> groupLabelAreas;
    std::vector<juce::String> groupLabels;
};

} // namespace afax
