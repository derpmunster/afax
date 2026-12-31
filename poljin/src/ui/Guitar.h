#pragma once
#include "Controls.h"
#include "Parts.h"

/** What listens to the guitar itself: the tuner and the step that sets the input. */
namespace poljin::ui {

/** The button in the bar for a parameter that is on or off. While it is on, a line stands under its word. */
class SwitchButton final : public juce::Button, public Reaches
{
public:
    SwitchButton (juce::RangedAudioParameter&, const juce::String& word);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::vector<const juce::RangedAudioParameter*> reached() const override { return { &parameter_ }; }
    int idealWidth() const;

private:
    void reset() { setToggleState (parameter_.getDefaultValue() > 0.5f, juce::sendNotificationSync); }
    juce::RangedAudioParameter& parameter_;
    juce::ButtonParameterAttachment attachment_;
};

/** Lies over the board while the parameter `tuner` is on. */
class TunerPanel final : public juce::Component, private juce::Timer
{
public:
    explicit TunerPanel (GuitarModel&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    std::function<void()> onClose;
    void setBypassed (bool);     ///< then the output is not silent
    /** Reads the tuner. A clock calls it 25 times a second while this is shown, and a test may. */
    void update (double seconds);
    bool isRunning() const noexcept { return isTimerRunning(); }
    const TunerView& shown() const noexcept { return view_; }
    juce::Button& closeButton() noexcept { return close_; }

private:
    static constexpr int kPerSecond = 25;
    void timerCallback() override { update (1.0 / kPerSecond); }

    GuitarModel& model_;
    TextButton close_ { "Close" };
    TunerView view_;
    Still wood_;
    int note_ = -1;
    std::uint32_t blocks_ = 0;
    double still_ = 0, unclear_ = 0; ///< seconds without any sound from the host, and without a clear note
};

/** Listens to hard strumming and sets the parameter `input_gain`. Lies under the Input control while there is something to say. */
class InputPanel final : public juce::Component, private juce::Timer
{
public:
    enum class Shows { Nothing, Listening, Done, Unheard };

    InputPanel (GuitarModel&, juce::RangedAudioParameter& inputGain);
    ~InputPanel() override { cancel(); }
    void paint (juce::Graphics&) override;
    void resized() override;

    void start();
    void cancel(); ///< also closes it
    /** As TunerPanel::update(). */
    void update (double seconds);
    bool isRunning() const noexcept { return isTimerRunning(); }
    Shows shows() const noexcept { return shows_; }
    juce::Button& closeButton() noexcept { return close_; }
    juce::Button& againButton() noexcept { return again_; }
    juce::String words() const { return view_.title + ". " + view_.words; }

    static constexpr int width = 480, height = 132;

private:
    static constexpr double kPatience = 15; ///< seconds without any sound from the host; the step itself gives up after 12 of silence
    void timerCallback() override { update (0.04); }
    void show (Shows, const juce::String& title, const juce::String& words);

    GuitarModel& model_;
    juce::ParameterAttachment gain_;
    TextButton close_ { "Cancel" }, again_ { "Try again" };
    StepView view_;
    Shows shows_ = Shows::Nothing;
    std::uint32_t blocks_ = 0;
    double still_ = 0, left_ = 0;
};

} // namespace poljin::ui
