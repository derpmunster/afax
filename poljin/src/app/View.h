#pragma once
#include "Session.h"
#include "Tempo.h"
#include "ui/Controls.h"
#include "ui/Window.h"

/** What the app shows: Poljin's own window, a strip above it for the sound, the tempo and the files, and a card with the audio settings. */
namespace poljin::app {

/** One thing out of a list. */
class Choice final : public juce::Button
{
public:
    struct Place { juce::String name; std::function<void()> pick; };
    explicit Choice (const juce::String& name) : Button (name) { setMouseClickGrabsKeyboardFocus (false); }
    void set (std::vector<Place>, int index, const juce::String& otherwise); ///< `otherwise` stands there if index is -1
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    const std::vector<Place>& places() const noexcept { return places_; }
    int index() const noexcept { return index_; }
    juce::String shown() const { return index_ >= 0 ? places_[static_cast<std::size_t> (index_)].name : otherwise_; }

private:
    std::vector<Place> places_;
    int index_ = -1;
    juce::String otherwise_;
};

/** Turns the sound on and off. It stands out while the sound is off. */
class SoundButton final : public juce::Button
{
public:
    explicit SoundButton (Sound&);
    void update();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    static constexpr int width = 130;

private:
    Sound& sound_;
};

/** The devices, in the words of someone with a guitar. */
class SoundCard final : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    explicit SoundCard (Sound&);
    ~SoundCard() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    void setWelcome (bool);
    void refresh();
    std::function<void()> onClose;

    enum Row { Driver, Input, Channel, Output, Outputs, Rate, Buffer, kRows };
    Choice& row (Row r) noexcept { return *rows_[static_cast<std::size_t> (r)]; }
    SoundButton& soundButton() noexcept { return sound_button_; }
    juce::Button& closeButton() noexcept { return close_; }
    juce::String warning() const { return warning_; }

    /** Moves the bar, and says so when there is not even noise. A clock calls it 25 times a second while this is shown, and a test may. */
    void update();

    static constexpr int width = 660;

private:
    void timerCallback() override { update(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    /** Any change that a hand makes here goes through this. */
    void tried (const juce::String& wrong) { wrong_ = wrong; refresh(); }
    void change (std::function<void (Sound::Setup&)> f) { tried (sound_.change (f)); }

    Sound& sound_;
    std::array<std::unique_ptr<Choice>, kRows> rows_;
    SoundButton sound_button_;
    ui::TextButton close_ { "Close" };
    juce::Rectangle<int> meter_;
    juce::String wrong_, warning_;
    float level_ = 0;
    int still_ = 0;              ///< how often in a row nothing at all came in
    bool welcome_ = false;
};

/** Everything in the window. */
class View final : public juce::Component, private juce::Timer
{
public:
    explicit View (Session&);
    ~View() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::colours::felt); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;

    void showCard (bool);
    SoundCard& card() noexcept { return card_; }
    SoundButton& soundButton() noexcept { return sound_button_; }
    TempoBox& tempo() noexcept { return tempo_; }
    TapButton& tapButton() noexcept { return tap_; }
    juce::Button& settingsButton() noexcept { return settings_; }
    ui::Window& editor() noexcept { return *editor_; }
    /** What stands beside the sound's button. */
    juce::String status() const;
    void update(); ///< the strip. A clock calls it, and a test may
    /** Opens it, and asks before if what is heard now would be lost. */
    void open (const juce::File&);
    ui::AskSheet& question() noexcept { return ask_; }
    /** Says that a file couldn't be opened or saved. */
    void say (const juce::String& title, const juce::String& words);

    static constexpr int stripHeight = 44, width = ui::Window::width, height = ui::Window::height + stripHeight;

private:
    void timerCallback() override { update(); }
    void openNow (const juce::File&);
    void reach();   ///< the keys don't go to what lies under a card
    void askToOpen();
    void askToSave();
    juce::File folder() const;

    struct Strip final : juce::Component
    {
        void paint (juce::Graphics&) override;
        juce::String words;
        juce::Rectangle<int> room;
    };
    struct Shade final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (ui::colours::deep.withAlpha (0.72f)); }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;
    };

    Session& session_;
    ui::LookAndFeel look_;
    std::unique_ptr<ui::Window> editor_;
    Strip strip_;
    SoundButton sound_button_;
    TempoBox tempo_;
    TapButton tap_;
    ui::TextButton open_ { "Open file" }, save_ { "Save file" }, settings_ { "Audio settings" };
    Shade shade_;
    SoundCard card_;
    ui::AskSheet ask_;
    std::unique_ptr<juce::FileChooser> chooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (View)
};

/** The window itself. It comes back where it was. */
class AppWindow final : public juce::DocumentWindow
{
public:
    explicit AppWindow (Session&, bool onDesktop = true); ///< false: for tests
    ~AppWindow() override;
    void closeButtonPressed() override;
    View& view() noexcept { return *static_cast<View*> (getContentComponent()); }

private:
    Session& session_;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppWindow)
};

} // namespace poljin::app
