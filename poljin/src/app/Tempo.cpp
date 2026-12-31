#include "Tempo.h"
#include <cmath>

namespace poljin::app {

using juce::KeyPress;

double Tempo::sane (double bpm) noexcept
{
    if (! std::isfinite (bpm) || bpm <= 0) return usual;
    return std::round (juce::jlimit (slowest, fastest, bpm) * 10) / 10;
}

juce::String Tempo::shown (double bpm)
{
    const int tenths = juce::roundToInt (bpm * 10);
    return juce::String (tenths / 10) + (tenths % 10 != 0 ? "." + juce::String (tenths % 10) : juce::String());
}

std::optional<double> Tempo::typed (const juce::String& s)
{
    const double bpm = s.trim().replaceCharacter (',', '.').getDoubleValue();
    if (! std::isfinite (bpm) || bpm <= 0) return {};
    return sane (bpm);
}

std::optional<double> Taps::tap (double ms) noexcept
{
    if (count_ > 0 && (ms - at_[count_ - 1] > pause || ms < at_[count_ - 1])) count_ = 0;
    if (count_ > 0 && ms - at_[count_ - 1] < 100) return {}; // one finger that bounced
    if (count_ == most)
    {
        std::move (at_.begin() + 1, at_.end(), at_.begin());
        --count_;
    }
    at_[count_++] = ms;
    if (count_ < 2) return {};
    return Tempo::sane (std::round (60000.0 * static_cast<double> (count_ - 1) / (at_[count_ - 1] - at_[0])));
}

//==============================================================================
TempoBox::TempoBox() : Slider (RotaryVerticalDrag, NoTextBox)
{
    setTitle ("Tempo");
    setHelpText ("The tempo of the pedals that keep time. Type it, drag it, or use the arrow keys");
    setRange (Tempo::slowest, Tempo::fastest, 0.1);
    textFromValueFunction = [] (double v) { return Tempo::shown (v) + " beats per minute"; };
    valueFromTextFunction = [this] (const juce::String& s) { return Tempo::typed (s).value_or (getValue()); };
    setValue (Tempo::usual, juce::dontSendNotification);
    setPopupMenuEnabled (false);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    addChildComponent (field_);
    field_.setJustification (juce::Justification::centred);
    field_.setIndents (2, 0);
    field_.setInputRestrictions (6, "0123456789.,");
    field_.onReturnKey = [this] { typed (true); };
    field_.onEscapeKey = [this] { typed (false); };
    field_.onKey = [this] (const KeyPress& k)
    {
        if (k.getKeyCode() != KeyPress::returnKey && k.getKeyCode() != KeyPress::escapeKey) return false;
        typed (k.getKeyCode() == KeyPress::returnKey);
        return true;
    };
    field_.onFocusLost = [this] { typed (true); };
}

void TempoBox::resized()
{
    Slider::resized();
    field_.setBounds (getLocalBounds());
}

void TempoBox::paint (juce::Graphics& g)
{
    if (isTyping()) return;
    const auto area = getLocalBounds().toFloat();
    const bool keys = hasKeyboardFocus (false);
    g.setColour (held_ ? ui::colours::raised : ui::colours::felt);
    g.fillRoundedRectangle (area.reduced (0.75f), 4);
    g.setColour (held_ || isMouseOver() ? ui::colours::light : ui::colours::edge);
    g.drawRoundedRectangle (area.reduced (0.75f), 4, 1.2f);
    ui::write (g, Tempo::shown (getValue()) + " BPM", area, ui::font (13, true), ui::colours::light, juce::Justification::centred);
    if (keys) ui::drawFocusRing (g, area, 4, ui::colours::light);
}

void TempoBox::type (const juce::String& start)
{
    field_.setText (start.isEmpty() ? Tempo::shown (getValue()) : start, false);
    field_.setVisible (true);
    if (field_.isShowing()) field_.grabKeyboardFocus();
    if (start.isEmpty()) field_.selectAll(); else field_.moveCaretToEnd();
    repaint();
}

/** Hiding the field takes the keys from it, which comes here again: then it is hidden already. */
void TempoBox::typed (bool take)
{
    if (! isTyping()) return;
    const auto bpm = Tempo::typed (field_.getText());
    const bool keys = field_.hasKeyboardFocus (true);
    field_.setVisible (false);
    if (keys && isShowing()) grabKeyboardFocus();
    if (take && bpm) go (*bpm);
    repaint();
}

void TempoBox::moveBy (double by, bool fine) { go (fine ? getValue() + 0.1 * by : std::round (getValue() + by)); }

void TempoBox::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    held_ = true;
    moved_ = false;
    last_ = e.position;
    exact_ = getValue();
    repaint();
}

void TempoBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! held_ || (! moved_ && e.getOffsetFromDragStart().getDistanceFromOrigin() < 3)) return;
    moved_ = true;
    const auto by = e.position - last_;
    last_ = e.position;
    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    exact_ = juce::jlimit (Tempo::slowest, Tempo::fastest, exact_ + (by.x - by.y) / (fine ? 20.0 : 2.0));
    go (fine ? exact_ : std::round (exact_));
}

void TempoBox::mouseUp (const juce::MouseEvent&)
{
    if (! std::exchange (held_, false)) return;
    if (! moved_) type();
    repaint();
}

void TempoBox::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (held_ || isTyping() || wheel.isInertial) return;
    const float turn = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
    if (juce::exactlyEqual (turn, 0.0f)) return;
    // A notch of a wheel is one step. A touchpad moves as far as the fingers do.
    exact_ = wheel.isSmooth ? juce::jlimit (-1.0, 1.0, exact_) + turn * 25.0 : turn > 0 ? 1.0 : -1.0;
    const double steps = std::trunc (exact_);
    exact_ -= steps;
    if (std::abs (steps) > 0) moveBy (wheel.isReversed ? -steps : steps, e.mods.isShiftDown() || e.mods.isCommandDown());
}

bool TempoBox::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()) return false;
    if (isTyping()) return ! key.isKeyCode (KeyPress::tabKey);
    if (held_) return true;
    const bool fine = mods.isShiftDown();
    const int k = key.getKeyCode();
    if (k == KeyPress::upKey || k == KeyPress::rightKey) moveBy (1, fine);
    else if (k == KeyPress::downKey || k == KeyPress::leftKey) moveBy (-1, fine);
    else if (k == KeyPress::pageUpKey) moveBy (10, false);
    else if (k == KeyPress::pageDownKey) moveBy (-10, false);
    else if (k == KeyPress::homeKey) go (Tempo::slowest);
    else if (k == KeyPress::endKey) go (Tempo::fastest);
    else if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) go (Tempo::usual);
    else if (k == KeyPress::returnKey) type();
    else if (const auto c = key.getTextCharacter(); c >= '0' && c <= '9') type (juce::String::charToString (c));
    else return false;
    return true;
}

//==============================================================================
TapButton::TapButton() : Button ("Tap")
{
    setTitle ("Tap tempo");
    setHelpText ("Click it in time with the music, and it finds the tempo");
    setTriggeredOnMouseDown (true);
    setMouseClickGrabsKeyboardFocus (false);
}

void TapButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    ui::draw::button (g, getLocalBounds().toFloat(), "Tap", isEnabled(), over, down || key_, hasKeyboardFocus (false));
}

void TapButton::clicked()
{
    if (const auto bpm = taps_.tap (clock()); bpm && onTempo) onTempo (*bpm);
}

bool TapButton::keyPressed (const KeyPress& key)
{
    if (! key.isKeyCode (KeyPress::spaceKey) && ! key.isKeyCode (KeyPress::returnKey)) return false;
    if (! std::exchange (key_, true)) { clicked(); repaint(); }
    return true;
}

bool TapButton::keyStateChanged (bool)
{
    if (key_ && ! KeyPress::isKeyCurrentlyDown (KeyPress::spaceKey) && ! KeyPress::isKeyCurrentlyDown (KeyPress::returnKey)) { key_ = false; repaint(); }
    return false;
}

} // namespace poljin::app
