#include "PluginEditor.h"
#include "effects/ControlHelp.h"
#include "ui/HockeyArt.h"
#include "ui/SaunaArt.h"
#include "ui/GarageArt.h"
#include "ui/Icons.h"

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
    effectSelector.setTooltip (controlHelp (ParamIDs::effect));
    effectSelector.getProperties().set (paramIdProperty, ParamIDs::effect);
    bypassButton.getProperties().set (paramIdProperty, ParamIDs::bypass);
    deltaButton.getProperties().set (paramIdProperty, ParamIDs::delta);
    matchButton.getProperties().set (paramIdProperty, ParamIDs::gainMatch);
    addAndMakeVisible (effectSelector);
    effectAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, ParamIDs::effect, effectSelector);

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip (controlHelp (ParamIDs::bypass));
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::bypass, bypassButton);

    deltaButton.setClickingTogglesState (true);
    deltaButton.setTooltip (controlHelp (ParamIDs::delta));
    addAndMakeVisible (deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::delta, deltaButton);

    for (auto* b : { &simpleButton, &advancedButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        b->getProperties().set ("noDot", true);
        addAndMakeVisible (*b);
    }
    focusButton.getProperties().set (paramIdProperty, ParamIDs::focus);
    focusButton.setClickingTogglesState (true);
    focusButton.setTooltip (controlHelp (ParamIDs::focus));
    addAndMakeVisible (focusButton);
    focusAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::focus, focusButton);

    setLevelButton.getProperties().set ("noDot", true);
    setLevelButton.setTooltip ("Play the track and click: this listens for four seconds and brings the sound to the level the presets are made for, "
                               "then takes the change back out after the effect. Right-click to go back to 0 dB.");
    setLevelButton.onClick = [this]
    {
        auto& listener = processor.getSetLevel();
        if (listener.isRunning())
            listener.cancel();
        else
            listener.start();
        refreshTools();
    };
    setLevelButton.onRightClick = [this]
    {
        processor.getSetLevel().cancel();
        auto* trim = processor.getState().getParameter (ParamIDs::trim);
        const UndoHistory::ScopedGroup group (processor.getUndo(), "Set Level");
        UndoHistory::setAsGesture (*trim, trim->getDefaultValue());
        refreshTools();
    };
    addAndMakeVisible (setLevelButton);

    simpleButton.setTooltip ("The few controls you need most");
    advancedButton.setTooltip ("Every control, grouped like line changes");
    simpleButton.onClick = [this] { if (simpleButton.getToggleState()) setAdvanced (false); };
    advancedButton.onClick = [this] { if (advancedButton.getToggleState()) setAdvanced (true); };

    // Presets.
    presetBox.setTitle ("Preset");
    presetBox.setTooltip ("Opens the preset list: search it, filter it, and click through the sounds while the track plays");
    presetBox.onOpen = [this]
    {
        // Later, because opening the list from inside the click would steal its focus.
        juce::Component::SafePointer<EditorView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->showPresetBrowser (safe->browser == nullptr); });
    };
    addAndMakeVisible (presetBox);
    prevPreset.setTooltip ("Previous preset in the list, with the filters you have set");
    nextPreset.setTooltip ("Next preset in the list, with the filters you have set");
    savePreset.setTooltip ("Save the current settings as your own preset");
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    savePreset.onClick = [this] { showSaveDialog(); };
    for (auto* b : { &prevPreset, &nextPreset, &savePreset })
        addAndMakeVisible (*b);

    // Line changes.
    linesLabel.setText ("Line change");
    addAndMakeVisible (linesLabel);
    for (int i = 0; i < Lines::numLines; ++i)
    {
        auto& b = lineButtons[(size_t) i];
        b.setButtonText (juce::String (i + 1));
        b.getProperties().set ("noDot", true);
        b.setTooltip ("Line " + juce::String (i + 1) + ": click to switch to these settings (A/B compare). "
                      "Right-click to copy the current line here.");
        b.onClick = [this, i] { processor.getLines().select (i); refreshWorkflowButtons(); };
        b.onRightClick = [this, i]
        {
            auto& lines = processor.getLines();
            if (i == lines.getActive())
                return;
            juce::PopupMenu m;
            m.addItem (1, "Copy line " + juce::String (lines.getActive() + 1) + " to line " + juce::String (i + 1));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lineButtons[(size_t) i]),
                             [this, i] (int r) { if (r == 1) { processor.getLines().copyActiveTo (i); refreshWorkflowButtons(); } });
        };
        addAndMakeVisible (b);
    }

    matchButton.setClickingTogglesState (true);
    matchButton.setTooltip (controlHelp (ParamIDs::gainMatch));
    addAndMakeVisible (matchButton);
    matchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::gainMatch, matchButton);

    undoButton.onClick = [this] { processor.getUndo().undo(); refreshWorkflowButtons(); };
    redoButton.onClick = [this] { processor.getUndo().redo(); refreshWorkflowButtons(); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    setWantsKeyboardFocus (true);

    setupKnob (inKnob, ParamIDs::inGain, "Input");
    setupKnob (mixKnob, ParamIDs::mix, "Mix");
    setupKnob (outKnob, ParamIDs::outGain, "Output");

    viewport.setScrollBarsShown (true, false, true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    advanced = processor.getUiAdvanced();
    setSize (baseWidth, baseHeight);
    applyEffect (processor.getSelectedEffect());
    startTimerHz (30);
}

EditorView::~EditorView()
{
    stopTimer();
    browser.reset();
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();
    maisteriStrip.reset();
    gainHistory.reset();
    cabinetStrip.reset();
    setLookAndFeel (nullptr);
}

void EditorView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.getProperties().set (paramIdProperty, paramId);
    k.slider.setTitle (text);
    k.slider.setTooltip (controlHelp (paramId));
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
    processor.setUiAdvanced (a);
    if (a != advanced)
    {
        advanced = a;
        rebuildControls();
    }
}

