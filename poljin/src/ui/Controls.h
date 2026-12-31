// From Takatalvi's ui/Controls.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Style.h"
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

/** What stands under its controls, for whoever draws them. */
struct Grounded
{
    virtual ~Grounded() = default;
    virtual Ground ground() const = 0;
};
Ground groundOf (const juce::Component&);

/** Whoever changes parameters by hand says which. */
struct Reaches
{
    virtual ~Reaches() = default;
    virtual std::vector<const juce::RangedAudioParameter*> reached() const = 0;
};

/** 0 to 10 for a knob that goes from 0 to 1, and the parameter's own text for any other. */
juce::String shownValue (const juce::RangedAudioParameter&, double value);

/** A knob with its value in the middle and its name below. Drag up or right, or turn the wheel; with Shift or
    Ctrl it moves ten times finer. A double click resets it. */
class Knob final : public juce::Slider, public Reaches
{
public:
    /** Leaves room for a name of `nameHeight` under the ring. */
    Knob (juce::RangedAudioParameter&, const juce::String& name, const juce::String& spokenName, float nameHeight = 13.0f, float mostRing = 46.0f);

    std::function<void (bool here)> onAttention; ///< the pointer or the keys came, or went

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { attention (true); }
    void mouseExit (const juce::MouseEvent&) override { attention (false); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { attention (true); }
    void focusLost (FocusChangeType) override { attention (false); }

    /** Instead of "Reset to ..." in its menu. */
    std::function<void (juce::PopupMenu&)> own;

    void reset();
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); } ///< it does nothing now; it can still be turned
    bool isDim() const noexcept { return dim_; }
    std::vector<const juce::RangedAudioParameter*> reached() const override { return { &parameter_ }; }
    /** What it says instead of 0 to 10: `shown` in its ring, `spoken` to a screen reader. Call it again when they mean something else. */
    void setWords (std::function<juce::String (double)> shown, std::function<juce::String (double)> spoken);
    juce::String shownText() const { return shown_ ? shown_ (getValue()) : shownValue (parameter_, getValue()).upToFirstOccurrenceOf (" ", false, false); }
    /** Where a double click takes it, 0 to 1, if that is not the parameter's own default. A mark stands there, and the
        ring fills from it. */
    void setRest (float);

private:
    void moveBy (double part); ///< of the whole range, as one gesture
    juce::Rectangle<float> ring() const;
    void attention (bool here) { repaint(); if (onAttention) onAttention (here); }

    juce::RangedAudioParameter& parameter_;
    const juce::String name_;
    std::function<juce::String (double)> shown_;
    std::optional<float> rest_;
    const float nameHeight_, mostRing_;
    std::unique_ptr<ScopedDragNotification> held_;
    juce::Point<float> last_;
    bool dim_ = false;
    double exact_ = 0;     ///< 0 to 1, where the hand is, also between two steps of the parameter
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/** The lamp of a pedal, the amp or the cabinet. It is lit while that is on. */
class Lamp final : public juce::Button, public Reaches
{
public:
    Lamp (juce::RangedAudioParameter&, const juce::String& spokenName);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::vector<const juce::RangedAudioParameter*> reached() const override { return { &parameter_ }; }

private:
    void reset();

    juce::RangedAudioParameter& parameter_;
    juce::ButtonParameterAttachment attachment_;
};

/** One of several places of a menu parameter. With two or three a click goes to the next one; with more, or if it is
    asked for, it opens a list. The up and down keys step through either. Places keep their numbers: one that is held
    for something not built yet is just not in `places`. */
class MenuSwitch final : public juce::Button, public Reaches
{
public:
    struct Place { int number; juce::String name; };
    MenuSwitch (juce::RangedAudioParameter&, std::vector<Place> places, const juce::String& spokenName, bool alwaysList = false);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::vector<const juce::RangedAudioParameter*> reached() const override { return { &parameter_ }; }

    void setCaption (const juce::String& c) { caption_ = c; repaint(); } ///< one letter in front
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); }
    bool isDim() const noexcept { return dim_; }
    void choose (int index); ///< in `places`
    int index() const noexcept { return index_; }
    const std::vector<Place>& places() const noexcept { return places_; }
    bool opensList() const noexcept { return list_; }
    juce::PopupMenu list(); ///< what a click opens
    std::function<void (juce::PopupMenu&)> more; ///< adds what else belongs in the list
    std::function<void (juce::PopupMenu)> show; ///< shows the list; a test may look at it instead
    static int idealWidth (const std::vector<Place>&, bool list);
    /** Of the marks under the words, one for each place. */
    static constexpr int marksWidth (int places) noexcept { return places * 9 + (places - 1) * 4; }

private:
    void reset();

    juce::RangedAudioParameter& parameter_;
    const std::vector<Place> places_;
    const juce::String spoken_;
    const bool list_;
    juce::String caption_;
    int index_ = 0;
    bool dim_ = false;
    juce::ParameterAttachment attachment_;
};

/** A microphone in front of the speaker: across is where it points, down is how far away it stands. Drag it, or use
    the arrow keys; with Shift both are finer. A double click resets it. */
class MicControl final : public juce::Component, public Reaches
{
public:
    MicControl (juce::RangedAudioParameter& position, juce::RangedAudioParameter& distance, int number);
    ~MicControl() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    std::vector<const juce::RangedAudioParameter*> reached() const override { return { across_.parameter, away_.parameter }; }

    static constexpr int size = 28;
    /** Where its middle can be, on its parent. */
    void setTravel (juce::Rectangle<float> t) { travel_ = t; place(); }
    std::function<void()> onMove;
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); }
    bool isDim() const noexcept { return dim_; }
    juce::String values() const;
    void reset();

private:
    /** One of its two directions. A screen reader finds each of them inside the microphone. */
    struct Axis final : juce::Component
    {
        Axis (juce::RangedAudioParameter&, std::function<void()> moved);
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        void move (float to); ///< within a gesture
        void moveBy (float);  ///< as one gesture
        juce::RangedAudioParameter* parameter;
        float value = 0, exact = 0;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };
    void place();

    const int number_;
    Axis across_, away_;
    juce::Rectangle<float> travel_;
    juce::Point<float> last_;
    bool held_ = false, dim_ = false;
};

/** A word to press. */
class TextButton final : public juce::Button
{
public:
    explicit TextButton (const juce::String& name) : Button (name) { setMouseClickGrabsKeyboardFocus (false); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    int idealWidth() const;
};

/** A slider in one line, with its name before it and its value after it. */
class LevelBar final : public juce::Slider, public Reaches
{
public:
    LevelBar (juce::RangedAudioParameter&, const juce::String& name, int nameWidth, int valueWidth);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }
    bool keyPressed (const juce::KeyPress&) override;

    std::vector<const juce::RangedAudioParameter*> reached() const override { return { &parameter_ }; }
    void setDim (bool d) { if (std::exchange (dim_, d) != d) repaint(); }
    bool isDim() const noexcept { return dim_; }
    juce::Rectangle<float> track() const; ///< between the name and the number
    void reset();

private:
    juce::RangedAudioParameter& parameter_;
    const juce::String name_;
    const int nameWidth_, valueWidth_;
    bool dim_ = false;
    std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

} // namespace poljin::ui
