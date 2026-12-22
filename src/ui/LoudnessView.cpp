#include "LoudnessView.h"

namespace afax
{

static constexpr std::array<const char*, 7> names { "Integrated", "Short term", "Momentary", "Range", "True peak", "Peak/loud.", "Correlation" };

LoudnessView::LoudnessView (MasterMetered& s) : source (s)
{
    setTooltip ("Loudness of the finished sound in LUFS: the whole song (Integrated), the last 3 s (Short term) and the last 0.4 s (Momentary). Click to start measuring afresh.");
    startTimerHz (10);
    timerCallback();
}

LoudnessView::~LoudnessView() { stopTimer(); }

void LoudnessView::timerCallback()
{
    const auto m = source.getMeters();
    auto text = [] (float value, bool known, int decimals = 1) { return known ? juce::String (value, decimals) : juce::String ("--"); };
    const decltype (figures) now { text (m.integrated, m.integrated > -69.0f), text (m.shortTerm, m.shortTerm > -69.0f), text (m.momentary, m.momentary > -69.0f),
                                   text (m.range, m.haveRange), text (m.truePeak, m.truePeak > -99.0f), text (m.peakToLoudness(), m.peakToLoudness() > 0.0f),
                                   text (m.correlation, true, 2) };
    const auto warn = source.codecWarning();
    const auto wanted = warn.isNotEmpty() ? warn : source.playbackNote();
    if (now == figures && wanted == note)
        return;
    figures = now;
    note = wanted;
    warning = warn.isNotEmpty();
    repaint();
}

void LoudnessView::paint (juce::Graphics& g)
{
    if (getHeight() < 2 * rowHeight)
        paintRow (g);
    else
        paintColumn (g);
}

void LoudnessView::paintRow (juce::Graphics& g)
{
    const auto ink = findColour (Theme::inkId), quiet = findColour (Theme::quietId);
    auto r = getLocalBounds();
    auto nameRow = r.removeFromTop (13), figureRow = r.removeFromTop (18);
    const int w = getWidth() / (int) names.size();
    for (size_t k = 0; k < names.size(); ++k)
    {
        g.setColour (quiet);
        g.setFont (type::regular (type::small));
        g.drawText (names[k], nameRow.removeFromLeft (w), juce::Justification::centredLeft);
        g.setColour (ink);
        g.setFont (type::medium (type::value));
        g.drawText (figures[k], figureRow.removeFromLeft (w), juce::Justification::centredLeft);
    }
    g.setColour (warning ? ink : quiet);
    g.setFont (warning ? type::semibold (type::label) : type::regular (type::label));
    g.drawFittedText (note, r, juce::Justification::centredLeft, 1, 0.9f);
}

void LoudnessView::paintColumn (juce::Graphics& g)
{
    const auto ink = findColour (Theme::inkId), quiet = findColour (Theme::quietId), line = findColour (Theme::lineId);
    g.fillAll (findColour (Theme::fieldId));
    auto r = getLocalBounds().reduced (12, 6);
    const auto foot = r.removeFromBottom (30);
    constexpr int shown = 6; // no room for Correlation
    const float row = (float) r.getHeight() / (float) shown;
    for (int k = 0; k < shown; ++k)
    {
        const auto entry = r.toFloat().withHeight (row).translated (0.0f, (float) k * row);
        g.setColour (line);
        g.fillRect (entry.getX(), entry.getBottom() - 1.0f, entry.getWidth(), 1.0f);
        g.setColour (quiet);
        g.setFont (type::regular (type::small));
        g.drawText (names[(size_t) k], entry, juce::Justification::centredLeft);
        g.setColour (ink);
        g.setFont (type::medium (type::label));
        g.drawText (figures[(size_t) k], entry, juce::Justification::centredRight);
    }
    g.setColour (warning ? ink : quiet);
    g.setFont (warning ? type::semibold (type::small) : type::regular (type::small));
    g.drawFittedText (note, foot, juce::Justification::centredLeft, 2, 0.9f);
}

void LoudnessView::mouseDown (const juce::MouseEvent&) { source.requestMeterReset(); }

} // namespace afax
