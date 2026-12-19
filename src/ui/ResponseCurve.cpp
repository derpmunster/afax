#include "ResponseCurve.h"

namespace afax
{

ResponseCurve::ResponseCurve (Effect& effectIn, juce::AudioProcessorValueTreeState& stateIn)
    : effect (effectIn), state (stateIn)
{
    const auto& info = effect.getInfo();
    prefix = juce::String (info.key.data(), info.key.size()) + ".b";
    while (state.getParameter (prefix + juce::String (numBands + 1) + "freq") != nullptr)
        ++numBands;
    startTimerHz (30);
}

float ResponseCurve::freqToX (float f) const
{
    return (float) getWidth() * std::log (f / 20.0f) / std::log (20000.0f / 20.0f);
}
float ResponseCurve::xToFreq (float x) const
{
    return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, x / (float) getWidth()));
}
float ResponseCurve::dbToY (float db) const
{
    return (float) getHeight() * 0.5f * (1.0f - db / rangeDb);
}
float ResponseCurve::yToDb (float y) const
{
    return rangeDb * (1.0f - 2.0f * y / (float) getHeight());
}

juce::RangedAudioParameter* ResponseCurve::bandParam (int band, const char* name) const
{
    return state.getParameter (prefix + juce::String (band + 1) + name);
}

bool ResponseCurve::bandHasGain (int band) const
{
    if (auto* t = bandParam (band, "type"))
    {
        const int type = juce::roundToInt (t->convertFrom0to1 (t->getValue()));
        return type <= 2; // bell, low shelf, high shelf
    }
    return false;
}

juce::Point<float> ResponseCurve::nodePosition (int band) const
{
    auto* f = bandParam (band, "freq");
    auto* g = bandParam (band, "gain");
    const float freq = f->convertFrom0to1 (f->getValue());
    const float gain = bandHasGain (band) ? g->convertFrom0to1 (g->getValue()) : 0.0f;
    return { freqToX (juce::jlimit (20.0f, 20000.0f, freq)), dbToY (gain) };
}

int ResponseCurve::hitNode (juce::Point<float> p) const
{
    for (int b = numBands - 1; b >= 0; --b)
        if (nodePosition (b).getDistanceFrom (p) < 12.0f)
            return b;
    return -1;
}

void ResponseCurve::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto text = findColour (juce::Label::textColourId);
    const auto primary = findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (bounds, 8.0f);

    // Grid: decades and ±6/12 dB.
    g.setColour (text.withAlpha (0.08f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        g.drawVerticalLine (juce::roundToInt (freqToX (f)), 0.0f, bounds.getHeight());
    for (float db : { -12.0f, -6.0f, 6.0f, 12.0f })
        g.drawHorizontalLine (juce::roundToInt (dbToY (db)), 0.0f, bounds.getWidth());
    // 0 dB drawn like the centre red line.
    g.setColour (juce::Colour (0xffd6202a).withAlpha (0.35f));
    g.fillRect (0.0f, dbToY (0.0f) - 1.0f, bounds.getWidth(), 2.0f);

    g.setColour (text.withAlpha (0.45f));
    g.setFont (juce::FontOptions (10.0f));
    for (auto [f, s] : { std::pair { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } })
        g.drawText (s, juce::Rectangle<float> (freqToX (f) + 3.0f, bounds.getBottom() - 14.0f, 30.0f, 12.0f), juce::Justification::left);

    juce::Path curve;
    const int steps = juce::jmax (64, getWidth() / 3);
    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / (float) steps * bounds.getWidth();
        const float y = juce::jlimit (-4.0f, bounds.getHeight() + 4.0f, dbToY (effect.getResponseDb (xToFreq (x))));
        if (i == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }
    juce::Path fill (curve);
    fill.lineTo (bounds.getWidth(), dbToY (0.0f));
    fill.lineTo (0.0f, dbToY (0.0f));
    fill.closeSubPath();
    g.setColour (primary.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (primary.brighter (0.3f));
    g.strokePath (curve, juce::PathStrokeType (2.2f));

    // Band nodes as faceoff dots.
    for (int b = 0; b < numBands; ++b)
    {
        auto* on = bandParam (b, "on");
        const bool enabled = on == nullptr || on->getValue() > 0.5f;
        const auto pos = nodePosition (b);
        auto dot = juce::Rectangle<float> (18.0f, 18.0f).withCentre (pos);
        g.setColour (enabled ? juce::Colour (0xffd6202a) : juce::Colours::grey.withAlpha (0.5f));
        g.fillEllipse (dot);
        g.setColour (juce::Colours::white.withAlpha (dragging == b ? 1.0f : 0.8f));
        g.drawEllipse (dot, 1.5f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (b + 1), dot, juce::Justification::centred);
    }

    g.setColour (text.withAlpha (0.35f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Drag a dot: frequency/gain  |  Wheel: Q  |  Double-click: on/off",
                bounds.reduced (8.0f, 4.0f).removeFromTop (14.0f), juce::Justification::right);
}

void ResponseCurve::mouseDown (const juce::MouseEvent& e)
{
    dragging = hitNode (e.position);
    if (dragging >= 0)
    {
        bandParam (dragging, "freq")->beginChangeGesture();
        if (bandHasGain (dragging))
            bandParam (dragging, "gain")->beginChangeGesture();
    }
}

void ResponseCurve::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    auto* f = bandParam (dragging, "freq");
    f->setValueNotifyingHost (f->convertTo0to1 (xToFreq (e.position.x)));
    if (bandHasGain (dragging))
    {
        auto* gp = bandParam (dragging, "gain");
        gp->setValueNotifyingHost (gp->convertTo0to1 (juce::jlimit (-24.0f, 24.0f, yToDb (e.position.y))));
    }
}

void ResponseCurve::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        bandParam (dragging, "freq")->endChangeGesture();
        if (bandHasGain (dragging))
            bandParam (dragging, "gain")->endChangeGesture();
    }
    dragging = -1;
}

void ResponseCurve::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = hitNode (e.position);
    if (b < 0)
        return;
    if (auto* on = bandParam (b, "on"))
    {
        on->beginChangeGesture();
        on->setValueNotifyingHost (on->getValue() > 0.5f ? 0.0f : 1.0f);
        on->endChangeGesture();
    }
}

void ResponseCurve::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = hitNode (e.position);
    if (b < 0)
        return;
    if (auto* q = bandParam (b, "q"))
    {
        const float cur = q->convertFrom0to1 (q->getValue());
        q->beginChangeGesture();
        q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (0.1f, 18.0f, cur * std::pow (1.25f, w.deltaY * 4.0f))));
        q->endChangeGesture();
    }
}

} // namespace afax
