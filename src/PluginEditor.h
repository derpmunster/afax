#pragma once

#include "PluginProcessor.h"
#include "ui/ParamPanel.h"
#include "ui/ResponseCurve.h"
#include "ui/Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** The whole UI, laid out at the 900x600 base size. AfaxEditor scales it as a unit,
    so every control, font and drawing stays in proportion at any window size. */
class EditorView final : public juce::Component, private juce::Timer
{
public:
    EditorView (AfaxProcessor&, Theme&);
    ~EditorView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 900;
    static constexpr int baseHeight = 600;

    /** Saved with the session so the editor reopens in the same mode. */
    static constexpr const char* advancedProperty = "uiAdvanced";

private:
    void timerCallback() override;
    void applyEffect (EffectId id);
    void rebuildControls();
    void layoutBody();
    void setAdvanced (bool);
    bool isBypassed() const;
    bool updateStatus(); // true when the scoreboard text or lamp changed
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, const float* levelsDb, const juce::String& label);
    void drawGainReduction (juce::Graphics&, juce::Rectangle<int>);

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        Nameplate label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text, const juce::String& tip);

    AfaxProcessor& processor;
    Theme& theme;
    EffectId shownEffect = EffectId::iikuu;
    bool shownBypassed = false;
    bool advanced = false;
    juce::String shownStatus;

    juce::ComboBox effectSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> effectAttachment;
    juce::TextButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::TextButton deltaButton { "Delta" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;
    juce::TextButton simpleButton { "Simple" }, advancedButton { "Advanced" };

    Knob inKnob, mixKnob, outKnob;

    std::unique_ptr<ResponseCurve> curve;
    std::unique_ptr<ParamPanel> panel;
    juce::Viewport viewport;

    float inLevelDb[2] { -100.0f, -100.0f }, outLevelDb[2] { -100.0f, -100.0f };
    float grShownDb = 0.0f;
    bool showGr = false;

    juce::Rectangle<int> headerArea, titleArea, bodyArea, iceArea, footerArea;
    juce::Rectangle<int> inMeterArea, outMeterArea, grArea, jumboArea, statusArea;
    juce::Rectangle<float> lampArea, logoArea;

    juce::TooltipWindow tooltips { this, 600 };
};

class AfaxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AfaxEditor (AfaxProcessor&);
    ~AfaxEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int baseWidth = EditorView::baseWidth;
    static constexpr int baseHeight = EditorView::baseHeight;

private:
    Theme theme;
    std::unique_ptr<EditorView> view;
};

} // namespace afax
