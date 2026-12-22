#include "FocusBar.h"
#include "effects/ControlHelp.h"

namespace afax
{

FocusBar::FocusBar (AfaxProcessor& processor)
{
    auto& state = processor.getState();
    title.setText ("Focus");
    addAndMakeVisible (title);

    auto describe = [] (juce::Component& c, const char* id, const char* name)
    {
        c.getProperties().set (paramIdProperty, id);
        c.setTitle (name);
    };
    auto knob = [&] (Knob& k, const char* id, const char* name)
    {
        describe (k.slider, id, name);
        k.slider.setTooltip (controlHelp (id));
        k.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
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
    g.setColour (findColour (juce::TextButton::buttonColourId).withAlpha (0.55f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (findColour (juce::Label::textColourId).withAlpha (0.85f));
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("From", low.caption, juce::Justification::centredRight);
    g.drawText ("To", high.caption, juce::Justification::centredRight);
    g.drawText ("Channels", part.caption, juce::Justification::centredRight);
    g.drawText ("On", when.caption, juce::Justification::centredRight);
}

void FocusBar::resized()
{
    auto r = getLocalBounds().reduced (10, 2);
    title.setBounds (r.removeFromLeft (70).withSizeKeepingCentre (70, 20));
    auto place = [&r] (juce::Component& c, juce::Rectangle<int>& caption, int captionWidth, int width, int h)
    {
        caption = r.removeFromLeft (captionWidth);
        r.removeFromLeft (5);
        c.setBounds (r.removeFromLeft (width).withSizeKeepingCentre (width, h));
    };
    place (low.slider, low.caption, 42, 108, r.getHeight());
    place (high.slider, high.caption, 28, 108, r.getHeight());
    place (part.box, part.caption, 70, 92, 26);
    place (when.box, when.caption, 30, 112, 26);
    listen.setBounds (r.removeFromRight (88).withSizeKeepingCentre (88, 26));
}

} // namespace afax