void EditorView::applyEffect (EffectId id)
{
    const bool browsing = browser != nullptr;
    browser.reset();
    presetFilter = {};
    shownEffect = id;
    theme.setEffect (id);
    backdropCache = {}; // the wood or garage backdrop is drawn in this effect's colours
    sendLookAndFeelChange();
    rebuildControls();
    showPresetBrowser (browsing);
}

void EditorView::showPresetBrowser (bool shouldShow)
{
    if (shouldShow == (browser != nullptr))
        return;
    if (! shouldShow)
    {
        browser.reset();
        grabKeyboardFocus();
        return;
    }
    browser = std::make_unique<PresetBrowser> (processor, shownEffect, presetFilter);
    browser->setLookAndFeel (&theme);
    browser->onClose = [this]
    {
        // Later, because the click or key that closes it still belongs to the list.
        juce::Component::SafePointer<EditorView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->showPresetBrowser (false); });
    };
    browser->onFavouritesChanged = [this] { refreshPresetList(); };
    browser->setBounds (bodyArea.reduced (10, 2));
    addAndMakeVisible (*browser);
}

void EditorView::rebuildControls()
{
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();
    maisteriStrip.reset();
    gainHistory.reset();
    cabinetStrip.reset();
    focusBar.reset();

    auto& effect = processor.getEffectHost().get ((int) shownEffect);
    showGr = effect.hasGainReductionMeter();
    grShownDb = 0.0f;
    bandGrShownDb.assign ((size_t) effect.getNumGainReductionBands(), 0.0f);
    if (effect.hasResponseCurve())
    {
        curve = std::make_unique<ResponseCurve> (effect, processor.getState());
        addAndMakeVisible (*curve);
    }
    if (auto* m = dynamic_cast<Masteri*> (&effect))
    {
        maisteriStrip = std::make_unique<MaisteriStrip> (processor, *m);
        addAndMakeVisible (*maisteriStrip);
    }
    if (effect.hasGainHistory())
        if (auto* threshold = processor.getState().getParameter (juce::String (effect.getInfo().key.data(), effect.getInfo().key.size()) + ".threshold"))
        {
            gainHistory = std::make_unique<GainHistoryView> (effect, *threshold);
            addAndMakeVisible (*gainHistory);
        }
    if (auto* d = dynamic_cast<Dissari*> (&effect))
    {
        cabinetStrip = std::make_unique<CabinetStrip> (processor, *d);
        addAndMakeVisible (*cabinetStrip);
    }
    if (AfaxProcessor::canFocus (shownEffect) && focusButton.getToggleState())
    {
        focusBar = std::make_unique<FocusBar> (processor);
        addAndMakeVisible (*focusBar);
    }
    panel = std::make_unique<ParamPanel> (processor.getState(), effect.getUiParams(), advanced);
    viewport.setViewedComponent (panel.get(), false);
    viewport.setViewPosition (0, 0);

    simpleButton.setToggleState (! advanced, juce::dontSendNotification);
    advancedButton.setToggleState (advanced, juce::dontSendNotification);
    refreshPresetList();
    refreshWorkflowButtons();

    sendLookAndFeelChange(); // new sliders rebuild their text boxes with the team colours
    layoutBody();
    updateStatus();
    refreshTools();
    if (browser != nullptr)
        browser->toFront (false);
    repaint();
}

