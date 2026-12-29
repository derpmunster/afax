#include "GainHistoryView.h"

namespace afax
{

GainHistoryView::GainHistoryView (Effect& e, juce::RangedAudioParameter& t) : effect (e), threshold (t)
{
    lowestDb = threshold.getNormalisableRange().start;
    setTooltip (effect.isGate() ? "The last five seconds of what the gate hears, in color while the door is open. Drag the line to set the Threshold."
                                : "The last five seconds. From the bottom: the level the compressor hears. From the top: how far it turns the sound down. Drag the line to set the Threshold.");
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
    // After five seconds of silence every moment looks like the one before it.
    const bool same = juce::approximatelyEqual (t, lastThreshold) && std::equal (moments.begin(), moments.end(), shown.begin(), [this] (const GainMoment& a, const GainMoment& b)
    {
        return juce::exactlyEqual (juce::jmax (lowestDb, a.levelDb), juce::jmax (lowestDb, b.levelDb)) && juce::exactlyEqual (a.reductionDb, b.reductionDb);
    });
    lastThreshold = t;
    if (same)
        return;
    shown = moments;
    repaint();
}

float GainHistoryView::levelToY (float db) const { return (float) getHeight() * juce::jlimit (0.0f, 1.0f, db / lowestDb); }
float GainHistoryView::thresholdDb() const { return threshold.convertFrom0to1 (threshold.getValue()); }
bool GainHistoryView::nearThreshold (juce::Point<float> p) const { return std::abs (p.y - levelToY (thresholdDb())) < 9.0f; }

void GainHistoryView::paint (juce::Graphics& g)
{
    const auto ink = findColour (Theme::inkId), line = findColour (Theme::lineId),
               signal = findColour (Theme::signalId), field = findColour (Theme::fieldId);
    const float w = (float) getWidth(), h = (float) getHeight();
    g.fillAll (field);

    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f })
    {
        g.setColour (line);
        g.fillRect (0.0f, levelToY (db), w, 1.0f);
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
    const auto outside = field.interpolatedWith (ink, 0.32f);
    g.setColour (outside);
    g.fillPath (level);
    if (effect.isGate())
        paintGuests (g, columns, outside, field.interpolatedWith (signal, 0.6f));
    else
    {
        g.setColour (signal);
        g.fillPath (reduction);
    }

    // The scale, over the level. (-12 dB is mostly behind the reduction, so it has a line only.)
    g.setColour (ink);
    g.setFont (type::regular (type::small));
    for (float db : { -24.0f, -36.0f, -48.0f })
        if (levelToY (db) > 16.0f && h > 120.0f)
            g.drawText (juce::String ((int) db) + " dB", juce::Rectangle<float> (12.0f, levelToY (db) - 14.0f, 50.0f, 13.0f), juce::Justification::centredLeft);

    // Threshold: a line to drag, with a grip at its end.
    const float t = thresholdDb(), y = juce::jlimit (1.0f, h - 1.0f, levelToY (t));
    const bool active = dragging || hovering;
    g.setColour (ink);
    g.fillRect (0.0f, y - (active ? 1.25f : 0.75f), w, active ? 2.5f : 1.5f);
    g.fillRect (w - 8.0f, y - 7.0f, 8.0f, 14.0f);
    g.setFont (type::medium (type::label));
    const auto text = "Threshold " + threshold.getCurrentValueAsText();
    const auto tag = juce::Rectangle<float> (w - 18.0f - type::width (type::medium (type::label), text) - 12.0f, juce::jlimit (0.0f, h - 18.0f, y + 6.0f), type::width (type::medium (type::label), text) + 12.0f, 18.0f);
    g.setColour (field); // the moving level and reduction pass behind it
    g.fillRect (tag);
    g.setColour (ink);
    g.drawText (text, tag, juce::Justification::centred);
}

void GainHistoryView::paintGuests (juce::Graphics& g, int columns, juce::Colour outside, juce::Colour inside) const
{
    const float w = (float) getWidth(), h = (float) getHeight();
    float deepest = 1.0f; // with a small Range, the door is shut at a small reduction
    for (const auto& m : moments)
        deepest = juce::jmax (deepest, m.reductionDb);
    auto at = [&] (int c)
    {
        GainMoment moment { -100.0f, 1000.0f };
        for (int k = c * numMoments / columns; k < juce::jmax (c * numMoments / columns + 1, (c + 1) * numMoments / columns); ++k)
        {
            moment.levelDb = juce::jmax (moment.levelDb, moments[(size_t) k].levelDb);
            moment.reductionDb = juce::jmin (moment.reductionDb, moments[(size_t) k].reductionDb);
        }
        return moment;
    };
    // Columns with the door equally far open are one shape, so no seams show between them.
    constexpr int shades = 12;
    const float step = w / (float) (columns - 1);
    juce::Path part;
    int shade = 0;
    auto last = at (0);
    for (int c = 1; c <= columns; ++c)
    {
        const auto now = at (juce::jmin (c, columns - 1));
        const int wanted = c == columns ? 0 : juce::roundToInt ((float) shades * (1.0f - juce::jmin (last.reductionDb, now.reductionDb) / deepest));
        const float x = step * (float) (c - 1);
        if (wanted != shade)
        {
            if (shade > 0)
            {
                part.lineTo (x, h);
                part.closeSubPath();
                g.setColour (outside.interpolatedWith (inside, (float) shade / (float) shades));
                g.fillPath (part);
                part.clear();
            }
            if (wanted > 0)
            {
                part.startNewSubPath (x, h);
                part.lineTo (x, levelToY (last.levelDb));
            }
            shade = wanted;
        }
        if (shade > 0)
            part.lineTo (x + step, levelToY (now.levelDb));
        last = now;
    }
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
