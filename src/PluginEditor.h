#pragma once

#include "PluginProcessor.h"
#include "ui/Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** Phase 0 shell editor: effect selector, global controls and per-effect theme.
    Each effect's own simple/advanced view will be hosted in effectArea. */
class AfaxEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AfaxEditor (AfaxProcessor&);
    ~AfaxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 900;
    static constexpr int baseHeight = 600;

private:
    void timerCallback() override;
    void applyEffectTheme (EffectId id);

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text);

    AfaxProcessor& processor;
    Theme theme;
    EffectId shownEffect = EffectId::iikuu;
    bool shownBypassed = false;

    juce::ComboBox effectSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> effectAttachment;
    juce::TextButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::TextButton deltaButton { "Delta" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;

    Knob inKnob, mixKnob, outKnob;

    // Meter state (dB, decayed in the timer).
    float inLevelDb[2] { -100.0f, -100.0f }, outLevelDb[2] { -100.0f, -100.0f };
    juce::Rectangle<int> inMeterArea, outMeterArea;
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, const float* levelsDb);
    juce::Rectangle<int> headerArea, effectArea, footerArea;
    juce::Rectangle<float> lampArea, logoArea;
};

} // namespace afax