void EditorView::refreshTools()
{
    const bool usable = AfaxProcessor::canFocus (shownEffect);
    focusButton.setVisible (usable);
    setLevelButton.setVisible (usable);

    const auto& listener = processor.getSetLevel();
    const float trim = processor.getState().getRawParameterValue (ParamIDs::trim)->load();
    juce::String label = "Set Level";
    if (listener.isRunning())
        label = listener.getProgress() > 0.0f ? "Listening " + juce::String (juce::roundToInt (listener.getProgress() * 100.0f)) + " %"
                                              : juce::String ("Play the track...");
    else if (std::abs (trim) >= 0.05f)
        label = juce::String ("Set Level ") + (trim > 0.0f ? "+" : "") + juce::String (trim, 1) + " dB";
    setLevelButton.setButtonText (label);
    setLevelButton.setToggleState (listener.isRunning(), juce::dontSendNotification);
}

bool EditorView::updateStatus()
{
    const bool bypassed = isBypassed();
    const bool sauna = shownEffect == EffectId::loyly;
    const bool garage = shownEffect == EffectId::suodatin;
    const auto& effect = processor.getEffectHost().get ((int) shownEffect);
    juce::String status = bypassed ? juce::String (sauna ? "COOLING OFF OUTSIDE (BYPASSED)"
                                                   : garage ? "ON THE LIFT (BYPASSED)" : "IN THE PENALTY BOX (BYPASSED)")
                                   : effect.getStatusText();
    if (status.isEmpty())
        status = sauna ? "THE STOVE IS HOT" : garage ? "ENGINE RUNNING" : "ON ICE";
    const float gauge = effect.getGaugePosition();
    const bool warning = ! bypassed && effect.isWarning();
    const bool changed = bypassed != shownBypassed || status != shownStatus || std::abs (gauge - shownGauge) > 0.002f
                         || warning != shownWarning;
    shownBypassed = bypassed;
    shownStatus = status;
    shownGauge = gauge;
    shownWarning = warning;
    return changed;
}

void EditorView::pollNow()
{
    timerCallback();
    if (curve != nullptr)
        curve->pollNow();
    if (maisteriStrip != nullptr)
        maisteriStrip->pollNow();
    if (gainHistory != nullptr)
        gainHistory->pollNow();
}

