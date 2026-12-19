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
    float textWidth (const juce::Font& f, const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }
} // namespace

//==============================================================================
EditorView::EditorView (AfaxProcessor& p, Theme& t) : processor (p), theme (t)
{
    setOpaque (true);
    setLookAndFeel (&theme); // children created later pick up the theme even before parenting
    auto& state = processor.getState();

    int itemId = 1;
    for (const auto& info : getAllEffects())
        effectSelector.addItem (hockey::jerseyLabel (info.id) + "  " + utf8 (getFullDisplayName (info.id)), itemId++);
    effectSelector.setTitle ("Effect");
    effectSelector.setTooltip ("Pick the effect for this instance. Only the selected effect uses CPU and memory.");
    addAndMakeVisible (effectSelector);
    effectAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, ParamIDs::effect, effectSelector);

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: sends the effect to the penalty box");
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::bypass, bypassButton);

    deltaButton.setClickingTogglesState (true);
    deltaButton.setTooltip ("Delta: hear only what the effect adds or removes");
    addAndMakeVisible (deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::delta, deltaButton);

    for (auto* b : { &simpleButton, &advancedButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        b->getProperties().set ("noDot", true);
        addAndMakeVisible (*b);
    }
    simpleButton.setTooltip ("The few controls you need most");
    advancedButton.setTooltip ("Every control, grouped like line changes");
    simpleButton.onClick = [this] { if (simpleButton.getToggleState()) setAdvanced (false); };
    advancedButton.onClick = [this] { if (advancedButton.getToggleState()) setAdvanced (true); };

    setupKnob (inKnob, ParamIDs::inGain, "Input", "Level into the effect (dry signal is not affected)");
    setupKnob (mixKnob, ParamIDs::mix, "Mix", "Blend between the dry and processed signal");
    setupKnob (outKnob, ParamIDs::outGain, "Output", "Final level after the mix");

    viewport.setScrollBarsShown (true, false, true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    advanced = (bool) state.state.getProperty (advancedProperty, false);
    setSize (baseWidth, baseHeight);
    applyEffect (processor.getSelectedEffect());
    startTimerHz (30);
}

EditorView::~EditorView()
{
    stopTimer();
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();
    setLookAndFeel (nullptr);
}

void EditorView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text, const juce::String& tip)
{
    k.slider.setTitle (text);
    k.slider.setTooltip (tip);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    addAndMakeVisible (k.slider);
    k.label.setText (text);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.getState(), paramId, k.slider);
}

bool EditorView::isBypassed() const
{
    return processor.getState().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
}

void EditorView::setAdvanced (bool a)
{
    processor.getState().state.setProperty (advancedProperty, a, nullptr);
    if (a != advanced)
    {
        advanced = a;
        rebuildControls();
    }
}

void EditorView::applyEffect (EffectId id)
{
    shownEffect = id;
    theme.setEffect (id);
    sendLookAndFeelChange();
    rebuildControls();
}

void EditorView::rebuildControls()
{
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();

    auto& effect = processor.getEffectHost().get ((int) shownEffect);
    showGr = effect.hasGainReductionMeter();
    grShownDb = 0.0f;
    if (effect.hasResponseCurve())
    {
        curve = std::make_unique<ResponseCurve> (effect, processor.getState());
        addAndMakeVisible (*curve);
    }
    panel = std::make_unique<ParamPanel> (processor.getState(), effect.getUiParams(), advanced);
    viewport.setViewedComponent (panel.get(), false);
    viewport.setViewPosition (0, 0);

    simpleButton.setToggleState (! advanced, juce::dontSendNotification);
    advancedButton.setToggleState (advanced, juce::dontSendNotification);

    sendLookAndFeelChange(); // new sliders rebuild their text boxes with the team colours
    layoutBody();
    updateStatus();
    repaint();
}

bool EditorView::updateStatus()
{
    const bool bypassed = isBypassed();
    juce::String status = bypassed ? "IN THE PENALTY BOX (BYPASSED)"
                                   : processor.getEffectHost().get ((int) shownEffect).getStatusText();
    if (status.isEmpty())
        status = "ON ICE";
    const bool changed = bypassed != shownBypassed || status != shownStatus;
    shownBypassed = bypassed;
    shownStatus = status;
    return changed;
}

