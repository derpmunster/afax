// From Takatalvi's ui/Controls.cpp at 38f3e2b, changed for Poljin.
#include "Controls.h"
#include <algorithm>
#include <cmath>

namespace poljin::ui {

Ground groundOf (const juce::Component& c)
{
    const auto* on = c.findParentComponentOfClass<Grounded>();
    return on != nullptr ? on->ground() : Ground();
}

juce::RangedAudioParameter* findParameter (const juce::AudioProcessor& p, juce::StringRef id)
{
    for (auto* each : p.getParameters())
        if (auto* own = dynamic_cast<juce::RangedAudioParameter*> (each); own != nullptr && own->paramID == id) return own;
    return nullptr;
}

namespace {

/** At the mouse, or at the control if the keyboard asked for it. */
void showMenu (juce::Component& control, std::optional<juce::Point<int>> mouse, juce::RangedAudioParameter& parameter, std::function<void()> reset)
{
    std::unique_ptr<juce::HostProvidedContextMenu> hosts;
    auto* editor = control.findParentComponentOfClass<juce::AudioProcessorEditor>();
    if (editor != nullptr)
        if (auto* host = editor->getHostContext())
            hosts = host->getContextMenuForParameter (&parameter);

    const auto* more = dynamic_cast<Knob*> (&control);
    if (hosts != nullptr && (more == nullptr || ! more->own))
    {
        hosts->showNativeMenu (editor->getLocalPoint (&control, mouse.value_or (control.getLocalBounds().getCentre())));
        return;
    }
    auto menu = parameterMenu (control, parameter, std::move (reset), hosts.get());
    menu.setLookAndFeel (&control.getLookAndFeel());
    const auto options = juce::PopupMenu::Options().withDeletionCheck (control);
    menu.showMenuAsync (mouse ? options.withMousePosition() : options.withTargetComponent (control));
}

} // namespace

juce::PopupMenu parameterMenu (juce::Component& control, juce::RangedAudioParameter& parameter, std::function<void()> reset, const juce::HostProvidedContextMenu* host)
{
    juce::PopupMenu menu;
    const auto* own = dynamic_cast<Knob*> (&control);
    if (host != nullptr)
    {
        menu = host->getEquivalentPopupMenu();
        menu.addSeparator();
        if (own != nullptr && own->own) own->own (menu);
    }
    else
    {
        menu.addSectionHeader (parameter.getName (64));
        if (own != nullptr && own->own) { own->own (menu); return menu; }
        const double def = parameter.convertFrom0to1 (parameter.getDefaultValue());
        auto* slider = dynamic_cast<juce::Slider*> (&control); // it may have words of its own
        menu.addItem ("Reset to " + (slider != nullptr ? slider->getTextFromValue (def) : shownValue (parameter, def)), std::move (reset));
    }
    return menu;
}

void showParameterMenu (juce::Component& control, const juce::MouseEvent& e, juce::RangedAudioParameter& parameter, std::function<void()> reset)
{
    showMenu (control, e.getEventRelativeTo (&control).getPosition(), parameter, std::move (reset));
}

bool showParameterMenu (juce::Component& control, const juce::KeyPress& key, juce::RangedAudioParameter& parameter, std::function<void()> reset)
{
    if (key != juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0))
        return false;
    showMenu (control, {}, parameter, std::move (reset));
    return true;
}

//==============================================================================
juce::String shownValue (const juce::RangedAudioParameter& p, double value)
{
    const auto& range = p.getNormalisableRange();
    if (! p.isDiscrete() && juce::exactlyEqual (range.start, 0.0f) && juce::exactlyEqual (range.end, 1.0f))
        return value > 0.9949 ? juce::String ("10") : juce::String (value * 10.0, 1);
    return (static_cast<const juce::AudioProcessorParameter&> (p).getText (p.convertTo0to1 (static_cast<float> (value)), 32) + " " + p.getLabel()).trim();
}

