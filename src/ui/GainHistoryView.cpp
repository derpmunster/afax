#include "GainHistoryView.h"

namespace afax
{

GainHistoryView::GainHistoryView (Effect& e, juce::RangedAudioParameter& t) : effect (e), threshold (t)
{
    setTooltip ("The last five seconds. From the bottom: the level the compressor hears. From the top: how far it turns the sound down. Drag the line to set the Threshold.");
    startTimerHz (30);
    timerCallback();
}

GainHistoryView::~GainHistoryView() { stopTimer(); }

void GainHistoryView::timerCallback()
{
    const auto count = effect.readGainHistory (moments.data(), numMoments);
    const float t = thresholdDb();
    if (count == lastCount && juce::approximatelyEqual (t, lastThreshold))
        return;
    lastCount = count;
    lastThreshold = t;
    repaint();
}

float GainHistoryView::levelToY (float db) const { return (float) getHeight() * juce::jlimit (0.0f, 1.0f, db / lowestDb); }
float GainHistoryView::thresholdDb() const { return threshold.convertFrom0to1 (threshold.getValue()); }
bool GainHistoryView::nearThreshold (juce::Point<float> p) const { return std::abs (p.y - levelToY (thresholdDb())) < 9.0f; }

void GainHistoryView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto text = findColour (juce::Label::textColourId);
    const float w = bounds.getWidth(), h = bounds.getHeight();

    juce::Path outline;
    outline.addRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (outline);
    const juce::Graphics::ScopedSaveState clipped (g);
    g.reduceClipRegion (outline);

    g.setFont (juce::FontOptions (10.0f));
    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f })
    {
        g.setColour (text.withAlpha (0.08f));
        g.drawHorizontalLine (juce::roundToInt (levelToY (db)), 0.0f, w);
        g.setColour (text.withAlpha (0.4f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (4.0f, levelToY (db) - 12.0f, 30.0f, 12.0f), juce::Justification::left);
    }

    // One point per pixel column: the loudest level and the deepest reduction in it.
    const int columns = juce::jmax (2, juce::jmin (numMoments, getWidth() / 2));
    juce::Path level, reduction;
    level.startNewSubPath (0.0f, h);
    reduction.startNewSubPath (0.0f, 0.0f);
    for (int c = 0; c < columns; ++c)
    {
        const int from = c * numMoments / columns, to = juce::jmax (from + 1, (c + 1) * numMoments / columns);
        float loud = -100.0f, deep = 0.0f;
        for (int k = from; k < to; ++k)
        {
            loud = juce::jmax (loud, moments[(size_t) k].levelDb);
            deep = juce::jmax (deep, moments[(size_t) k].reductionDb);
        }
        const float x = w * (float) c / (float) (columns - 1);
        level.lineTo (x, levelToY (loud));
        reduction.lineTo (x, h * juce::jmin (1.0f, deep / deepestDb));
    }
    level.lineTo (w, h);
    level.closeSubPath();
    reduction.lineTo (w, 0.0f);
    reduction.closeSubPath();
    g.setColour (text.withAlpha (0.22f));
    g.fillPath (level);
    const juce::Colour red (0xffd6202a);
    g.setColour (red.withAlpha (0.45f));
    g.fillPath (reduction);
    g.setColour (red.brighter (0.5f));
    g.strokePath (reduction, juce::PathStrokeType (1.4f));

    // Threshold.
    const float t = thresholdDb(), y = juce::jlimit (1.0f, h - 1.0f, levelToY (t));
    const auto gold = juce::Colour (0xffe0b84a);
    g.setColour (gold.withAlpha (dragging || hovering ? 1.0f : 0.75f));
    g.fillRect (0.0f, y - (dragging || hovering ? 1.25f : 0.75f), w, dragging || hovering ? 2.5f : 1.5f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    const auto label = juce::Rectangle<float> (w - 150.0f, y > 18.0f ? y - 16.0f : y + 3.0f, 144.0f, 13.0f);
    g.drawText ("Threshold " + threshold.getCurrentValueAsText(), label, juce::Justification::right);
}

void GainHistoryView::mouseMove (const juce::MouseEvent& e)
{
    const bool near = nearThreshold (e.position);
    if (near != hovering)
    {
        hovering = near;
        setMouseCursor (near ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void GainHistoryView::mouseExit (const juce::MouseEvent&)
{
    if (hovering)
    {
        hovering = false;
        repaint();
    }
}

void GainHistoryView::mouseDown (const juce::MouseEvent& e)
{
    if (! nearThreshold (e.position) || e.mods.isPopupMenu())
        return;
    dragging = true;
    threshold.beginChangeGesture();
}

void GainHistoryView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        threshold.setValueNotifyingHost (threshold.convertTo0to1 (juce::jlimit (lowestDb, 0.0f, lowestDb * e.position.y / (float) getHeight())));
}

void GainHistoryView::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        threshold.endChangeGesture();
    dragging = false;
}

} // namespace afax
