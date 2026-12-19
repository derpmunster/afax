#pragma once

#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** Frequency-response display for effects that have one (Iikuu). Bands appear as
    faceoff dots you can drag: left/right = frequency, up/down = gain, wheel = Q,
    double-click = band on/off. */
class ResponseCurve final : public juce::Component, private juce::Timer
{
public:
    ResponseCurve (Effect& effectIn, juce::AudioProcessorValueTreeState& stateIn);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override { repaint(); }

    float freqToX (float f) const;
    float xToFreq (float x) const;
    float dbToY (float db) const;
    float yToDb (float y) const;

    juce::RangedAudioParameter* bandParam (int band, const char* name) const;
    bool bandHasGain (int band) const;
    juce::Point<float> nodePosition (int band) const;
    int hitNode (juce::Point<float> p) const;

    Effect& effect;
    juce::AudioProcessorValueTreeState& state;
    juce::String prefix;
    int numBands = 0;
    int dragging = -1;
    static constexpr float rangeDb = 18.0f;
};

} // namespace afax