//==============================================================================
Knob::Knob (juce::RangedAudioParameter& p, const juce::String& name, const juce::String& spokenName, float nameHeight, float mostRing)
    : Slider (RotaryVerticalDrag, NoTextBox), parameter_ (p), name_ (name), nameHeight_ (nameHeight), mostRing_ (mostRing)
{
    setTitle (spokenName);
    setPopupMenuEnabled (false);
    setMouseClickGrabsKeyboardFocus (false);
    setRepaintsOnMouseActivity (false);
    attachment_ = std::make_unique<juce::SliderParameterAttachment> (p, *this);
    textFromValueFunction = [&p] (double v) { return shownValue (p, v); };
}

void Knob::setWords (std::function<juce::String (double)> shown, std::function<juce::String (double)> spoken)
{
    shown_ = std::move (shown);
    textFromValueFunction = [this, spoken = std::move (spoken)] (double v) { return spoken ? spoken (v) : shownValue (parameter_, v); };
    updateText();
    if (auto* handler = getAccessibilityHandler()) handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    repaint();
}

void Knob::setRest (float rest)
{
    if (std::exchange (rest_, std::optional<float> (rest)) != rest) repaint();
}

juce::Rectangle<float> Knob::ring() const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromBottom (nameHeight_ + 3.0f);
    const float d = juce::jmin (area.getWidth() - 6.0f, area.getHeight(), mostRing_);
    return area.withSizeKeepingCentre (d, d);
}

void Knob::paint (juce::Graphics& g)
{
    KnobView v { groundOf (*this), getLocalBounds().toFloat(), ring(), {}, shownText(), name_ };
    v.nameArea = v.area.withTop (v.area.getBottom() - nameHeight_ - 4.0f);
    v.nameSize = nameHeight_;
    v.part = static_cast<float> (valueToProportionOfLength (getValue()));
    // A knob with its rest in the middle fills from there.
    v.rest = rest_ ? *rest_ : parameter_.getNormalisableRange().start < 0.0f && parameter_.getNormalisableRange().end > 0.0f
                                ? static_cast<float> (valueToProportionOfLength (0.0)) : 0.0f;
    v.hasRest = rest_.has_value();
    v.dim = dim_;
    v.keys = hasKeyboardFocus (false);
    v.busy = isMouseOver (true) || isMouseButtonDown (true) || v.keys;
    draw::knob (g, v);
}

void Knob::reset()
{
    const ScopedDragNotification gesture (*this);
    setValue (parameter_.convertFrom0to1 (rest_.value_or (parameter_.getDefaultValue())), juce::sendNotificationSync);
}

void Knob::moveBy (double part)
{
    const ScopedDragNotification gesture (*this);
    setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, valueToProportionOfLength (getValue()) + part)), juce::sendNotificationSync);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showParameterMenu (*this, e, parameter_, [this] { reset(); });
        return;
    }
    held_ = std::make_unique<ScopedDragNotification> (*this);
    last_ = e.position;
    exact_ = valueToProportionOfLength (getValue());
    repaint();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (held_ == nullptr)
        return;
    const auto moved = e.position - last_;
    last_ = e.position;
    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    exact_ = juce::jlimit (0.0, 1.0, exact_ + (moved.x - moved.y) / (fine ? 2000.0 : 200.0));
    setValue (proportionOfLengthToValue (exact_), juce::sendNotificationSync);
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    held_ = nullptr;
    repaint();
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (held_ != nullptr || wheel.isInertial)
        return;
    const float turn = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
    if (juce::exactlyEqual (turn, 0.0f))
        return;
    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    // A notch of a wheel is a fixed step. A touchpad moves as far as the fingers do.
    const double step = wheel.isSmooth ? turn * 0.25 : (turn > 0 ? 0.02 : -0.02);
    moveBy ((wheel.isReversed ? -step : step) * (fine ? 0.1 : 1.0));
}

bool Knob::keyPressed (const juce::KeyPress& key)
{
    using juce::KeyPress;
    if (showParameterMenu (*this, key, parameter_, [this] { reset(); }))
        return true;
    if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown() || key.getModifiers().isAltDown())
        return false;
    if (held_ != nullptr) return true; // the hand is on it
    const double step = key.getModifiers().isShiftDown() ? 0.01 : 0.05;
    const int k = key.getKeyCode();
    if (k == KeyPress::upKey || k == KeyPress::rightKey) moveBy (step);
    else if (k == KeyPress::downKey || k == KeyPress::leftKey) moveBy (-step);
    else if (k == KeyPress::pageUpKey) moveBy (0.1);
    else if (k == KeyPress::pageDownKey) moveBy (-0.1);
    else if (k == KeyPress::homeKey) moveBy (-1);
    else if (k == KeyPress::endKey) moveBy (1);
    else if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) reset();
    else return false;
    return true;
}

