#pragma once
#include "BoardsPanel.h"
#include "Guitar.h"
#include "Parts.h"
#include "PedalsView.h"

namespace poljin::ui {

/** One of the versions 1 to 4. A click brings it in; its menu copies another one here. */
class VersionButton final : public juce::Button
{
public:
    VersionButton (BoardModel&, int number); ///< from 0
    void update();
    juce::PopupMenu menu();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
    bool keyPressed (const juce::KeyPress&) override;

private:
    void showMenu();
    BoardModel& model_;
    const int number_;
    bool here_ = false, used_ = false;
};

/** The window: a bar with the board's name, its versions, the tuner and the two levels, and the board below it. It is laid out once,
    for its smallest shape, and everything grows with it. */
class Window final : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    Window (juce::AudioProcessor&, BoardModel&, OwnFiles, GuitarModel&, Boards&);
    ~Window() override;

    PedalsView& pedals() noexcept { return pedals_; }
    void paint (juce::Graphics& g) override { g.fillAll (colours::felt); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    SwitchButton& tunerButton() noexcept { return tunerButton_; }
    TextButton& setInputButton() noexcept { return setInput_; }
    TunerPanel& tuner() noexcept { return tuner_; }
    InputPanel& inputPanel() noexcept { return inputPanel_; }
    MarkButton& undoButton() noexcept { return undo_; }
    MarkButton& redoButton() noexcept { return redo_; }
    MarkButton& previousButton() noexcept { return previous_; }
    MarkButton& nextButton() noexcept { return next_; }
    BoardButton& boardButton() noexcept { return boardButton_; }
    BoardsPanel& boards() noexcept { return boardsPanel_; }
    AskSheet& notice() noexcept { return notice_; } ///< what is missing from a project or a board
    VersionButton& versionButton (int i) noexcept { return *versions_[static_cast<std::size_t> (i)]; }
    /** What the bar says of the board. A slow clock calls it while the window is seen, for a knob that is turned tells nobody. */
    void update();

    static constexpr int barHeight = 48, width = PedalsView::minWidth, height = PedalsView::minHeight + barHeight;

private:
    void showTuner (bool);
    void setInput();
    void reach();                    ///< the keys don't go to what lies under a card
    void suggested();                ///< that the input can be set, which is said once
    void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }
    void timerCallback() override { if (isShowing()) update(); }
    struct Bar final : juce::Component { void paint (juce::Graphics& g) override { draw::bar (g, getLocalBounds().toFloat()); } };
    /** Hovering over something in the bar shows what it says in the line under the board. */
    struct Help final : juce::MouseListener
    {
        explicit Help (Window& w) : window (w) {}
        void mouseEnter (const juce::MouseEvent& e) override { window.pedals_.showHelp (e.eventComponent->getHelpText()); }
        void mouseExit (const juce::MouseEvent&) override { window.pedals_.showHelp ({}); }
        Window& window;
    };

    BoardModel& model_;
    Boards& boards_;
    LookAndFeel look_;
    juce::Component stage_; ///< holds everything, in the units it was drawn in
    Bar bar_;
    PedalsView pedals_;
    LevelBar input_, output_;
    SwitchButton tunerButton_;
    TextButton setInput_ { "Set input" };
    MarkButton undo_ { "Undo", Mark::Undo }, redo_ { "Redo", Mark::Redo }, previous_ { "Previous board", Mark::Left }, next_ { "Next board", Mark::Right };
    BoardButton boardButton_;
    std::array<std::unique_ptr<VersionButton>, static_cast<std::size_t> (Versions::count)> versions_;
    TunerPanel tuner_;
    BoardsPanel boardsPanel_;
    InputPanel inputPanel_;
    AskSheet notice_;
    Help help_ { *this };
    bool suggests_ = false;
    juce::ParameterAttachment onTuner_, onBypass_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

} // namespace poljin::ui
