#include "PluginEditor.h"
#include "ui/HockeyArt.h"

namespace afax
{

namespace
{
    juce::String utf8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
    // JUCE's toUpperCase depends on the C locale; handle Finnish letters explicitly.
    juce::String upper (juce::String t)
    {
        return t.toUpperCase()
            .replace (juce::String::fromUTF8 ("\xc3\xa4"), juce::String::fromUTF8 ("\xc3\x84"))
            .replace (juce::String::fromUTF8 ("\xc3\xb6"), juce::String::fromUTF8 ("\xc3\x96"))
            .replace (juce::String::fromUTF8 ("\xc3\xa5"), juce::String::fromUTF8 ("\xc3\x85"));
    }
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
} // namespace

AfaxEditor::AfaxEditor (AfaxProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&theme);

    auto& state = processor.getState();

    int itemId = 1;
    for (const auto& info : getAllEffects())
        effectSelector.addItem (hockey::jerseyLabel (info.id) + "  " + utf8 (getFullDisplayName (info.id)), itemId++);
    effectSelector.setTitle ("Effect");
    addAndMakeVisible (effectSelector);
    effectAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, ParamIDs::effect, effectSelector);

    deltaButton.setClickingTogglesState (true);
    deltaButton.setTooltip ("Delta: hear only what the effect adds or removes");
    addAndMakeVisible (deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, ParamIDs::delta, deltaButton);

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
    const bool bypassed = processor.getState().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
    if (selected != shownEffect)
        applyEffectTheme (selected);
    else if (bypassed != shownBypassed)
        repaint();
    shownBypassed = bypassed;

    // Meters: take the peak since the last tick, fall back at ~24 dB/s.
    auto& m = processor.getMeters();
    for (int ch = 0; ch < 2; ++ch)
    {
        auto update = [] (float& shownDb, std::atomic<float>& peak)
        {
            const float db = juce::Decibels::gainToDecibels (peak.exchange (0.0f), -100.0f);
            shownDb = juce::jmax (db, shownDb - 0.8f);
        };
        update (inLevelDb[ch], m.inPeak[ch]);
        update (outLevelDb[ch], m.outPeak[ch]);
    }
    repaint (inMeterArea);
    repaint (outMeterArea);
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
    const float s = (float) getWidth() / (float) baseWidth;
    const bool active = processor.getState().getRawParameterValue (ParamIDs::bypass)->load() < 0.5f;

    // Arena backdrop: dark stands fading up into the roof.
    juce::ColourGradient arena (Theme::colour (pal.background).brighter (0.08f), 0.0f, (float) effectArea.getY(),
                                Theme::colour (pal.background).darker (0.6f), 0.0f, 0.0f, false);
    g.setGradientFill (arena);
    g.fillAll();

    // Crowd: faint rows of dots in the stands behind the rink.
    {
        juce::Random rng (42);
        auto stands = effectArea.toFloat();
        for (float y = stands.getY() + 6.0f * s; y < stands.getBottom(); y += 9.0f * s)
            for (float x = stands.getX() + 4.0f * s; x < stands.getRight(); x += 9.0f * s)
            {
                const float a = 0.03f + rng.nextFloat() * 0.05f;
                g.setColour ((rng.nextFloat() < 0.5f ? Theme::colour (pal.primary) : Theme::colour (pal.text)).withAlpha (a));
                g.fillEllipse (x, y, 3.0f * s, 3.0f * s);
            }
    }

    // Header: jersey-style band.
    g.setColour (Theme::colour (pal.panel));
    g.fillRect (headerArea);
    hockey::drawJerseyStripes (g, headerArea.toFloat(), pal, s);

    auto logo = logoArea;
    hockey::drawCrossedSticks (g, logo.removeFromLeft (logoArea.getHeight()).reduced (2.0f * s),
                               Theme::colour (pal.text).withAlpha (0.9f), Theme::colour (pal.primary));
    g.setColour (Theme::colour (pal.text));
    g.setFont (juce::FontOptions (28.0f * s, juce::Font::bold | juce::Font::italic));
    g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), logo.translated (8.0f * s, 0.0f),
                juce::Justification::centredLeft);

    hockey::drawGoalLamp (g, lampArea, active, s);

    // Rink with the effect at centre ice.
    auto rink = effectArea.toFloat().reduced (22.0f * s, 0.0f).withTrimmedTop (44.0f * s).withTrimmedBottom (8.0f * s);
    hockey::drawRink (g, rink, pal, s);

    const auto jumbo = juce::Rectangle<float> (300.0f * s, 58.0f * s).withCentre ({ rink.getCentreX(), rink.getY() - 2.0f * s });
    hockey::drawJumbotron (g, jumbo, pal, s,
                           hockey::jerseyLabel (shownEffect) + "  " + upper (utf8 (info.displayName)),
                           active ? "ON ICE" : "IN THE PENALTY BOX (BYPASSED)");

    auto centre = rink.withSizeKeepingCentre (rink.getWidth() * 0.6f, 130.0f * s).translated (0.0f, 6.0f * s);
    auto nameArea = centre.removeFromTop (78.0f * s);
    g.setFont (juce::FontOptions (64.0f * s, juce::Font::bold | juce::Font::italic));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawText (utf8 (info.displayName), nameArea.translated (3.0f * s, 3.0f * s), juce::Justification::centred);
    g.setColour (Theme::colour (pal.primary).brighter (0.25f));
    g.drawText (utf8 (info.displayName), nameArea, juce::Justification::centred);

    g.setFont (juce::FontOptions (22.0f * s, juce::Font::bold));
    g.setColour (Theme::colour (pal.text));
    g.drawText ("(" + utf8 (info.category) + ")", centre.removeFromTop (30.0f * s), juce::Justification::centred);

    g.setColour (Theme::colour (pal.text).withAlpha (0.7f));
    g.setFont (juce::FontOptions (13.0f * s));
    g.drawText ("Look inspired by " + utf8 (info.inspiration) + "   |   DSP coming soon (pass-through)",
                rink.withTrimmedBottom (18.0f * s).removeFromBottom (20.0f * s), juce::Justification::centred);

    // Boards along the bottom, where the controls sit.
    hockey::drawBoards (g, footerArea.toFloat(), pal, s);

    g.setColour (Theme::colour (pal.text).withAlpha (0.4f));
    g.setFont (juce::FontOptions (11.0f * s));
    g.drawText ("v" AFAX_VERSION_STRING "  |  Not affiliated with any hockey club, Liiga or the Finnish Ice Hockey Association.",
                footerArea.withTrimmedBottom (2.0f * s).removeFromBottom (juce::roundToInt (18 * s)).reduced (juce::roundToInt (12 * s), 0),
                juce::Justification::centredLeft);

    drawMeter (g, inMeterArea, inLevelDb);
    drawMeter (g, outMeterArea, outLevelDb);
}

