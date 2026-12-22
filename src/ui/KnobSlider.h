#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** The rotary knob every control uses. Drag up or right to turn it; hold Shift for ten times
    finer control (at any time during the drag, without a jump). The wheel moves it in 1 %
    steps, 0.1 % with Shift. Double-click or Alt-click resets it. Click the number to type a value. */
class KnobSlider final : public juce::Slider
{
public:
    KnobSlider() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow) { setRepaintsOnMouseActivity (true); }

    static constexpr double pixelsForFullTurn = 250.0, fineFactor = 0.1, wheelStep = 0.01;

    void mouseDown (const juce::MouseEvent& e) override
    {
        // Right-clicks belong to the host's parameter menu.
        if (! isEnabled() || e.mods.isPopupMenu())
            return;
        if (e.mods.isAltDown() && isDoubleClickReturnEnabled())
        {
            const ScopedDragNotification resetGesture (*this);
            setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
            return;
        }
        gesture = std::make_unique<ScopedDragNotification> (*this);
        position = valueToProportionOfLength (getValue());
        lastDrag = e.position;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (gesture == nullptr)
            return;
        const auto moved = e.position - lastDrag;
        lastDrag = e.position;
        turn (((double) moved.x - (double) moved.y) / pixelsForFullTurn * (e.mods.isShiftDown() ? fineFactor : 1.0));
    }

    void mouseUp (const juce::MouseEvent&) override { gesture.reset(); }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! isEnabled() || e.mods.isPopupMenu() || ! isDoubleClickReturnEnabled())
            return;
        setValue (getDoubleClickReturnValue(), juce::sendNotificationSync); // inside the second click's gesture
        position = valueToProportionOfLength (getValue());
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (! isEnabled() || gesture != nullptr || wheel.isInertial)
            return;
        // Some systems turn Shift + wheel into sideways scrolling.
        double delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
        if (wheel.isReversed)
            delta = -delta;
        if (juce::exactlyEqual (delta, 0.0))
            return;
        const double steps = wheel.isSmooth ? delta * 8.0 : (delta > 0.0 ? 1.0 : -1.0);
        const ScopedDragNotification wheelGesture (*this);
        if (getInterval() > 0.0 && ! wheel.isSmooth)
        {
            setValue (getValue() + steps * getInterval(), juce::sendNotificationSync);
            return;
        }
        if (! juce::approximatelyEqual (getNormalisableRange().snapToLegalValue (proportionOfLengthToValue (position)), getValue()))
            position = valueToProportionOfLength (getValue());
        turn (steps * wheelStep * (e.mods.isShiftDown() ? fineFactor : 1.0));
    }

private:
    void turn (double delta)
    {
        // Kept unrounded between moves, so slow drags add up on controls that move in steps.
        position = juce::jlimit (0.0, 1.0, position + delta);
        setValue (proportionOfLengthToValue (position), juce::sendNotificationSync);
    }

    std::unique_ptr<ScopedDragNotification> gesture;
    double position = 0.0;
    juce::Point<float> lastDrag;
};

} // namespace afax