void EditorView::timerCallback()
{
    auto& state = processor.getState();
    const auto selected = processor.getSelectedEffect();
    if (selected != shownEffect)
        applyEffect (selected);

    const bool adv = (bool) state.state.getProperty (advancedProperty, false);
    if (adv != advanced)
    {
        advanced = adv; // the host restored a session while the editor was open
        rebuildControls();
    }

    if (updateStatus())
        repaint (jumboArea.getUnion (lampArea.toNearestInt()).expanded (24));
    const bool bypassed = shownBypassed;
    auto& effect = processor.getEffectHost().get ((int) shownEffect);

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
    repaint (inMeterArea.expanded (2));
    repaint (outMeterArea.expanded (2));

    if (showGr)
    {
        const float gr = bypassed ? 0.0f : std::abs (effect.getGainReductionDb());
        const float next = juce::jmax (gr, grShownDb - 0.6f);
        if (std::abs (next - grShownDb) > 0.01f)
        {
            grShownDb = next;
            repaint (grArea);
        }
    }
}

//==============================================================================
void EditorView::paint (juce::Graphics& g)
{
    const auto& pal = theme.getPalette();
    const auto& info = getEffectInfo (shownEffect);
    const auto text = Theme::colour (pal.text);
    const auto primary = Theme::colour (pal.primary);
    const bool active = ! shownBypassed;

    // Arena: dark stands fading up into the roof.
    juce::ColourGradient arena (Theme::colour (pal.background).brighter (0.06f), 0.0f, (float) bodyArea.getBottom(),
                                Theme::colour (pal.background).darker (0.5f), 0.0f, 0.0f, false);
    g.setGradientFill (arena);
    g.fillAll();

    // Header: jersey band with stripes, logo, scoreboard and goal lamp.
    g.setColour (Theme::colour (pal.panel));
    g.fillRect (headerArea);
    hockey::drawJerseyStripes (g, headerArea.toFloat(), pal, 1.0f);

    auto logo = logoArea;
    hockey::drawCrossedSticks (g, logo.removeFromLeft (logoArea.getHeight()).reduced (2.0f), text.withAlpha (0.9f), primary);
    g.setColour (text);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold | juce::Font::italic));
    g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), logo.translated (8.0f, 0.0f), juce::Justification::centredLeft);

    hockey::drawJumbotron (g, jumboArea.toFloat(), pal, 1.0f,
                           hockey::jerseyLabel (shownEffect) + "  " + upper (utf8 (info.displayName)), shownStatus);
    hockey::drawGoalLamp (g, lampArea, active, 1.0f);

    // Title strip: the name and its plain-English type, like a jersey nameplate.
    {
        auto r = titleArea.toFloat().withTrimmedLeft (22.0f);
        const juce::Font nameFont (juce::FontOptions (24.0f, juce::Font::bold | juce::Font::italic));
        const juce::Font typeFont (juce::FontOptions (16.0f, juce::Font::bold));
        const auto name = utf8 (info.displayName);
        const auto type = "(" + utf8 (info.category) + ")";

        g.setFont (nameFont);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawText (name, r.translated (2.0f, 2.0f), juce::Justification::centredLeft);
        g.setColour (primary.brighter (0.3f));
        g.drawText (name, r, juce::Justification::centredLeft);
        r.removeFromLeft (textWidth (nameFont, name) + 10.0f);

        g.setFont (typeFont);
        g.setColour (text);
        g.drawText (type, r, juce::Justification::centredLeft);
        r.removeFromLeft (textWidth (typeFont, type) + 14.0f);

        g.setFont (juce::FontOptions (12.0f));
        g.setColour (text.withAlpha (0.6f));
        g.drawText ("Look inspired by " + utf8 (info.inspiration), r, juce::Justification::centredLeft);
    }

    // Control surface: ice with only faint markings, so the controls are the focus.
    hockey::drawIceSurface (g, iceArea.toFloat(), pal, 1.0f, hockey::jerseyNumber (shownEffect));

    // Boards along the bottom, where the global controls sit.
    hockey::drawBoards (g, footerArea.toFloat(), pal, 1.0f);
    g.setColour (text.withAlpha (0.4f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("v" AFAX_VERSION_STRING "  |  Not affiliated with any hockey club, Liiga or the Finnish Ice Hockey Association.",
                footerArea.withTrimmedBottom (2).removeFromBottom (18).reduced (14, 0), juce::Justification::centredLeft);

    drawMeter (g, inMeterArea, inLevelDb, "IN");
    drawMeter (g, outMeterArea, outLevelDb, "OUT");
    if (showGr)
        drawGainReduction (g, grArea);
}

void EditorView::drawMeter (juce::Graphics& g, juce::Rectangle<int> area, const float* levelsDb, const juce::String& label)
{
    // Neutral green/amber/red in every theme, so a red team colour never reads as clipping.
    auto r = area.toFloat();
    auto labelArea = r.removeFromBottom (12.0f);
    g.setColour (Theme::colour (theme.getPalette().text).withAlpha (0.7f));
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText (label, labelArea.expanded (8.0f, 0.0f), juce::Justification::centred);

    const float gap = r.getWidth() * 0.2f;
    const float barW = (r.getWidth() - gap) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (r.getX() + (float) ch * (barW + gap), r.getY(), barW, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.55f));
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

void EditorView::drawGainReduction (juce::Graphics& g, juce::Rectangle<int> area)
{
    // Gain reduction as a scoreboard readout over a bar that grows downwards.
    auto r = area.toFloat();
    auto readout = r.removeFromTop (34.0f);
    hockey::drawLedReadout (g, readout, "GR dB", grShownDb < 0.05f ? "0.0" : "-" + juce::String (grShownDb, 1), 1.0f);
    r.removeFromTop (6.0f);

    auto bar = r.withSizeKeepingCentre (12.0f, r.getHeight());
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (bar, 2.0f);
    const float maxDb = 24.0f;
    const float norm = juce::jlimit (0.0f, 1.0f, grShownDb / maxDb);
    g.setColour (juce::Colour (Theme::ledAmber));
    g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * norm), 2.0f);

    g.setColour (Theme::colour (theme.getPalette().text).withAlpha (0.55f));
    g.setFont (juce::FontOptions (9.0f));
    for (float db : { 3.0f, 6.0f, 12.0f, 18.0f, 24.0f })
    {
        const float y = bar.getY() + bar.getHeight() * db / maxDb;
        g.fillRect (bar.getRight() + 1.0f, y - 0.5f, 3.0f, 1.0f);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (bar.getRight() + 6.0f, y - 6.0f, 16.0f, 12.0f),
                    juce::Justification::centredLeft);
    }
}