void AfaxEditor::drawMeter (juce::Graphics& g, juce::Rectangle<int> area, const float* levelsDb)
{
    // Neutral green/amber/red in every theme, so a red team colour never reads as clipping.
    auto r = area.toFloat();
    const float gap = r.getWidth() * 0.2f;
    const float barW = (r.getWidth() - gap) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (r.getX() + (float) ch * (barW + gap), r.getY(), barW, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (bar, 2.0f);

        const float norm = juce::jlimit (0.0f, 1.0f, (levelsDb[ch] + 60.0f) / 66.0f); // -60..+6 dB
        auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * norm);
        juce::ColourGradient grad (juce::Colour (0xff35d07f), bar.getX(), bar.getBottom(),
                                   juce::Colour (0xffff3b30), bar.getX(), bar.getY(), false);
        grad.addColour (54.0 / 66.0, juce::Colour (0xffffc23a)); // -6 dB
        g.setGradientFill (grad);
        g.fillRoundedRectangle (fill, 2.0f);

        if (levelsDb[ch] > 0.0f)
        {
            g.setColour (juce::Colour (0xffff3b30));
            g.fillRect (bar.withHeight (3.0f));
        }
    }
}

void AfaxEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    auto r = getLocalBounds();

    headerArea = r.removeFromTop (juce::roundToInt (70 * s));
    footerArea = r.removeFromBottom (juce::roundToInt (170 * s));
    effectArea = r;

    auto header = headerArea.withTrimmedBottom (juce::roundToInt (12 * s)).reduced (juce::roundToInt (14 * s), juce::roundToInt (10 * s));
    logoArea = header.removeFromLeft (juce::roundToInt (170 * s)).toFloat();
    bypassButton.setBounds (header.removeFromRight (juce::roundToInt (96 * s)));
    header.removeFromRight (juce::roundToInt (8 * s));
    lampArea = header.removeFromRight (juce::roundToInt (26 * s)).toFloat().withSizeKeepingCentre (22.0f * s, 34.0f * s);
    header.removeFromRight (juce::roundToInt (14 * s));
    effectSelector.setBounds (header.removeFromRight (juce::roundToInt (340 * s)));

    auto knobs = footerArea.reduced (juce::roundToInt (40 * s), 0)
                     .withTrimmedTop (juce::roundToInt (30 * s))
                     .withTrimmedBottom (juce::roundToInt (26 * s));
    const int knobWidth = juce::roundToInt (120 * s);
    auto place = [&] (Knob& k, juce::Rectangle<int> b)
    {
        k.label.setBounds (b.removeFromTop (juce::roundToInt (18 * s)));
        k.slider.setBounds (b);
    };
    const int meterW = juce::roundToInt (16 * s);
    inMeterArea = knobs.removeFromLeft (meterW).withTrimmedTop (juce::roundToInt (18 * s)).withTrimmedBottom (juce::roundToInt (20 * s));
    knobs.removeFromLeft (juce::roundToInt (8 * s));
    outMeterArea = knobs.removeFromRight (meterW).withTrimmedTop (juce::roundToInt (18 * s)).withTrimmedBottom (juce::roundToInt (20 * s));
    knobs.removeFromRight (juce::roundToInt (8 * s));
    place (inKnob, knobs.removeFromLeft (knobWidth));
    place (outKnob, knobs.removeFromRight (knobWidth));
    place (mixKnob, knobs.removeFromRight (knobWidth));
    deltaButton.setBounds (knobs.removeFromRight (juce::roundToInt (80 * s))
                               .withSizeKeepingCentre (juce::roundToInt (70 * s), juce::roundToInt (28 * s)));
}

} // namespace afax
