#pragma once

#include "Theme.h"
#include "effects/MasterMetered.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** Loudness, range and true peak of the finished sound, and what streaming services will do with it.
    Low and wide, the figures stand side by side; taller, they stand under each other like entries in a
    ledger. A click starts measuring afresh. */
class LoudnessView final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LoudnessView (MasterMetered&);
    ~LoudnessView() override;

    /** One refresh now (for tools and tests). */
    void pollNow() { timerCallback(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int rowHeight = 46, columnWidth = 208;

private:
    void timerCallback() override;
    void paintRow (juce::Graphics&);
    void paintColumn (juce::Graphics&);

    MasterMetered& source;
    std::array<juce::String, 7> figures;
    juce::String note;
    bool warning = false;
};

} // namespace afax