void EditorView::timerCallback()
{
    const auto selected = processor.getSelectedEffect();
    if (selected != shownEffect)
        applyEffect (selected);

    const bool adv = processor.getUiAdvanced();
    if (adv != advanced)
    {
        advanced = adv; // the host restored a session while the editor was open
        rebuildControls();
    }

    if (updateStatus())
        repaint (jumboArea.getUnion (lampArea.toNearestInt()).expanded (24));

    if ((focusBar != nullptr) != (AfaxProcessor::canFocus (shownEffect) && focusButton.getToggleState()))
        rebuildControls();
    refreshTools();
    refreshWorkflowButtons();
    if (processor.getPresets().getCurrentName() != shownPresetName)
    {
        refreshPresetList(); // a preset was loaded or saved elsewhere (or a session restored)
        if (browser != nullptr)
            browser->showCurrent();
    }
    const bool matching = processor.isLevelMatching();
    const float matchDb = matching ? processor.getLevelMatchDb() : 0.0f;
    if (matching != shownMatching || std::abs (matchDb - shownMatchDb) > 0.05f)
    {
        shownMatching = matching;
        shownMatchDb = matchDb;
        repaint (matchInfoArea);
    }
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
        for (size_t k = 0; k < bandGrShownDb.size(); ++k)
        {
            const float now = bypassed ? 0.0f : std::abs (effect.getBandGainReductionDb ((int) k));
            const float shown = juce::jmax (now, bandGrShownDb[k] - 0.6f);
            if (std::abs (shown - bandGrShownDb[k]) > 0.01f)
            {
                bandGrShownDb[k] = shown;
                repaint (grArea);
            }
        }
    }
}

void EditorView::refreshWorkflowButtons()
{
    auto& undo = processor.getUndo();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    undoButton.setTooltip (undo.canUndo() ? "Undo " + undo.getUndoDescription() + " (Ctrl+Z)" : "Nothing to undo");
    redoButton.setTooltip (undo.canRedo() ? "Redo " + undo.getRedoDescription() + " (Ctrl+Shift+Z)" : "Nothing to redo");

    auto& lines = processor.getLines();
    for (int i = 0; i < Lines::numLines; ++i)
    {
        auto& b = lineButtons[(size_t) i];
        b.setToggleState (i == lines.getActive(), juce::dontSendNotification);
        b.setAlpha (lines.isStored (i) || i == lines.getActive() ? 1.0f : 0.55f);
    }
}

void EditorView::refreshPresetList()
{
    auto& presets = processor.getPresets();
    presetEntries = presets.getEntries (shownEffect);
    shownPresetName = presets.getCurrentName();

    presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void EditorView::stepPreset (int delta)
{
    auto list = presetFilter.apply (presetEntries);
    if (list.empty())
        return;
    const int n = (int) list.size();
    int at = -1;
    for (int i = 0; i < n && at < 0; ++i)
        if (presetEntries[(size_t) list[(size_t) i]].name == shownPresetName)
            at = i;
    if (at < 0)
        at = delta > 0 ? -1 : 0;
    at = ((at + delta) % n + n) % n;
    processor.getPresets().load (presetEntries[(size_t) list[(size_t) at]]);
    refreshPresetList();
    if (browser != nullptr)
        browser->showCurrent();
}

void EditorView::showSaveDialog()
{
    const auto& info = getEffectInfo (shownEffect);
    auto* w = new juce::AlertWindow ("Save preset", "Name your " + utf8 (info.displayName) + " preset.",
                                     juce::MessageBoxIconType::NoIcon, this);
    const auto current = processor.getPresets().getCurrentName();
    w->addTextEditor ("name", current == PresetManager::defaultName ? juce::String() : current, "Name");
    // Start from the loaded preset's tags; they are what the browser filters by.
    PresetPurpose purpose = PresetPurpose::none;
    juce::String source;
    for (const auto& e : presetEntries)
        if (e.name == current)
        {
            purpose = e.purpose;
            source = e.isStartHere() ? juce::String() : e.source;
        }
    juce::StringArray purposes { "Not set" }, sources { "Not set" };
    for (auto p : { PresetPurpose::transform, PresetPurpose::character, PresetPurpose::fit, PresetPurpose::fix })
        purposes.add (purposeName (p));
    sources.addArray (presetCategories());
    sources.removeString ("Start Here");
    w->addComboBox ("purpose", purposes, "Purpose");
    w->addComboBox ("source", sources, "Source");
    w->getComboBoxComponent ("purpose")->setSelectedItemIndex (juce::jmax (0, purposes.indexOf (purposeName (purpose))));
    w->getComboBoxComponent ("source")->setSelectedItemIndex (juce::jmax (0, sources.indexOf (source)));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EditorView> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr)
            return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (name.isEmpty())
            return;
        auto& presets = safe->processor.getPresets();
        auto* sourceBox = w->getComboBoxComponent ("source");
        if (! presets.saveUser (safe->shownEffect, name, purposeFromName (w->getComboBoxComponent ("purpose")->getText()),
                                sourceBox->getSelectedItemIndex() > 0 ? sourceBox->getText() : juce::String()))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                    "Could not write the preset file to " + presets.getUserFolder (safe->shownEffect).getFullPathName());
        safe->refreshPresetList();
        if (safe->browser != nullptr)
            safe->browser->refresh();
    }), true);
}

