// From Takatalvi's ui/Controls.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Look.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace poljin::ui {

/** Right click on a control: the host's own menu for its parameter (automation, controller links), and one of ours if
    the host has none. What ties it to a controller comes below. `reset` is what "Reset" does in ours. */
void showParameterMenu (juce::Component& control, const juce::MouseEvent&, juce::RangedAudioParameter&, std::function<void()> reset);
/** The same from the keyboard. True if this is the key for it: Shift and F10. */
bool showParameterMenu (juce::Component& control, const juce::KeyPress&, juce::RangedAudioParameter&, std::function<void()> reset);
/** What such a menu holds: the host's own part or, if there is none, ours, and then the controllers. */
juce::PopupMenu parameterMenu (juce::Component& control, juce::RangedAudioParameter&, std::function<void()> reset, const juce::HostProvidedContextMenu* = nullptr);
/** A parameter of this processor by its permanent ID, or nullptr. */
juce::RangedAudioParameter* findParameter (const juce::AudioProcessor&, juce::StringRef id);

/** 0 to 10 for a knob that goes from 0 to 1, and the parameter's own text for any other. */
juce::String shownValue (const juce::RangedAudioParameter&, double value);

/** A knob with its value in the middle and its name below. Drag up or right, or turn the wheel; with Shift or
    Ctrl it moves ten times finer. A double click resets it. */
class Knob final : public juce::Slider
{
public:
    /** Leaves room for a name of `nameHeight` under the ring. */
    Knob (juce::RangedAudioParameter&, const juce::String& name, const juce::String& spokenName, float nameHeight = 12.0f);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    void reset();
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); } ///< it does nothing now; it can still be turned
    bool isDim() const noexcept { return dim_; }
    juce::RangedAudioParameter& parameter() noexcept { return parameter_; }
    int idealWidth() const; ///< so that its name is not cut
    /** For a macro, which every preset calls something else. */
    void rename (const juce::String& name, const juce::String& spokenName);
    const juce::String& shownName() const noexcept { return name_; }
    /** Where a double click takes it, 0 to 1, if that is not the parameter's own default. A mark stands there, and the
        ring fills from it. */
    void setRest (float);

private:
    void moveBy (double part); ///< of the whole range, as one gesture
    juce::Rectangle<float> ring() const;

    juce::RangedAudioParameter& parameter_;
    juce::String name_;
    std::optional<float> rest_;
    const float nameHeight_;
    std::unique_ptr<ScopedDragNotification> held_;
    juce::Point<float> last_;
    bool dim_ = false;
    double exact_ = 0;     ///< 0 to 1, where the hand is, also between two steps of the parameter
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/** The lamp of a pedal. It is lit while the pedal is on. */
class Lamp final : public juce::Button
{
public:
    Lamp (juce::RangedAudioParameter&, const juce::String& spokenName);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void reset();

    juce::RangedAudioParameter& parameter_;
    juce::ButtonParameterAttachment attachment_;
};

/** A switch with two or three places. A click goes to the next one. */
class ModeSwitch final : public juce::Button
{
public:
    ModeSwitch (juce::RangedAudioParameter&, const juce::StringArray& modes, const juce::String& spokenName);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override { set ((mode_ + 1) % modes_.size()); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void set (int mode);
    int mode() const noexcept { return mode_; }

private:
    void reset();

    juce::RangedAudioParameter& parameter_;
    const juce::StringArray modes_;
    const juce::String spoken_;
    int mode_ = 0;
    juce::ParameterAttachment attachment_;
};

/** A choice with two to four names in a row, of which one is lit. The names are the parameter's own. A click on a name
    or an arrow key chooses. */
class Choice final : public juce::Component
{
public:
    /** `caption` stands in front of the names and may be empty; `spokenName` is for a screen reader. */
    Choice (juce::RangedAudioParameter&, const juce::String& caption, const juce::String& spokenName);
    ~Choice() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { hover (at (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void set (int place);
    void reset();
    int chosen() const noexcept { return chosen_; }
    const juce::StringArray& names() const noexcept { return names_; }
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); } ///< as on a knob
    bool isDim() const noexcept { return dim_; }
    juce::RangedAudioParameter& parameter() noexcept { return parameter_; }

    /** The room that the names need, and with the caption. Whoever lays choices out below each other gives them all
        the widest caption. */
    int captionWidth() const;
    int idealWidth (int caption) const;
    void setCaptionWidth (int w) { caption_ = w; repaint(); }
    juce::Rectangle<int> place (int) const; ///< where a name stands
    static constexpr int height = 26;

private:
    int at (juce::Point<int>) const;
    void hover (int);

    juce::RangedAudioParameter& parameter_;
    const juce::String name_;
    juce::StringArray names_;
    std::vector<int> widths_;
    int chosen_ = 0, over_ = -1, caption_ = 0;
    bool dim_ = false;
    juce::ParameterAttachment attachment_;
};

/** A word to press: a view, a board, undo. A pill that is switched on is lit. */
class TextButton final : public juce::Button
{
public:
    enum class Kind { Tab, Pill };
    TextButton (const juce::String& name, Kind kind) : Button (name), kind_ (kind) { setMouseClickGrabsKeyboardFocus (false); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    int idealWidth() const;

private:
    const Kind kind_;
};

/** A level in the top bar, always in sight. */
class LevelBar final : public juce::Slider
{
public:
    explicit LevelBar (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
    bool keyPressed (const juce::KeyPress&) override;

    juce::Rectangle<float> track() const; ///< between the name and the number

private:
    void reset();

    juce::RangedAudioParameter& parameter_;
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

} // namespace poljin::ui
