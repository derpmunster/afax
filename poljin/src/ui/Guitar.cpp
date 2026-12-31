#include "Guitar.h"
#include <cmath>

namespace poljin::ui {

SwitchButton::SwitchButton (juce::RangedAudioParameter& p, const juce::String& word) : Button (word), parameter_ (p), attachment_ (p, *this)
{
    setTitle (word);
    setClickingTogglesState (true);
    setMouseClickGrabsKeyboardFocus (false);
}

int SwitchButton::idealWidth() const { return juce::GlyphArrangement::getStringWidthInt (font (13.0f, true), getButtonText()) + 24; }

void SwitchButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat();
    draw::button (g, area, getButtonText(), isEnabled(), over || getToggleState(), down, hasKeyboardFocus (false));
    if (! getToggleState()) return;
    g.setColour (colours::lamp);
    g.fillRect (area.reduced (12.0f, 0.0f).withTop (area.getBottom() - 5.0f).withHeight (2.5f));
}

void SwitchButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showParameterMenu (*this, e, parameter_, [this] { reset(); });
    else Button::mouseDown (e);
}

void SwitchButton::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
bool SwitchButton::keyPressed (const juce::KeyPress& key) { return showParameterMenu (*this, key, parameter_, [this] { reset(); }) || Button::keyPressed (key); }

//==============================================================================
TunerPanel::TunerPanel (GuitarModel& m) : model_ (m)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setTitle ("Tuner");
    view_.wood = &wood_;
    setBypassed (false);
    close_.setHelpText ("Closes the tuner");
    close_.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close_);
}

void TunerPanel::setBypassed (bool on)
{
    view_.silence = on ? "Poljin is bypassed, so your sound still goes through" : "The output is silent while the tuner is on";
    setDescription (view_.silence);
    repaint();
}

void TunerPanel::resized()
{
    view_.area = getLocalBounds().toFloat();
    close_.setBounds (getWidth() - 40 - close_.idealWidth(), 21, close_.idealWidth(), 30);
}

void TunerPanel::paint (juce::Graphics& g) { draw::tuner (g, view_); }

void TunerPanel::visibilityChanged()
{
    if (! isVisible()) { stopTimer(); return; }
    note_ = -1;
    still_ = 0;
    blocks_ = model_.blocks();
    view_.playing = false; // nothing of the last time
    setTitle ("Tuner: play one string");
    startTimerHz (kPerSecond);
}

void TunerPanel::update (double seconds)
{
    const auto was = view_;
    const auto r = model_.tuner();
    still_ = std::exchange (blocks_, model_.blocks()) == blocks_ ? still_ + seconds : 0;
    // When the host has stopped, the last note would stay for ever.
    const bool clear = r.hz > 0 && r.confidence >= 0.5f && still_ < 0.5;
    unclear_ = clear ? 0 : unclear_ + seconds;
    // One reading that is not clear must not make the big letters blink. What it says is not shown.
    view_.playing = clear || (view_.playing && r.hz > 0 && still_ < 0.5 && unclear_ < 0.25);
    if (! view_.playing) note_ = -1;
    else if (clear)
    {
        static constexpr const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        view_.note = names[(r.note % 12 + 12) % 12];
        view_.octave = juce::roundToInt (std::floor (r.note / 12.0)) - 1;
        // The needle glides, but not from one note to another.
        view_.cents = std::exchange (note_, r.note) == r.note ? view_.cents + 0.5f * (r.cents - view_.cents) : r.cents;
        view_.inTune = std::abs (view_.cents) <= 3.0f;
        view_.words = view_.inTune ? juce::String ("In tune")
                                   : juce::String (juce::jmax (4, juce::roundToInt (std::abs (view_.cents)))) + (view_.cents < 0 ? " cents flat" : " cents sharp");
    }
    if (was.playing == view_.playing && (! view_.playing || (was.note == view_.note && was.octave == view_.octave && std::abs (was.cents - view_.cents) < 0.02f && was.inTune == view_.inTune)))
        return;
    setTitle (view_.playing ? "Tuner: " + view_.note + juce::String (view_.octave) + ", " + view_.words : juce::String ("Tuner: play one string"));
    const bool onlyNeedle = was.playing && view_.playing && was.note == view_.note && was.octave == view_.octave && was.words == view_.words;
    if (onlyNeedle) repaint (draw::tunerStrip (view_.area)); else repaint();
}

