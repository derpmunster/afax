#include "FocusBar.h"
#include "effects/ControlHelp.h"

namespace afax
{

FocusBar::FocusBar (AfaxProcessor& processor)
{
    auto& state = processor.getState();
    auto describe = [] (juce::Component& c, const char* id, const char* name)
    {
        c.getProperties().set (paramIdProperty, id);
        c.setTitle (name);
    };
    auto knob = [&] (Knob& k, const char* id, const char* name)
    {
        describe (k.slider, id, name);
        k.slider.setTooltip (controlHelp (id));
        k.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 20);
        k.slider.getProperties().set (Theme::knobSize, 34.0f);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<State::SliderAttachment> (state, id, k.slider);
    };
    knob (low, ParamIDs::focusLow, "Focus low");
    knob (high, ParamIDs::focusHigh, "Focus high");

    auto menu = [&] (Menu& m, const char* id, const char* name)
    {
        describe (m.box, id, name);
        m.box.setTooltip (controlHelp (id));
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
            m.box.addItemList (c->choices, 1);
        addAndMakeVisible (m.box);
        m.attachment = std::make_unique<State::ComboBoxAttachment> (state, id, m.box);
    };
    menu (part, ParamIDs::focusPart, "Focus channels");
    menu (when, ParamIDs::focusWhen, "Focus on");

    describe (listen, ParamIDs::focusListen, "Focus listen");
    listen.setClickingTogglesState (true);
    listen.setTooltip (controlHelp (ParamIDs::focusListen));
    addAndMakeVisible (listen);
    listenAttachment = std::make_unique<State::ButtonAttachment> (state, ParamIDs::focusListen, listen);
}

void FocusBar::paint (juce::Graphics& g)
{
    g.fillAll (findColour (Theme::fieldId));
    g.setColour (findColour (Theme::inkId));
    g.setFont (type::semibold (type::label));
    g.drawText ("Focus", titleArea, juce::Justification::centredLeft);
    g.setColour (findColour (Theme::quietId));
    g.setFont (type::medium (type::label));
    g.drawText ("From", low.caption, juce::Justification::centredRight);
    g.drawText ("To", high.caption, juce::Justification::centredRight);
    g.drawText ("Channels", part.caption, juce::Justification::centredRight);
    g.drawText ("On", when.caption, juce::Justification::centredRight);
}

void FocusBar::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    titleArea = r.removeFromLeft (58);
    auto place = [&r] (juce::Component& c, juce::Rectangle<int>& caption, int captionWidth, int width, int h)
    {
        caption = r.removeFromLeft (captionWidth);
        r.removeFromLeft (8);
        c.setBounds (r.removeFromLeft (width).withSizeKeepingCentre (width, h));
        r.removeFromLeft (10);
    };
    place (low.slider, low.caption, 32, 108, 38);
    place (high.slider, high.caption, 18, 108, 38);
    place (part.box, part.caption, 56, 104, 28);
    place (when.box, when.caption, 20, 118, 28);
    listen.setBounds (r.removeFromRight (74).withSizeKeepingCentre (74, 28));
}

} // namespace afax
