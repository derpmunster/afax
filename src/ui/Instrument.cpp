#include "Instrument.h"

namespace afax
{

int Reading::control (const char* name) const
{
    for (int i = 0; i < effect.getNumControls(); ++i)
        if (effect.getControlId (i).fromFirstOccurrenceOf (".", false, false) == name)
            return i;
    jassertfalse;
    return -1;
}

float Reading::value (const char* name) const
{
    float v = 0.0f;
    if (const int i = control (name); i >= 0)
        effect.getMovedValue (i, v);
    return v;
}

juce::String Reading::text (const char* name) const
{
    const int i = control (name);
    const auto* p = i >= 0 ? state.getParameter (effect.getControlId (i)) : nullptr;
    return p != nullptr ? p->getText (p->convertTo0to1 (value (name)), 1024) : juce::String();
}

} // namespace afax

namespace afax::instrument
{

juce::Rectangle<float> plotArea (juce::Rectangle<float> graph)
{
    return graph.reduced (12.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (20.0f);
}

void caption (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const juce::String& left, const juce::String& right)
{
    const auto line = graph.reduced (12.0f, 0.0f).withTrimmedTop (5.0f).withHeight (16.0f);
    g.setFont (type::regular (type::small));
    g.setColour (inks.quiet);
    g.drawText (left, line, juce::Justification::centredLeft);
    g.drawText (right, line, juce::Justification::centredRight);
}

static void axisLabel (juce::Graphics& g, juce::Rectangle<float> graph, float x, const juce::String& text)
{
    const auto plot = plotArea (graph);
    const auto box = juce::Rectangle<float> (60.0f, 14.0f).withCentre ({ x, graph.getBottom() - 9.0f });
    const auto just = x - plot.getX() < 4.0f ? juce::Justification::centredLeft : plot.getRight() - x < 4.0f ? juce::Justification::centredRight : juce::Justification::centred;
    g.drawText (text, just == juce::Justification::centredLeft ? box.withX (x) : just == juce::Justification::centredRight ? box.withRightX (x) : box, just);
}

void timeAxis (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, float seconds, float step)
{
    const auto plot = plotArea (graph);
    g.setFont (type::regular (type::small));
    for (int k = 0; (float) k * step <= seconds + 0.001f; ++k)
    {
        const float t = (float) k * step, x = plot.getX() + plot.getWidth() * t / seconds;
        g.setColour (inks.line);
        g.fillRect (x - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        g.setColour (inks.quiet);
        axisLabel (g, graph, x, k == 0 ? juce::String ("0") : juce::String (t, step < 1.0f ? 1 : 0) + " s");
    }
}

static float frequencyX (juce::Rectangle<float> plot, float hz) { return plot.getX() + plot.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); }

void frequencyAxis (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks)
{
    const auto plot = plotArea (graph);
    g.setFont (type::regular (type::small));
    for (auto [hz, text] : { std::pair { 20.0f, "20" }, { 50.0f, "" }, { 100.0f, "100" }, { 200.0f, "" }, { 500.0f, "" }, { 1000.0f, "1k" },
                             { 2000.0f, "" }, { 5000.0f, "" }, { 10000.0f, "10k" }, { 20000.0f, "20k" } })
    {
        const float x = frequencyX (plot, hz);
        g.setColour (inks.line);
        g.fillRect (x - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        g.setColour (inks.quiet);
        axisLabel (g, graph, x, text);
    }
}

void waveform (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r, float milliseconds)
{
    const auto plot = plotArea (graph).withTrimmedBottom (-10.0f);
    g.setColour (inks.line);
    g.fillRect (plot.withHeight (1.0f).withY (plot.getCentreY() - 0.5f));

    const int total = (int) r.scope.size(), wanted = juce::jmin (total / 2, juce::roundToInt (r.sampleRate * milliseconds * 0.001));
    if (wanted < 8)
        return;
    // Start at the steepest upward zero crossing in the first half.
    int start = 0;
    float steepest = 0.0f, peak = 0.05f;
    for (int k = 1; k < total - wanted; ++k)
        if (r.scope[(size_t) k - 1] < 0.0f && r.scope[(size_t) k] >= 0.0f)
        {
            const float rise = r.scope[(size_t) juce::jmin (total - 1, k + 8)];
            if (rise > steepest)
            {
                steepest = rise;
                start = k;
            }
        }
    for (int k = 0; k < wanted; ++k)
        peak = juce::jmax (peak, std::abs (r.scope[(size_t) (start + k)]));

    juce::Path p;
    const float scale = plot.getHeight() * 0.47f / peak;
    // One point per pixel at most, the furthest from the middle: more would only cost time.
    const int points = juce::jmin (wanted, (int) plot.getWidth());
    for (int k = 0; k < points; ++k)
    {
        float furthest = 0.0f;
        for (int i = wanted * k / points; i < wanted * (k + 1) / points; ++i)
            if (const float v = r.scope[(size_t) (start + i)]; std::abs (v) > std::abs (furthest))
                furthest = v;
        const juce::Point<float> pt (plot.getX() + plot.getWidth() * (float) k / (float) (points - 1), plot.getCentreY() - scale * furthest);
        if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (inks.signal);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::beveled));
}

void levels (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, const Reading& r, juce::Colour kept, juce::Colour taken)
{
    const auto plot = plotArea (graph).withTrimmedBottom (-12.0f);
    auto y = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 48.0f); };
    g.setFont (type::regular (type::small));
    for (float db : { -12.0f, -24.0f, -36.0f })
    {
        g.setColour (inks.line);
        g.fillRect (plot.getX(), y (db) - 0.5f, plot.getWidth(), 1.0f);
        g.setColour (inks.quiet);
        g.drawText (juce::String ((int) db) + " dB", juce::Rectangle<float> (plot.getX(), y (db) - 14.0f, 50.0f, 13.0f), juce::Justification::centredLeft);
    }

