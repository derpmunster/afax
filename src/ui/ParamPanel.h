#pragma once

#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** Jersey-nameplate label: team-coloured bar with bold uppercase text. */
class Nameplate final : public juce::Component
{
public:
    void setText (const juce::String& t) { text = t; repaint(); }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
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
    Simple mode: one or two rows of big puck knobs. Advanced mode: each parameter group
    as its own labelled row (or a grid when ungrouped), scrollable when needed. */
class ParamPanel final : public juce::Component
{
public:
    ParamPanel (juce::AudioProcessorValueTreeState& state, const std::vector<ParamSpec>& specs, bool advanced);
    ~ParamPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Height the content needs at the given width (for scrolling). */
    int getContentHeight (int width) const;

private:
    struct Control
    {
        ParamSpec spec;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::TextButton> toggle;
        std::unique_ptr<Nameplate> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
        juce::Component* main() const
        {
            return slider ? (juce::Component*) slider.get() : combo ? (juce::Component*) combo.get() : (juce::Component*) toggle.get();
        }
    };

    void layoutRow (std::vector<Control*>& row, juce::Rectangle<int> area, int cellW, bool big);
    std::vector<std::vector<size_t>> packGroups (int width) const;
    int groupSize (size_t groupIndex) const;

    static constexpr int cellWidth = 100, groupLabelWidth = 96, groupGap = 12;
    static constexpr int minGroupRow = 88, maxGroupRow = 124, minGridRow = 96, maxGridRow = 150;

    bool advanced;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<juce::String> groupOrder;
    std::vector<juce::Rectangle<int>> groupLabelAreas;
    std::vector<juce::String> groupLabels;
};

} // namespace afax