//==============================================================================
void EditorView::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (64);
    titleArea = r.removeFromTop (36);
    footerArea = r.removeFromBottom (150);
    bodyArea = r;
    iceArea = bodyArea.reduced (14, 4);

    // Header: logo | scoreboard | selector, goal lamp, bypass.
    auto header = headerArea.withTrimmedBottom (12).reduced (14, 7);
    logoArea = header.removeFromLeft (170).toFloat();
    header.removeFromLeft (10);
    jumboArea = header.removeFromLeft (300).withSizeKeepingCentre (300, 46);
    bypassButton.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 30));
    header.removeFromRight (10);
    lampArea = header.removeFromRight (24).toFloat().withSizeKeepingCentre (20.0f, 30.0f);
    header.removeFromRight (12);
    effectSelector.setBounds (header.withSizeKeepingCentre (header.getWidth(), 32));

    auto title = titleArea.reduced (22, 5);
    advancedButton.setBounds (title.removeFromRight (100));
    simpleButton.setBounds (title.removeFromRight (100).translated (-4, 0));

    // Footer boards: IN meter, Input | Delta, Mix | Output, OUT meter.
    auto knobs = footerArea.withTrimmedTop (25).withTrimmedBottom (24).reduced (30, 0);
    auto place = [] (Knob& k, juce::Rectangle<int> b)
    {
        k.label.setBounds (b.removeFromTop (17).reduced (10, 0));
        k.slider.setBounds (b);
    };
    inMeterArea = knobs.removeFromLeft (16);
    knobs.removeFromLeft (10);
    outMeterArea = knobs.removeFromRight (16);
    knobs.removeFromRight (10);
    place (inKnob, knobs.removeFromLeft (110));
    place (outKnob, knobs.removeFromRight (110));
    auto centre = knobs.withSizeKeepingCentre (240, knobs.getHeight());
    deltaButton.setBounds (centre.removeFromLeft (110).withSizeKeepingCentre (100, 30).translated (0, 8));
    place (mixKnob, centre.removeFromRight (110));

    layoutBody();
}

void EditorView::layoutBody()
{
    auto r = iceArea.reduced (12, 8);
    grArea = {};
    if (showGr)
    {
        grArea = r.removeFromRight (44);
        r.removeFromRight (6);
    }
    if (curve != nullptr)
    {
        curve->setBounds (r.removeFromTop (advanced ? 120 : 160));
        r.removeFromTop (4);
    }
    viewport.setBounds (r);

    if (panel != nullptr)
    {
        int w = r.getWidth();
        int h = r.getHeight();
        if (advanced)
        {
            const int content = panel->getContentHeight (w);
            if (content > h)
            {
                w -= viewport.getScrollBarThickness();
                h = panel->getContentHeight (w);
            }
        }
        panel->setBounds (0, 0, w, h);
    }
}

//==============================================================================
AfaxEditor::AfaxEditor (AfaxProcessor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&theme);
    view = std::make_unique<EditorView> (p, theme);
    addAndMakeVisible (*view);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

AfaxEditor::~AfaxEditor()
{
    view.reset();
    setLookAndFeel (nullptr);
}

void AfaxEditor::resized()
{
    if (view == nullptr)
        return;
    view->setBounds (0, 0, baseWidth, baseHeight);
    view->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth,
                                                      (float) getHeight() / (float) baseHeight));
}

} // namespace afax