//==============================================================================
Lamp::Lamp (juce::RangedAudioParameter& p, const juce::String& spokenName)
    : Button (spokenName), parameter_ (p), attachment_ (p, *this)
{
    setTitle (spokenName);
    setClickingTogglesState (true);
    setMouseClickGrabsKeyboardFocus (false);
}

void Lamp::paintButton (juce::Graphics& g, bool over, bool)
{
    draw::lamp (g, groundOf (*this), getLocalBounds().toFloat(), getToggleState(), over, hasKeyboardFocus (false));
}

void Lamp::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showParameterMenu (*this, e, parameter_, [this] { reset(); });
    else
        Button::mouseDown (e);
}

void Lamp::reset() { setToggleState (parameter_.getDefaultValue() > 0.5f, juce::sendNotificationSync); }
bool Lamp::keyPressed (const juce::KeyPress& key) { return showParameterMenu (*this, key, parameter_, [this] { reset(); }) || Button::keyPressed (key); }

void Lamp::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) Button::mouseUp (e);
}

//==============================================================================
MenuSwitch::MenuSwitch (juce::RangedAudioParameter& p, std::vector<Place> places, const juce::String& spokenName, bool alwaysList)
    : Button (spokenName), parameter_ (p), places_ (std::move (places)), spoken_ (spokenName), list_ (alwaysList || places_.size() > 3),
      attachment_ (p, [this] (float v)
      {
          // A number that is not in the list is held for something that isn't built yet: the last one before it.
          index_ = 0;
          for (std::size_t i = 0; i < places_.size(); ++i)
              if (places_[i].number <= juce::roundToInt (v)) index_ = static_cast<int> (i);
          setTitle (spoken_ + ": " + places_[static_cast<std::size_t> (index_)].name);
          repaint();
      })
{
    jassert (! places_.empty());
    setMouseClickGrabsKeyboardFocus (false);
    show = [this] (juce::PopupMenu m)
    {
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withTargetComponent (this));
    };
    attachment_.sendInitialUpdate();
}

int MenuSwitch::idealWidth (const std::vector<Place>& places, bool list)
{
    int w = 0;
    for (const auto& p : places) w = juce::jmax (w, juce::GlyphArrangement::getStringWidthInt (font (13.0f), p.name));
    return list ? w + 21 : juce::jmax (w, marksWidth (static_cast<int> (places.size()))) + 6;
}

void MenuSwitch::choose (int i)
{
    if (juce::isPositiveAndBelow (i, places_.size()))
        attachment_.setValueAsCompleteGesture (static_cast<float> (places_[static_cast<std::size_t> (i)].number));
}

juce::PopupMenu MenuSwitch::list()
{
    juce::PopupMenu m;
    for (int i = 0; i < static_cast<int> (places_.size()); ++i)
        m.addItem (places_[static_cast<std::size_t> (i)].name, true, i == index_, [safe = SafePointer<MenuSwitch> (this), i] { if (safe != nullptr) safe->choose (i); });
    if (more) more (m);
    return m;
}

void MenuSwitch::clicked()
{
    if (list_) show (list());
    else choose ((index_ + 1) % static_cast<int> (places_.size()));
}

void MenuSwitch::paintButton (juce::Graphics& g, bool over, bool down)
{
    draw::menu (g, { groundOf (*this), getLocalBounds().toFloat(), caption_, places_[static_cast<std::size_t> (index_)].name,
                       static_cast<int> (places_.size()), index_, list_, dim_, over, down, hasKeyboardFocus (false) });
}

void MenuSwitch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showParameterMenu (*this, e, parameter_, [this] { reset(); });
    else
        Button::mouseDown (e);
}

void MenuSwitch::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) Button::mouseUp (e);
}

