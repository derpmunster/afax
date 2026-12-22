#include "MotionBar.h"
#include "effects/ControlHelp.h"

namespace afax
{

MotionBar::MotionBar (AfaxProcessor& p, EffectId id) : processor (p), effect (id)
{
    auto& state = processor.getState();
    auto describe = [this] (juce::Component& c, const char* paramId, const char* name)
    {
        c.getProperties().set (paramIdProperty, paramId);
        c.setTitle (name);
        if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (&c))
            tip->setTooltip (controlHelp (paramId));
        addAndMakeVisible (c);
    };

    // The controls Motion can move, in the order and groups of the Advanced view.
    describe (target, ParamIDs::motionTarget, "Motion control");
    auto& fx = processor.getEffectHost().get ((int) effect);
    juce::String group;
    for (const auto& spec : fx.getUiParams())
        for (int i = 0; i < fx.getNumControls(); ++i)
            if (fx.getControlId (i) == spec.id && processor.getMovement().canMove ((int) effect, i))
            {
                if (spec.group != group)
                    target.addSectionHeading (sentenceCase (spec.group));
                group = spec.group;
                target.addItem (sentenceCase (spec.label), i + 1);
            }
    target.onChange = [this]
    {
        const int control = target.getSelectedId() - 1;
        if (control < 0 || control == processor.getMovement().getTarget ((int) effect))
            return;
        auto* param = processor.getState().getParameter (ParamIDs::motionTarget);
        const UndoHistory::ScopedGroup undoGroup (processor.getUndo(), "Motion control");
        UndoHistory::setAsGesture (*param, param->convertTo0to1 ((float) Movement::targetFor (processor.getEffectHost().get ((int) effect).getControlId (control))));
    };

    auto menu = [&] (Menu& m, const char* paramId, const char* name)
    {
        describe (m.box, paramId, name);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
            m.box.addItemList (c->choices, 1);
        m.attachment = std::make_unique<State::ComboBoxAttachment> (state, paramId, m.box);
    };
    menu (source, ParamIDs::motionSource, "Motion source");
    menu (note, ParamIDs::motionNote, "Motion length");
    menu (shape, ParamIDs::motionShape, "Motion shape");

    auto knob = [&] (Knob& k, const char* paramId, const char* name)
    {
        describe (k.slider, paramId, name);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
        k.slider.getProperties().set (Theme::knobSize, 34.0f);
        k.attachment = std::make_unique<State::SliderAttachment> (state, paramId, k.slider);
    };
    knob (depth, ParamIDs::motionDepth, "Motion depth");
    knob (speed, ParamIDs::motionSpeed, "Motion speed");
    refresh();
}

void MotionBar::refresh()
{
    const int control = processor.getMovement().getTarget ((int) effect);
    if (target.getSelectedId() != control + 1 && ! target.isPopupActive())
        target.setSelectedId (control + 1, juce::dontSendNotification);

    const int now = source.box.getSelectedItemIndex();
    if (now == shownSource)
        return;
    shownSource = now;
    note.box.setVisible (now == Movement::lfo);
    shape.box.setVisible (now == Movement::lfo);
    speed.slider.setVisible (now != Movement::lfo);
    repaint();
}

void MotionBar::paint (juce::Graphics& g)
{
    g.fillAll (findColour (Theme::fieldId));
    g.setColour (findColour (Theme::inkId));
    g.setFont (type::semibold (type::label));
    g.drawText ("Motion", titleArea, juce::Justification::centredLeft);
    g.setColour (findColour (Theme::quietId));
    g.setFont (type::medium (type::label));
    g.drawText ("Moves", targetCaption, juce::Justification::centredRight);
    g.drawText ("With", source.caption, juce::Justification::centredRight);
    g.drawText ("Depth", depth.caption, juce::Justification::centredRight);
    if (speed.slider.isVisible())
        g.drawText ("Fall", speed.caption, juce::Justification::centredRight);
}

void MotionBar::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    titleArea = r.removeFromLeft (58);
    auto place = [&r] (juce::Component& c, juce::Rectangle<int>* caption, int captionWidth, int width, int h, int gap = 10)
    {
        if (caption != nullptr)
        {
            *caption = r.removeFromLeft (captionWidth);
            r.removeFromLeft (8);
        }
        c.setBounds (r.removeFromLeft (width).withSizeKeepingCentre (width, h));
        r.removeFromLeft (gap);
    };
    place (target, &targetCaption, 38, 162, 28);
    place (source.box, &source.caption, 28, 112, 28);
    place (depth.slider, &depth.caption, 36, 100, 38);
    auto rest = r;
    place (note.box, nullptr, 0, 78, 28, 8);
    shape.box.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
    r = rest;
    place (speed.slider, &speed.caption, 30, 110, 38);
}

} // namespace afax
