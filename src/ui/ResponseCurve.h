#pragma once

#include "Theme.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace afax
{

/** Frequency-response display for effects that have one (Iikuu). Bands appear as
    faceoff dots you can drag: left/right = frequency, up/down = gain, wheel = Q,
    double-click = band on/off. */
class ResponseCurve final : public juce::Component, private juce::Timer
{
public:
    ResponseCurve (Effect& effectIn, juce::AudioProcessorValueTreeState& stateIn);
    ~ResponseCurve() override;

    /** One refresh now (for tools and tests). */
    void pollNow() { timerCallback(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, numPoints = 160;

    void timerCallback() override;
    bool updateSpectrum(); // these three are true when the picture is another one now
    bool updateBalance();
    bool updateCurve();
    bool measure (bool before, std::array<float, numPoints>& db, bool& known);
    juce::Path spectrumLine (const std::array<float, numPoints>& db) const;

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
    static constexpr float rangeDb = 18.0f, lowestDb = -90.0f; // of the curve, up and down; of the spectrum behind it
    static constexpr float inset = 12.0f; // keeps edge nodes fully visible

    // Live spectrum behind the curve (Pro-Q style), only while this component exists.
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, true };
    std::vector<float> fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    std::array<float, numPoints> spectrumDb {}, beforeDb {};
    bool haveSpectrum = false, haveBefore = false;

    TonalBalance balance;
    bool haveBalance = false;
    std::vector<float> curveDb, curveNow, handles, handlesNow; // evenly spread from edge to edge; and the dots
};

} // namespace afax