void MenuSwitch::reset() { attachment_.setValueAsCompleteGesture (parameter_.convertFrom0to1 (parameter_.getDefaultValue())); }

bool MenuSwitch::keyPressed (const juce::KeyPress& key)
{
    if (showParameterMenu (*this, key, parameter_, [this] { reset(); })) return true;
    if (! key.getModifiers().isAnyModifierKeyDown())
    {
        if (key.isKeyCode (juce::KeyPress::upKey)) { choose (index_ - 1); return true; }
        if (key.isKeyCode (juce::KeyPress::downKey)) { choose (index_ + 1); return true; }
    }
    return Button::keyPressed (key);
}

//==============================================================================
MicControl::Axis::Axis (juce::RangedAudioParameter& p, std::function<void()> moved) : parameter (&p)
{
    setTitle (p.getName (64));
    setInterceptsMouseClicks (false, false);
    attachment = std::make_unique<juce::ParameterAttachment> (p, [this, moved = std::move (moved)] (float v)
    {
        value = parameter->convertTo0to1 (v);
        if (auto* handler = getAccessibilityHandler()) handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
        moved();
    });
}

void MicControl::Axis::move (float to)
{
    exact = juce::jlimit (0.0f, 1.0f, to);
    attachment->setValueAsPartOfGesture (parameter->convertFrom0to1 (exact));
}

void MicControl::Axis::moveBy (float d)
{
    attachment->setValueAsCompleteGesture (parameter->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, value + d)));
}

std::unique_ptr<juce::AccessibilityHandler> MicControl::Axis::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityValueInterface
    {
        explicit Value (Axis& a) : axis (a) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return axis.value; }
        juce::String getCurrentValueAsString() const override { return shownValue (*axis.parameter, axis.parameter->convertFrom0to1 (axis.value)); }
        void setValue (double v) override { axis.moveBy (static_cast<float> (v) - axis.value); }
        void setValueAsString (const juce::String& s) override { setValue (s.getDoubleValue() / 10.0); }
        AccessibleValueRange getRange() const override { return { { 0.0, 1.0 }, 0.05 }; }
        Axis& axis;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

MicControl::MicControl (juce::RangedAudioParameter& position, juce::RangedAudioParameter& distance, int number)
    : number_ (number), across_ (position, [this] { place(); }), away_ (distance, [this] { place(); })
{
    setTitle ("Mic " + juce::String (number));
    setMouseClickGrabsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setSize (size, size);
    for (auto* a : { &across_, &away_ })
    {
        addAndMakeVisible (*a);
        a->attachment->sendInitialUpdate();
    }
}

MicControl::~MicControl() { if (held_) for (auto* a : { &across_, &away_ }) a->attachment->endGesture(); }

std::unique_ptr<juce::AccessibilityHandler> MicControl::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group); }
void MicControl::resized() { for (auto* a : { &across_, &away_ }) a->setBounds (getLocalBounds()); }

void MicControl::place()
{
    setCentrePosition ((travel_.getTopLeft() + juce::Point<float> (across_.value * travel_.getWidth(), away_.value * travel_.getHeight())).roundToInt());
    if (onMove) onMove();
}

juce::String MicControl::values() const
{
    const auto shown = [] (const Axis& a) { return shownValue (*a.parameter, a.parameter->convertFrom0to1 (a.value)); };
    return "position " + shown (across_) + " from the center to the edge, distance " + shown (away_);
}

void MicControl::paint (juce::Graphics& g)
{
    const bool keys = hasKeyboardFocus (false);
    draw::mic (g, getLocalBounds().toFloat(), number_, dim_, held_ || keys || isMouseOver (true), keys);
}

void MicControl::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        // Two parameters, and a host has a menu for each.
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        for (auto* a : { &across_, &away_ })
            m.addItem (a->parameter->getName (64) + "...", [safe = SafePointer<MicControl> (this), a]
            {
                if (safe != nullptr) showMenu (*safe, {}, *a->parameter, [safe, a] { if (safe != nullptr) a->moveBy (a->parameter->getDefaultValue() - a->value); });
            });
        m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withMousePosition());
        return;
    }
    held_ = true;
    last_ = e.getEventRelativeTo (getParentComponent()).position;
    for (auto* a : { &across_, &away_ }) { a->attachment->beginGesture(); a->exact = a->value; }
    repaint();
}