bool EditorView::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && key.getKeyCode() == 'Z')
    {
        if (mods.isShiftDown())
            processor.getUndo().redo();
        else
            processor.getUndo().undo();
        refreshWorkflowButtons();
        return true;
    }
    if (mods.isCommandDown() && key.getKeyCode() == 'Y')
    {
        processor.getUndo().redo();
        refreshWorkflowButtons();
        return true;
    }
    return false;
}

//==============================================================================
void EditorView::paint (juce::Graphics& g)
{
    const auto& pal = theme.getPalette();
    const auto& info = getEffectInfo (shownEffect);
    const auto text = Theme::colour (pal.text);
    const auto primary = Theme::colour (pal.primary);
    const bool active = ! shownBypassed;
    const bool sauna = shownEffect == EffectId::loyly;
    const bool garage = shownEffect == EffectId::suodatin;

    if (sauna || garage)
    {
        // Wood and steel are detailed, so they are drawn once into an image and reused on every
        // repaint (meters repaint 30 times a second). Capped at 2x pixels to keep memory low.
        const float scale = juce::jlimit (1.0f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! backdropCache.isValid() || std::abs (backdropCacheScale - scale) > 0.01f)
        {
            backdropCache = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * scale),
                                         juce::roundToInt ((float) getHeight() * scale), true);
            juce::Graphics wg (backdropCache);
            wg.addTransform (juce::AffineTransform::scale (scale));
            if (sauna)
            {
                sauna::drawWall (wg, getLocalBounds().toFloat(), pal, 1.0f);
                sauna::drawBeam (wg, headerArea.toFloat(), pal, 1.0f);
                sauna::drawBenchTop (wg, iceArea.toFloat(), pal, 1.0f);
                sauna::drawBenchFront (wg, footerArea.toFloat(), pal, 1.0f);
            }
            else
            {
                garage::drawWall (wg, getLocalBounds().toFloat(), pal, 1.0f);
                garage::drawHeader (wg, headerArea.toFloat(), pal, 1.0f);
                garage::drawWorkbench (wg, iceArea.toFloat(), pal, 1.0f);
                garage::drawDiamondPlate (wg, footerArea.toFloat(), pal, 1.0f);
            }
            backdropCacheScale = scale;
        }
        g.drawImageTransformed (backdropCache, juce::AffineTransform::scale (1.0f / backdropCacheScale));
    }
    else
    {
        // Plain backdrop in the effect's colours; the controls are the picture.
        juce::ColourGradient backdrop (Theme::colour (pal.background).brighter (0.06f), 0.0f, (float) bodyArea.getBottom(),
                                       Theme::colour (pal.background).darker (0.5f), 0.0f, 0.0f, false);
        g.setGradientFill (backdrop);
        g.fillAll();

        g.setColour (Theme::colour (pal.panel));
        g.fillRect (headerArea);
        hockey::drawJerseyStripes (g, headerArea.toFloat(), pal, 1.0f);
        hockey::drawControlSurface (g, iceArea.toFloat(), pal, 1.0f);
        hockey::drawFooterBand (g, footerArea.toFloat(), pal, 1.0f);
    }

    // Header: logo, readout and the on/off light.
    auto logo = logoArea;
    if (sauna)
        sauna::drawLadle (g, logo.removeFromLeft (logoArea.getHeight()).reduced (2.0f), Theme::colour (pal.secondary).brighter (0.4f),
                          juce::Colour (0xffc8743a));
    else if (garage)
        icons::drawOilFilter (g, logo.removeFromLeft (logoArea.getHeight()).expanded (2.0f, 2.0f));
    else if (shownEffect == EffectId::nakkimuki)
        icons::drawNakkimuki (g, logo.removeFromLeft (logoArea.getHeight()).expanded (3.0f, 3.0f));
    else
        hockey::drawCrossedSticks (g, logo.removeFromLeft (logoArea.getHeight()).reduced (2.0f), text.withAlpha (0.9f), primary);
    g.setColour (text);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold | juce::Font::italic));
    g.drawText (juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), logo.translated (8.0f, 0.0f), juce::Justification::centredLeft);

    const auto readout = hockey::jerseyLabel (shownEffect) + "  " + upper (utf8 (info.displayName));
    if (sauna)
    {
        sauna::drawThermometer (g, jumboArea.toFloat(), pal, 1.0f, upper (utf8 (info.displayName)), shownStatus);
        sauna::drawStones (g, lampArea, active, 1.0f);
    }
    else if (garage)
    {
        garage::drawDashboard (g, jumboArea.toFloat(), pal, 1.0f, upper (utf8 (info.displayName)), shownStatus,
                               active ? shownGauge : -1.0f);
        garage::drawCheckEngine (g, lampArea, active, shownWarning, 1.0f);
    }
    else
    {
        hockey::drawJumbotron (g, jumboArea.toFloat(), pal, 1.0f, readout, shownStatus);
        hockey::drawGoalLamp (g, lampArea, active, 1.0f);
    }

    // Title strip: the name and its plain-English type, like a nameplate.
    {
        auto r = titleArea.toFloat().withTrimmedLeft (22.0f).withRight ((float) prevPreset.getX() - 10.0f);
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
        g.drawFittedText (type, r.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

    g.setColour (text.withAlpha (0.3f));
    g.setFont (juce::FontOptions (9.0f));
    g.drawText ("v" AFAX_VERSION_STRING, footerArea.withTop (footerArea.getBottom() - 12).withTrimmedRight (44), juce::Justification::centredRight);

    if (processor.isLevelMatching())
    {
        g.setColour (text.withAlpha (0.75f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("MATCH " + juce::String (shownMatchDb >= 0.0f ? "+" : "") + juce::String (shownMatchDb, 1) + " dB",
                    matchInfoArea, juce::Justification::centred);
    }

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

    const float maxDb = 24.0f;
    if (! bandGrShownDb.empty())
    {
        // One bar per band, named underneath; ticks every 6 dB.
        const auto& effect = processor.getEffectHost().get ((int) shownEffect);
        auto names = r.removeFromBottom (13.0f);
        const float cell = r.getWidth() / (float) bandGrShownDb.size();
        for (size_t k = 0; k < bandGrShownDb.size(); ++k)
        {
            const auto column = juce::Rectangle<float> (r.getX() + cell * (float) k, r.getY(), cell, r.getHeight());
            const auto bandBar = column.withSizeKeepingCentre (10.0f, column.getHeight());
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (bandBar, 2.0f);
            g.setColour (juce::Colour (Theme::ledAmber));
            g.fillRoundedRectangle (bandBar.withHeight (bandBar.getHeight() * juce::jlimit (0.0f, 1.0f, bandGrShownDb[k] / maxDb)), 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            for (float db : { 6.0f, 12.0f, 18.0f })
                g.fillRect (bandBar.getX(), bandBar.getY() + bandBar.getHeight() * db / maxDb, bandBar.getWidth(), 1.0f);
            g.setColour (Theme::colour (theme.getPalette().text).withAlpha (0.7f));
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (effect.getGainReductionBandName ((int) k), names.withX (column.getX()).withWidth (cell), juce::Justification::centred);
        }
        return;
    }

    auto bar = r.withSizeKeepingCentre (12.0f, r.getHeight());
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (bar, 2.0f);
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
    footerArea = r.removeFromBottom (136);
    bodyArea = r;
    iceArea = bodyArea.reduced (14, 4);
    backdropCache = {};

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
    advancedButton.setBounds (title.removeFromRight (84));
    title.removeFromRight (4);
    simpleButton.setBounds (title.removeFromRight (84));
    title.removeFromRight (16);
    savePreset.setBounds (title.removeFromRight (58));
    title.removeFromRight (6);
    nextPreset.setBounds (title.removeFromRight (26));
    title.removeFromRight (4);
    presetBox.setBounds (title.removeFromRight (200));
    title.removeFromRight (4);
    prevPreset.setBounds (title.removeFromRight (26));

    // Footer: IN meter, Input | Delta, Mix | Output, OUT meter.
    auto knobs = footerArea.withTrimmedTop (22).withTrimmedBottom (12).reduced (30, 0);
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
    auto switches = centre.removeFromLeft (110).withSizeKeepingCentre (100, 66).translated (0, 8);
    deltaButton.setBounds (switches.removeFromTop (30));
    focusButton.setBounds (switches.removeFromBottom (30));
    place (mixKnob, centre.removeFromRight (110));

    // Line changes between Input and Delta.
    auto linesArea = juce::Rectangle<int> (inKnob.slider.getRight() + 8, knobs.getY(), 0, knobs.getHeight())
                         .withRight (deltaButton.getX() - 8);
    linesArea = linesArea.withSizeKeepingCentre (148, linesArea.getHeight());
    linesLabel.setBounds (linesArea.removeFromTop (17));
    linesArea.removeFromTop (12);
    auto lineRow = linesArea.removeFromTop (30);
    for (auto& b : lineButtons)
    {
        b.setBounds (lineRow.removeFromLeft (34));
        lineRow.removeFromLeft (4);
    }
    linesArea.removeFromTop (9);
    setLevelButton.setBounds (linesArea.removeFromTop (26));

    // Level Match and Undo/Redo between Mix and Output.
    auto right = juce::Rectangle<int> (mixKnob.slider.getRight() + 8, knobs.getY(), 0, knobs.getHeight())
                     .withRight (outKnob.slider.getX() - 8);
    right = right.withSizeKeepingCentre (144, right.getHeight());
    matchButton.setBounds (right.removeFromTop (28));
    matchInfoArea = right.removeFromTop (18);
    right.removeFromTop (6);
    auto undoRow = right.removeFromTop (26);
    undoButton.setBounds (undoRow.removeFromLeft (70));
    redoButton.setBounds (undoRow.removeFromRight (70));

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
    if (focusBar != nullptr)
    {
        focusBar->setBounds (r.removeFromTop (FocusBar::height));
        r.removeFromTop (5);
    }
    if (curve != nullptr)
    {
        curve->setBounds (r.removeFromTop (maisteriStrip != nullptr ? (advanced ? 110 : 104) : (advanced ? 120 : 160)));
        r.removeFromTop (4);
    }
    if (maisteriStrip != nullptr)
    {
        maisteriStrip->setBounds (r.removeFromTop (46));
        r.removeFromTop (4);
    }
    if (gainHistory != nullptr)
    {
        gainHistory->setBounds (r.removeFromTop (advanced ? 100 : 160));
        r.removeFromTop (4);
    }
    if (cabinetStrip != nullptr)
        cabinetStrip->setBounds (r.removeFromBottom (CabinetStrip::height));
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
AfaxEditor::AfaxEditor (AfaxProcessor& p) : AudioProcessorEditor (p), afaxProcessor (p)
{
    setLookAndFeel (&theme);
    view = std::make_unique<EditorView> (p, theme);
    addAndMakeVisible (*view);
    view->addMouseListener (this, true);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

AfaxEditor::~AfaxEditor()
{
    view->removeMouseListener (this);
    view.reset();
    setLookAndFeel (nullptr);
}

void AfaxEditor::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown() || getHostContext() == nullptr)
        return;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        const auto id = c->getProperties()[paramIdProperty].toString();
        if (id.isEmpty())
            continue;
        if (auto menu = getHostContext()->getContextMenuForParameter (afaxProcessor.getState().getParameter (id)))
            menu->showNativeMenu (getMouseXYRelative());
        return;
    }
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
