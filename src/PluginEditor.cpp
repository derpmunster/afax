#include "PluginEditor.h"

namespace afax
{

namespace
{
    juce::String utf8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
} // namespace

AfaxEditor::AfaxEditor (AfaxProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&theme);

    auto& state = processor.getState();

    int itemId = 1;
    for (const auto& info : getAllEffects())
        effectSelector.addItem (utf8 (info.displayName) + "  -  " + utf8 (info.category), itemId++);
    effectSelector.setTitle ("Effect");
    addAndMakeVisible (effectSelector);
    effectAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, ParamIDs::effect, effectSelector);

    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, ParamIDs::bypass, bypassButton);

    setupKnob (inKnob, ParamIDs::inGain, "Input");
    setupKnob (mixKnob, ParamIDs::mix, "Mix");
    setupKnob (outKnob, ParamIDs::outGain, "Output");

    applyEffectTheme (processor.getSelectedEffect());

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);

    startTimerHz (30);
}

AfaxEditor::~AfaxEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AfaxEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setTitle (text);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible (k.slider);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getState(), paramId, k.slider);
}

void AfaxEditor::timerCallback()
{
    const auto selected = processor.getSelectedEffect();
    if (selected != shownEffect)
        applyEffectTheme (selected);
}

void AfaxEditor::applyEffectTheme (EffectId id)
{
    shownEffect = id;
    theme.setEffect (id);
    sendLookAndFeelChange();
    repaint();
}

void AfaxEditor::paint (juce::Graphics& g)
{
    const auto& pal = theme.getPalette();
    const auto& info = getEffectInfo (shownEffect);
    const float scale = (float) getWidth() / (float) baseWidth;

    g.fillAll (Theme::colour (pal.background));

    // Header band in the effect's primary colour, with a secondary stripe like a jersey.
    g.setColour (Theme::colour (pal.panel));
    g.fillRect (headerArea);
    g.setColour (Theme::colour (pal.primary));
    g.fillRect (headerArea.withTop (headerArea.getBottom() - juce::roundToInt (4 * scale)));
    g.setColour (Theme::colour (pal.secondary));
    g.fillRect (headerArea.withTop (headerArea.getBottom() - juce::roundToInt (7 * scale))
                    .withHeight (juce::roundToInt (3 * scale)));

    g.setColour (Theme::colour (pal.text));
    g.setFont (juce::FontOptions (26.0f * scale, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"),
                headerArea.reduced (juce::roundToInt (16 * scale), 0), juce::Justification::centredLeft);

    // Effect identity: big name, category, inspiration.
    auto area = effectArea.reduced (juce::roundToInt (24 * scale));
    g.setColour (Theme::colour (pal.panel));
    g.fillRoundedRectangle (area.toFloat(), 14.0f * scale);
    g.setColour (Theme::colour (pal.primary).withAlpha (0.6f));
    g.drawRoundedRectangle (area.toFloat(), 14.0f * scale, 2.0f * scale);

    auto text = area.reduced (juce::roundToInt (28 * scale));
    g.setColour (Theme::colour (pal.primary));
    g.setFont (juce::FontOptions (64.0f * scale, juce::Font::bold));
    g.drawText (utf8 (info.displayName), text.removeFromTop (juce::roundToInt (80 * scale)),
                juce::Justification::centredLeft);
    g.setColour (Theme::colour (pal.text));
    g.setFont (juce::FontOptions (22.0f * scale));
    g.drawText (utf8 (info.category), text.removeFromTop (juce::roundToInt (32 * scale)),
                juce::Justification::centredLeft);
    g.setColour (Theme::colour (pal.text).withAlpha (0.6f));
    g.setFont (juce::FontOptions (15.0f * scale));
    g.drawText ("Look inspired by " + utf8 (info.inspiration) + "  |  DSP coming soon (pass-through)",
                text.removeFromTop (juce::roundToInt (24 * scale)), juce::Justification::centredLeft);

    g.setColour (Theme::colour (pal.accent));
    g.fillEllipse (juce::Rectangle<float> (10.0f * scale, 10.0f * scale)
                       .withCentre ({ (float) area.getRight() - 24.0f * scale, (float) area.getY() + 24.0f * scale }));

    g.setColour (Theme::colour (pal.text).withAlpha (0.35f));
    g.setFont (juce::FontOptions (11.0f * scale));
    g.drawText ("v" AFAX_VERSION_STRING "  |  Not affiliated with any hockey club, Liiga or the Finnish Ice Hockey Association.",
                footerArea.removeFromBottom (juce::roundToInt (18 * scale)).reduced (juce::roundToInt (12 * scale), 0),
                juce::Justification::centredLeft);
}

void AfaxEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    auto r = getLocalBounds();

    headerArea = r.removeFromTop (juce::roundToInt (64 * scale));
    footerArea = r.removeFromBottom (juce::roundToInt (170 * scale));
    effectArea = r;

    auto header = headerArea.reduced (juce::roundToInt (14 * scale), juce::roundToInt (14 * scale));
    bypassButton.setBounds (header.removeFromRight (juce::roundToInt (100 * scale)));
    header.removeFromRight (juce::roundToInt (12 * scale));
    effectSelector.setBounds (header.removeFromRight (juce::roundToInt (320 * scale)));

    auto knobs = footerArea.reduced (juce::roundToInt (24 * scale), 0).withTrimmedBottom (juce::roundToInt (20 * scale));
    const int knobWidth = juce::roundToInt (120 * scale);
    auto place = [&] (Knob& k, juce::Rectangle<int> b)
    {
        k.label.setBounds (b.removeFromTop (juce::roundToInt (20 * scale)));
        k.slider.setBounds (b);
    };
    place (inKnob, knobs.removeFromLeft (knobWidth));
    place (outKnob, knobs.removeFromRight (knobWidth));
    place (mixKnob, knobs.removeFromRight (knobWidth));
}

} // namespace afax