//==============================================================================
InputPanel::InputPanel (GuitarModel& m, juce::RangedAudioParameter& p) : model_ (m), gain_ (p, [] (float) {})
{
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    close_.onClick = [this] { cancel(); };
    again_.onClick = [this] { start(); };
    addAndMakeVisible (close_);
    addChildComponent (again_);
    setSize (width, height);
}

void InputPanel::resized()
{
    view_.area = getLocalBounds().toFloat();
    auto row = getLocalBounds().reduced (18, 10).removeFromBottom (28);
    close_.setBounds (row.removeFromRight (juce::jmax (72, close_.idealWidth())));
    row.removeFromRight (8);
    again_.setBounds (row.removeFromRight (again_.idealWidth()));
}

void InputPanel::paint (juce::Graphics& g) { draw::step (g, view_); }

void InputPanel::show (Shows s, const juce::String& title, const juce::String& words)
{
    const bool same = shows_ == s && view_.title == title && view_.words == words;
    shows_ = s;
    view_.title = title;
    view_.words = words;
    if (s != Shows::Listening) view_.progress.reset();
    close_.setButtonText (s == Shows::Listening ? "Cancel" : "Close");
    again_.setVisible (s == Shows::Unheard);
    resized();
    setTitle (title);
    setDescription (words);
    setVisible (s != Shows::Nothing);
    repaint();
    if (! same && s != Shows::Nothing) juce::AccessibilityHandler::postAnnouncement (this->words(), juce::AccessibilityHandler::AnnouncementPriority::high);
}

void InputPanel::start()
{
    model_.inputStep().start();
    blocks_ = model_.blocks();
    still_ = 0;
    view_.progress = 0.0f;
    show (Shows::Listening, "Play hard for five seconds", "Strum all the strings as hard as you ever will");
    startTimerHz (25);
}

void InputPanel::cancel()
{
    stopTimer();
    if (shows_ == Shows::Listening) model_.inputStep().cancel();
    show (Shows::Nothing, {}, {});
}

void InputPanel::update (double seconds)
{
    if (shows_ == Shows::Done)
    {
        if ((left_ -= seconds) <= 0) cancel();
        return;
    }
    if (shows_ != Shows::Listening) return;

    auto& step = model_.inputStep();
    const auto state = step.state();
    still_ = std::exchange (blocks_, model_.blocks()) == blocks_ ? still_ + seconds : 0;
    if (state == InputStep::State::Done)
    {
        const float to = step.gainDb();
        gain_.setValueAsCompleteGesture (to);
        left_ = 6;
        const bool far = std::abs (to) > static_cast<float> (InputStep::kMostDb) - 0.05f;
        show (Shows::Done, "Input is set to " + juce::String (to, 1) + " dB",
              far ? "That is as far as it goes. Change the gain on your audio interface too" : "Do this again when you change guitars");
        return;
    }
    if (state != InputStep::State::Listening || still_ > kPatience)
    {
        step.cancel();
        stopTimer();
        show (Shows::Unheard, "No guitar was heard", model_.isApp() ? "Check the cable and Audio settings. Nothing was changed" : "Check the cable and the input of this track. Nothing was changed");
        return;
    }
    if (still_ > 2) show (Shows::Listening, "Waiting for sound", model_.isApp() ? "No audio device is running. Look in Audio settings" : "Your host is not sending any. Press play or turn on monitoring");
    else if (still_ <= 0) show (Shows::Listening, "Play hard for five seconds", "Strum all the strings as hard as you ever will");
    if (const float p = step.progress(); ! juce::exactlyEqual (view_.progress.value_or (0.0f), p)) { view_.progress = p; repaint (0, 60, getWidth(), 28); }
}

} // namespace poljin::ui