void MicControl::mouseDrag (const juce::MouseEvent& e)
{
    if (! held_ || travel_.isEmpty()) return;
    const auto now = e.getEventRelativeTo (getParentComponent()).position;
    const float speed = e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.1f : 1.0f;
    const auto moved = (now - last_) * speed;
    last_ = now;
    across_.move (across_.exact + moved.x / travel_.getWidth());
    away_.move (away_.exact + moved.y / travel_.getHeight());
}

void MicControl::mouseUp (const juce::MouseEvent&)
{
    if (! std::exchange (held_, false)) return;
    for (auto* a : { &across_, &away_ }) a->attachment->endGesture();
    repaint();
}

void MicControl::reset()
{
    for (auto* a : { &across_, &away_ })
        a->attachment->setValueAsCompleteGesture (a->parameter->convertFrom0to1 (a->parameter->getDefaultValue()));
}

bool MicControl::keyPressed (const juce::KeyPress& key)
{
    using juce::KeyPress;
    if (showParameterMenu (*this, key, *across_.parameter, [this] { reset(); })) return true;
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()) return false;
    if (held_) return true;
    const float step = mods.isShiftDown() ? 0.01f : 0.05f;
    const int k = key.getKeyCode();
    if (k == KeyPress::leftKey) across_.moveBy (-step);
    else if (k == KeyPress::rightKey) across_.moveBy (step);
    else if (k == KeyPress::upKey) away_.moveBy (-step);
    else if (k == KeyPress::downKey) away_.moveBy (step);
    else if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) reset();
    else return false;
    return true;
}

//==============================================================================
int TextButton::idealWidth() const { return juce::GlyphArrangement::getStringWidthInt (font (13.0f, true), getButtonText()) + 24; }

void TextButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    draw::button (g, getLocalBounds().toFloat(), getButtonText(), isEnabled(), over, down, hasKeyboardFocus (false));
}

//==============================================================================
LevelBar::LevelBar (juce::RangedAudioParameter& p, const juce::String& name, int nameWidth, int valueWidth)
    : Slider (LinearHorizontal, NoTextBox), parameter_ (p), name_ (name), nameWidth_ (nameWidth), valueWidth_ (valueWidth)
{
    setTitle (p.getName (64));
    setPopupMenuEnabled (false);
    setMouseClickGrabsKeyboardFocus (false);
    setSliderSnapsToMousePosition (false);
    attachment_ = std::make_unique<juce::SliderParameterAttachment> (p, *this);
    textFromValueFunction = [&p] (double v) { return shownValue (p, v); };
}

juce::Rectangle<float> LevelBar::track() const
{
    const auto area = getLocalBounds().withTrimmedLeft (nameWidth_).withTrimmedRight (valueWidth_).toFloat().reduced (6.0f, 0.0f);
    return area.withSizeKeepingCentre (area.getWidth(), 4.0f);
}

void LevelBar::resized()
{
    Slider::resized();
    setMouseDragSensitivity (juce::jmax (160, juce::roundToInt (track().getWidth()))); // on a short one the hand goes farther than the handle, or no level could be hit
}

void LevelBar::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showParameterMenu (*this, e, parameter_, [this] { reset(); });
    else Slider::mouseDown (e);
}

bool LevelBar::keyPressed (const juce::KeyPress& key) { return showParameterMenu (*this, key, parameter_, [this] { reset(); }) || isMouseButtonDown() || Slider::keyPressed (key); }

void LevelBar::reset()
{
    const ScopedDragNotification gesture (*this);
    setValue (parameter_.convertFrom0to1 (parameter_.getDefaultValue()), juce::sendNotificationSync);
}

void LevelBar::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    draw::level (g, { groundOf (*this), area, area.withWidth (static_cast<float> (nameWidth_)), track(), area.withLeft (area.getRight() - static_cast<float> (valueWidth_)),
                        name_, shownValue (parameter_, getValue()), static_cast<float> (valueToProportionOfLength (getValue())), dim_, isMouseOverOrDragging(), hasKeyboardFocus (false) });
}

} // namespace poljin::ui