    juce::Path cut, after;
    const int n = LevelHistory::size;
    auto x = [&] (int k) { return plot.getX() + plot.getWidth() * (float) k / (float) (n - 1); };
    after.startNewSubPath (plot.getX(), plot.getBottom());
    for (int k = 0; k < n; ++k)
    {
        const float top = y (r.history[k].out);
        if (k == 0) cut.startNewSubPath (x (k), top); else cut.lineTo (x (k), top);
        after.lineTo (x (k), top);
    }
    after.lineTo (plot.getRight(), plot.getBottom());
    after.closeSubPath();
    for (int k = n; --k >= 0;)
        cut.lineTo (x (k), y (r.history[k].out + (r.on ? r.history[k].reduction : 0.0f)));
    cut.closeSubPath();
    g.setColour (kept);
    g.fillPath (after);
    g.setColour (taken);
    g.fillPath (cut);
}

void response (juce::Graphics& g, juce::Rectangle<float> graph, const Inks& inks, juce::Colour colour, const std::function<float (float)>& db)
{
    const auto plot = plotArea (graph);
    auto y = [&] (float v) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (6.0f - v) / 36.0f); };
    g.setColour (inks.quiet);
    g.fillRect (plot.getX(), y (0.0f) - 0.5f, plot.getWidth(), 1.0f);
    juce::Path p;
    const int steps = juce::roundToInt (plot.getWidth());
    for (int k = 0; k <= steps; ++k)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) k / (float) steps);
        const juce::Point<float> pt (plot.getX() + (float) k, y (db (hz)));
        if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (2.5f, juce::PathStrokeType::beveled));
}

juce::Path polygon (std::initializer_list<juce::Point<float>> points)
{
    juce::Path p;
    bool first = true;
    for (auto pt : points)
    {
        if (first) p.startNewSubPath (pt); else p.lineTo (pt);
        first = false;
    }
    p.closeSubPath();
    return p;
}

} // namespace afax::instrument
