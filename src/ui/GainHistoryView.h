#pragma once

#include "Theme.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** The last seconds of a compressor: the level it hears rising from the bottom, the gain
    reduction hanging from the top, and the threshold as a line you can drag. A gate shows its level in
    colour while it is open. */
class GainHistoryView final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    GainHistoryView (Effect&, juce::RangedAudioParameter& threshold);
    ~GainHistoryView() override;

    /** One refresh now (for tools and tests). */
    void pollNow() { timerCallback(); }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    static constexpr int seconds = 5, numMoments = seconds * Effect::gainMomentsPerSecond;
    static constexpr float deepestDb = 24.0f;

    void timerCallback() override;
    void paintGuests (juce::Graphics&, int columns, juce::Colour outside, juce::Colour inside) const;
    float levelToY (float db) const;
    float thresholdDb() const;
    bool nearThreshold (juce::Point<float>) const;

    Effect& effect;
    juce::RangedAudioParameter& threshold;
    std::array<GainMoment, (size_t) numMoments> moments {}, shown {};
    unsigned lastCount = 0;
    float lastThreshold = 1.0f, lowestDb = -60.0f; // the lowest that Threshold can be
    bool dragging = false, hovering = false;
};

} // namespace afax
