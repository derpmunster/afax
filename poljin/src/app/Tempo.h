#pragma once
#include "ui/BoardsPanel.h"
#include <optional>

/** The tempo of the app, which has no song to take it from. */
namespace poljin::app {

struct Tempo
{
    static constexpr double slowest = 40, fastest = 240, usual = 120;
    /** Within the limits and in tenths. What is no tempo at all is the usual one. */
    static double sane (double bpm) noexcept;
    /** "120" or "86.5" */
    static juce::String shown (double bpm);
    /** What a hand has typed, also with a comma, or nothing. */
    static std::optional<double> typed (const juce::String&);
};

/** Finds the tempo of somebody who taps along. */
class Taps
{
public:
    /** A tap at this time. The mean of the last ones in whole beats per minute, from the second tap on. */
    std::optional<double> tap (double ms) noexcept;

    static constexpr double pause = 2000; ///< ms, after which it starts anew
    static constexpr std::size_t most = 6;

private:
    std::array<double, most> at_ {};
    std::size_t count_ = 0;
};

/** The number. Drag it up or right, turn the wheel, use the arrow keys, or click it and type. With Shift or Ctrl it moves in tenths. */
class TempoBox final : public juce::Slider
{
public:
    TempoBox();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    void type (const juce::String& start = {}); ///< opens the field, with this instead of the number
    bool isTyping() const { return field_.isVisible(); }
    juce::TextEditor& field() noexcept { return field_; }
    static constexpr int width = 76;

private:
    void typed (bool take);
    void go (double bpm) { setValue (bpm, juce::sendNotificationSync); }
    void moveBy (double, bool fine);

    ui::Field field_ { "Tempo in beats per minute" };
    juce::Point<float> last_;
    double exact_ = 0;     ///< where the hand is, also between two steps
    bool held_ = false, moved_ = false;
};

/** It counts when it goes down, not when it comes up, and a key that is held counts once. */
class TapButton final : public juce::Button
{
public:
    TapButton();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;

    std::function<void (double bpm)> onTempo;
    std::function<double()> clock = [] { return juce::Time::getMillisecondCounterHiRes(); }; ///< ms; a test has its own
    static constexpr int width = 48;

private:
    Taps taps_;
    bool key_ = false;
};

} // namespace poljin::app
