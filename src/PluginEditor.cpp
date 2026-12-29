#include "PluginEditor.h"
#include "effects/ControlHelp.h"
#include "ui/Pictograms.h"
#include "ui/UndoKeys.h"

namespace afax
{

namespace
{
    juce::String utf8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
} // namespace

//==============================================================================
EditorView::EditorView (AfaxProcessor& p, Theme& t) : processor (p), theme (t), shownEffect (p.getSelectedEffect())
{
    setOpaque (true);
    setLookAndFeel (&theme); // children created later pick up the theme even before parenting
    auto& state = processor.getState();
    auto& mainState = processor.getMain().getState(); // Bypass, Delta and Level Match work on the whole chain

    int itemId = 1;
    for (const auto& info : getAllEffects())
        effectSelector.addItem (utf8 (getFullDisplayName (info.id)), itemId++);
    effectSelector.setTitle ("Effect");
    effectSelector.setTooltip (controlHelp (ParamIDs::effect));
    effectSelector.getProperties().set (paramIdProperty, ParamIDs::effect);
    effectSelector.getProperties().set (Theme::kind, "title");
    for (juce::Component* c : std::initializer_list<juce::Component*> { &effectSelector, &presetBox, &prevPreset, &nextPreset, &savePreset, &bypassButton })
        c->getProperties().set (Theme::onHeader, true);
    bypassButton.getProperties().set (paramIdProperty, ParamIDs::bypass);
    deltaButton.getProperties().set (paramIdProperty, ParamIDs::delta);
    matchButton.getProperties().set (paramIdProperty, ParamIDs::gainMatch);
    addAndMakeVisible (effectSelector);
    if (processor.isAddedEffect())
    {
        effectSelector.setSelectedItemIndex ((int) processor.getSelectedEffect(), juce::dontSendNotification);
        effectSelector.onChange = [this]
        {
            // Later, because the window for the new effect takes this one's place.
            const auto id = static_cast<EffectId> (effectSelector.getSelectedItemIndex());
            juce::Component::SafePointer<EditorView> safe (this);
            juce::MessageManager::callAsync ([safe, id]
            {
                if (safe == nullptr)
                    return;
                const auto layout = safe->processor.getStack().getLayout();
                for (int i = 0; i < (int) layout.size(); ++i)
                    if (layout[(size_t) i].get() == &safe->processor)
                        safe->processor.getStack().replace (i, id);
            });
        };
    }
    else
    {
        effectAttachment = std::make_unique<ChoiceAttachment> (*state.getParameter (ParamIDs::effect), effectSelector, state.undoManager);
    }

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip (controlHelp (ParamIDs::bypass));
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (mainState, ParamIDs::bypass, bypassButton);

    deltaButton.setClickingTogglesState (true);
    deltaButton.setTooltip (controlHelp (ParamIDs::delta));
    addAndMakeVisible (deltaButton);
    deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (mainState, ParamIDs::delta, deltaButton);

    for (auto* b : { &simpleButton, &advancedButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        b->getProperties().set (Theme::kind, "tab");
        addAndMakeVisible (*b);
    }
    focusButton.getProperties().set (paramIdProperty, ParamIDs::focus);
    focusButton.setClickingTogglesState (true);
    focusButton.setTooltip (controlHelp (ParamIDs::focus));
    addAndMakeVisible (focusButton);
    focusAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::focus, focusButton);

    motionButton.getProperties().set (paramIdProperty, ParamIDs::motion);
    motionButton.setClickingTogglesState (true);
    motionButton.setTooltip (controlHelp (ParamIDs::motion));
    addAndMakeVisible (motionButton);
    motionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ParamIDs::motion, motionButton);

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
    advancedButton.setTooltip ("Every control, in groups");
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

    // Compare: four sets of settings.
    compareLabel.setText ("Compare versions");
    levelLabel.setText ("Level");
    listenLabel.setText ("Tools");
    for (auto* l : { &compareLabel, &levelLabel, &listenLabel })
    {
        l->setJustification (juce::Justification::centredLeft);
        addAndMakeVisible (*l);
    }
    for (int i = 0; i < Lines::numLines; ++i)
    {
        auto& b = lineButtons[(size_t) i];
        b.setButtonText (juce::String (i + 1));
        b.getProperties().set (Theme::kind, "segment");
        b.setTooltip ("Settings " + juce::String (i + 1) + ": click to switch to them and compare. "
                      "Right-click to copy the current settings here.");
        b.onClick = [this, i] { processor.getLines().select (i); refreshWorkflowButtons(); };
        b.onRightClick = [this, i]
        {
            auto& lines = processor.getLines();
            if (i == lines.getActive())
                return;
            juce::PopupMenu m;
            m.addItem (1, "Copy settings " + juce::String (lines.getActive() + 1) + " to " + juce::String (i + 1));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lineButtons[(size_t) i]),
                             [this, i] (int r) { if (r == 1) { processor.getLines().copyActiveTo (i); refreshWorkflowButtons(); } });
        };
        addAndMakeVisible (b);
    }

    matchButton.setClickingTogglesState (true);
    matchButton.setTooltip (controlHelp (ParamIDs::gainMatch));
    addAndMakeVisible (matchButton);
    matchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (mainState, ParamIDs::gainMatch, matchButton);

    undoButton.onClick = [this] { processor.getUndo().undo(); refreshWorkflowButtons(); };
    redoButton.onClick = [this] { processor.getUndo().redo(); refreshWorkflowButtons(); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    setWantsKeyboardFocus (true);

    setupKnob (amountKnob, ParamIDs::amount, "Amount");
    amountKnob.slider.getProperties().set (Theme::fillsFrom, 100.0);
    setupKnob (inKnob, ParamIDs::inGain, "Input");
    setupKnob (mixKnob, ParamIDs::mix, "Mix");
    setupKnob (outKnob, ParamIDs::outGain, "Output");

    viewport.setScrollBarsShown (true, false, true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    processor.getScope().wanted = true;
    advanced = processor.getUiAdvanced();
    setSize (baseWidth, baseHeight);
    applyEffect (processor.getSelectedEffect());
    startTimerHz (30);
}

EditorView::~EditorView()
{
    stopTimer();
    processor.getScope().wanted = false;
    if (saveDialog != nullptr) // it must not outlive the theme that draws it
    {
        saveDialog->setLookAndFeel (nullptr);
        saveDialog->exitModalState (0);
    }
    browser.reset();
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();
    maisteriStrip.reset();
    loudness.reset();
    gainHistory.reset();
    noteDial.reset();
    cabinetStrip.reset();
    setLookAndFeel (nullptr);
}

void EditorView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.getProperties().set (paramIdProperty, paramId);
    k.slider.setTitle (text);
    k.slider.setTooltip (controlHelp (paramId));
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 88, Theme::valueHeight);
    k.slider.getProperties().set (Theme::knobSize, 52.0f);
    addAndMakeVisible (k.slider);
    k.label.setText (text);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.getState(), paramId, k.slider);
}

bool EditorView::isBypassed() const
{
    return ! processor.isUnitOn() || processor.getMain().getState().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
}

/** Whether Level Match is at work, and what it does: to this effect while presets are tried out, else to the whole chain. */
std::pair<bool, float> EditorView::getLevelMatch() const
{
    auto& mainEffect = processor.getMain();
    const bool forChain = mainEffect.getState().getRawParameterValue (ParamIDs::gainMatch)->load() > 0.5f;
    if (processor.isAuditioning() || (forChain && processor.getStack().isOnlyMain()))
        return { processor.isLevelMatching(), processor.isLevelMatching() ? processor.getLevelMatchDb() : 0.0f };
    return { forChain, forChain ? processor.getStack().getLevelMatchDb() : 0.0f };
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
    shownBypassed = isBypassed();
    setFaceplate();
    plateCache = {}; // drawn in this effect's colours
    history = {};
    rebuildControls();
    showPresetBrowser (browsing);
}

void EditorView::setFaceplate()
{
    theme.setEffect (shownEffect, shownBypassed);
    sendLookAndFeelChange();
    presetBox.setColour (juce::ComboBox::textColourId, theme.getInks().headerInk); // it sits on the header band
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
    browser->setBounds (bodyArea.withTrimmedTop (1));
    addAndMakeVisible (*browser);
}

void EditorView::rebuildControls()
{
    viewport.setViewedComponent (nullptr, false);
    panel.reset();
    curve.reset();
    maisteriStrip.reset();
    loudness.reset();
    gainHistory.reset();
    cabinetStrip.reset();
    focusBar.reset();
    motionBar.reset();
    noteDial.reset();

    auto& effect = processor.getEffectHost().get ((int) shownEffect);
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
    else if (auto* measured = dynamic_cast<MasterMetered*> (&effect))
    {
        loudness = std::make_unique<LoudnessView> (*measured);
        addAndMakeVisible (*loudness);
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
    if (motionButton.getToggleState())
    {
        motionBar = std::make_unique<MotionBar> (processor, shownEffect);
        addAndMakeVisible (*motionBar);
    }
    if (auto* v = dynamic_cast<Viritys*> (&effect); v != nullptr && ! advanced)
    {
        noteDial = std::make_unique<NoteDial> (*v, [this] (const juce::String& id, int value) { return pick (id, value); });
        addAndMakeVisible (*noteDial);
    }
    panel = std::make_unique<ParamPanel> (processor.getState(), effect, advanced, mainControlOf (shownEffect),
                                          [this] (const juce::String& id, int value) { return pick (id, value); });
    panel->showMovement (effect);
    viewport.setViewedComponent (panel.get(), false);
    viewport.setViewPosition (0, 0);

    simpleButton.setToggleState (! advanced, juce::dontSendNotification);
    advancedButton.setToggleState (advanced, juce::dontSendNotification);
    refreshPresetList();
    refreshWorkflowButtons();

    sendLookAndFeelChange(); // new sliders rebuild their text boxes in these colours
    layoutBody();
    updateStatus();
    refreshTools();
    if (browser != nullptr)
        browser->toFront (false);
    repaint();
}

bool EditorView::pick (const juce::String& id, int value)
{
    auto& effect = processor.getEffectHost().get ((int) shownEffect);
    auto& state = processor.getState();
    const UndoHistory::ScopedGroup group (processor.getUndo(), state.getParameter (id)->getName (64)); // one step for all that goes with it
    const bool all = effect.pick (id, value, [&state] (const juce::String& control, float plainValue)
    {
        auto* param = state.getParameter (control);
        if (const float to = param->convertTo0to1 (plainValue); std::abs (to - param->getValue()) > 1.0e-6f)
            UndoHistory::setAsGesture (*param, to);
    });
    if (all)
        panel->showOthers (effect);
    return all;
}

void EditorView::refreshTools()
{
    const bool usable = AfaxProcessor::canFocus (shownEffect);
    focusButton.setVisible (usable);
    setLevelButton.setVisible (usable);
    if (matchButton.getY() != (usable ? focusButton : deltaButton).getY())
        matchButton.setTopLeftPosition (matchButton.getX(), (usable ? focusButton : deltaButton).getY()); // no gap where Set Level would be
    matchInfoArea.setY (matchButton.getY());
    motionButton.setTopLeftPosition (usable ? focusButton.getRight() + 2 : focusButton.getX(), motionButton.getY());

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
    const auto& look = getLook (shownEffect);
    const auto& effect = processor.getEffectHost().get ((int) shownEffect);
    juce::String status = bypassed ? juce::String (look.bypassStatus) : effect.getStatusText();
    if (status.isEmpty())
        status = look.idleStatus;
    shownGauge = effect.getGaugePosition();
    if (bypassed != shownBypassed)
    {
        shownBypassed = bypassed;
        setFaceplate(); // a bypassed faceplate loses its signal colour
        repaint();
    }
    const bool warning = ! bypassed && effect.isWarning();
    const bool changed = status != shownStatus || warning != shownWarning;
    shownStatus = status;
    shownWarning = warning;
    return changed;
}

/** Copies the newest output samples, oldest first. */
void EditorView::readScope()
{
    auto& tap = processor.getScope();
    const unsigned end = tap.written.load (std::memory_order_acquire), wanted = 3 * ScopeTap::size / 4;
    scope.clear();
    if (end < wanted)
        return;
    for (unsigned k = end - wanted; k != end; ++k)
        scope.push_back (tap.samples[k % ScopeTap::size].load (std::memory_order_relaxed));
}

/** An instrument shows the last six seconds, and some of them move by themselves. After six seconds without a sound and
    without a change it has come to rest, and then the window needn't draw it again. */
bool EditorView::somethingToShow()
{
    const auto& effect = processor.getEffectHost().get ((int) shownEffect);
    bool changed = std::max ({ inLevelDb[0], inLevelDb[1], outLevelDb[0], outLevelDb[1] }) > -90.0f;
    shownControls.resize ((size_t) effect.getNumControls(), -1.0f);
    for (int i = 0; i < effect.getNumControls(); ++i)
    {
        float now = 0.0f;
        effect.getMovedValue (i, now);
        changed = changed || ! juce::exactlyEqual (now, shownControls[(size_t) i]);
        shownControls[(size_t) i] = now;
    }
    quietTicks = changed ? 0 : quietTicks + 1;
    return quietTicks <= LevelHistory::size;
}

void EditorView::pollNow()
{
    timerCallback();
    if (curve != nullptr)
        curve->pollNow();
    if (maisteriStrip != nullptr)
        maisteriStrip->pollNow();
    if (loudness != nullptr)
        loudness->pollNow();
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
    {
        repaint (statusArea);
        quietTicks = 0;
    }

    if ((focusBar != nullptr) != (AfaxProcessor::canFocus (shownEffect) && focusButton.getToggleState())
        || (motionBar != nullptr) != motionButton.getToggleState())
        rebuildControls();
    if (motionBar != nullptr)
        motionBar->refresh();
    panel->showMovement (processor.getEffectHost().get ((int) shownEffect));
    panel->showOthers (processor.getEffectHost().get ((int) shownEffect));
    refreshTools();
    refreshWorkflowButtons();
    if (processor.getPresets().getCurrentName() != shownPresetName)
    {
        refreshPresetList(); // a preset was loaded or saved elsewhere (or a session restored)
        if (browser != nullptr)
            browser->showCurrent();
    }
    const auto [matching, matchDb] = getLevelMatch();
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
        auto update = [this] (float& shownDb, std::atomic<float>& peak, juce::Rectangle<int> meter)
        {
            const float db = juce::Decibels::gainToDecibels (peak.exchange (0.0f), -100.0f), before = shownDb;
            shownDb = juce::jmax (db, shownDb - 0.8f);
            if (! juce::exactlyEqual (juce::jlimit (-60.0f, 6.0f, before), juce::jlimit (-60.0f, 6.0f, shownDb))) // what the meter has room for
                repaint (meter.expanded (2));
        };
        update (inLevelDb[ch], m.inPeak[ch], inMeterArea);
        update (outLevelDb[ch], m.outPeak[ch], outMeterArea);
    }

    if (effect.hasGainReductionMeter())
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

    if (hasInstrument())
    {
        const auto [noteIn, noteOut] = effect.getNotes();
        history.push ({ juce::jmax (inLevelDb[0], inLevelDb[1]), juce::jmax (outLevelDb[0], outLevelDb[1]), grShownDb, noteIn, noteOut });
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001, passed = now - std::exchange (lastTick, now);
        if (somethingToShow())
        {
            clock += juce::jmin (0.1, passed);
            readScope();
            repaint (areas.object.getUnion (areas.graph).getSmallestIntegerContainer().expanded (4));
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
        // Quieter words, not setAlpha: a see-through component makes JUCE paint it through a layer as large as the window.
        if (b.getProperties().set (Theme::unused, ! lines.isStored (i) && i != lines.getActive()))
            b.repaint();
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
    w->setLookAndFeel (&theme);
    saveDialog = w;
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
    if (! handleUndoKey (processor.getUndo(), key))
        return false;
    refreshWorkflowButtons();
    return true;
}

//==============================================================================
void EditorView::paint (juce::Graphics& g)
{
    const auto& inks = theme.getInks();

    // The faceplate can be detailed, so it is drawn once into an image and reused on every repaint
    // (meters repaint 30 times a second). Capped at 2x pixels to keep memory low.
    const float scale = juce::jlimit (1.0f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! plateCache.isValid() || std::abs (plateCacheScale - scale) > 0.01f)
    {
        plateCache = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * scale),
                                  juce::roundToInt ((float) getHeight() * scale), true);
        juce::Graphics pg (plateCache);
        pg.addTransform (juce::AffineTransform::scale (scale));
        getLook (shownEffect).drawPlate (pg, areas, inks);
        plateCacheScale = scale;
    }
    g.drawImageTransformed (plateCache, juce::AffineTransform::scale (1.0f / plateCacheScale));

    drawPictogram (g, iconArea.toFloat(), shownEffect, inks.headerInk, Theme::colourOnHeader (inks), inks.header);

    auto status = statusArea;
    if (shownWarning) // something needs attention: a mark, and the words at full strength
    {
        g.setColour (inks.clip);
        g.fillRect (status.removeFromLeft (10).withSizeKeepingCentre (10, 10));
        status.removeFromLeft (8);
    }
    g.setColour (shownWarning ? inks.ink : inks.quiet);
    g.setFont (shownWarning ? type::medium (type::value) : type::regular (type::value));
    g.drawFittedText (shownStatus, status, juce::Justification::centredLeft, 1, 0.9f);

    // The maker's name, small, at the end of the line.
    {
        const auto brand = juce::String::fromUTF8 ("\xc3\x84" "f" "\xc3\x84" "X"), version = juce::String (AFAX_VERSION_STRING);
        const auto brandFont = type::semibold (type::value), versionFont = type::regular (type::small);
        const int w = juce::roundToInt (type::width (versionFont, version));
        g.setColour (inks.quiet);
        g.setFont (versionFont);
        g.drawText (version, brandArea.withTrimmedTop (2), juce::Justification::centredRight);
        g.setColour (inks.ink);
        g.setFont (brandFont);
        g.drawText (brand, brandArea.withTrimmedRight (w + 6), juce::Justification::centredRight);
    }

    if (shownMatching)
    {
        g.setColour (inks.quiet);
        g.setFont (type::regular (type::label));
        g.drawText ((shownMatchDb >= 0.0f ? "+" : "") + juce::String (shownMatchDb, 1) + " dB", matchInfoArea, juce::Justification::centredLeft);
    }

    if (hasInstrument())
        drawInstrument (g);
    drawMeter (g, inMeterArea, inLevelDb, "In");
    drawMeter (g, outMeterArea, outLevelDb, "Out");
    if (showGr)
        drawGainReduction (g, grArea);
}

void EditorView::drawInstrument (juce::Graphics& g)
{
    const auto& effect = processor.getEffectHost().get ((int) shownEffect);
    const juce::Graphics::ScopedSaveState save (g);
    const Reading reading { effect, processor.getState(), shownBypassed ? effect.getStatusText() : shownStatus, shownGauge, grShownDb,
                            bandGrShownDb, history, scope, processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0,
                            fixedClock >= 0.0 ? fixedClock : clock, ! shownBypassed };
    getLook (shownEffect).drawInstrument (g, areas, theme.getInks(), reading);
}

void EditorView::drawMeter (juce::Graphics& g, juce::Rectangle<int> area, const float* levelsDb, const juce::String& label)
{
    // Ink for level, amber for the last 6 dB, and the clip colour above full scale: the same in every theme.
    const auto& inks = theme.getInks();
    auto r = area.toFloat();
    g.setColour (inks.quiet);
    g.setFont (type::regular (type::small));
    g.drawText (label, r.removeFromBottom (16.0f).expanded (8.0f, 0.0f), juce::Justification::centredBottom);
    r.removeFromBottom (3.0f);

    auto y = [&r] (float db) { return r.getBottom() - r.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); };
    const float barW = (r.getWidth() - 2.0f) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto bar = r.withWidth (barW).translated ((float) ch * (barW + 2.0f), 0.0f);
        const float level = levelsDb[ch];
        auto part = [&] (float fromDb, float toDb, juce::Colour colour)
        {
            const float top = y (juce::jmin (level, toDb));
            if (level > fromDb)
            {
                g.setColour (colour);
                g.fillRect (bar.withTop (top).withBottom (y (fromDb)));
            }
        };
        g.setColour (inks.line);
        g.fillRect (bar);
        part (-60.0f, -6.0f, inks.quiet);
        part (-6.0f, 0.0f, inks.light ? juce::Colour (0xffd98a00) : juce::Colour (0xffffb52e));
        part (0.0f, 6.0f, inks.clip);
    }
    g.setColour (inks.plate);
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f })
        g.fillRect (r.getX(), y (db) - 0.5f, r.getWidth(), 1.0f);
}

void EditorView::drawGainReduction (juce::Graphics& g, juce::Rectangle<int> area)
{
    // The figure over bars that grow downwards.
    const auto& inks = theme.getInks();
    auto r = area.toFloat();
    g.setColour (inks.quiet);
    g.setFont (type::medium (type::label));
    g.drawText ("GR", r.removeFromTop (18.0f), juce::Justification::centred);
    g.setColour (inks.ink);
    g.setFont (type::medium (type::value));
    g.drawText (grShownDb < 0.05f ? "0.0" : "-" + juce::String (grShownDb, 1), r.removeFromTop (18.0f), juce::Justification::centred);
    r.removeFromTop (6.0f);

    const float maxDb = 24.0f;
    const bool bands = ! bandGrShownDb.empty();
    const auto& effect = processor.getEffectHost().get ((int) shownEffect);
    auto names = r.removeFromBottom (bands ? 16.0f : 0.0f);
    const size_t count = bands ? bandGrShownDb.size() : 1;
    auto bars = bands ? r : r.withTrimmedRight (20.0f);
    const float cell = bars.getWidth() / (float) count;
    for (size_t k = 0; k < count; ++k)
    {
        const auto column = bars.withX (bars.getX() + cell * (float) k).withWidth (cell);
        const auto bar = column.withSizeKeepingCentre (9.0f, column.getHeight());
        g.setColour (inks.line);
        g.fillRect (bar);
        g.setColour (inks.signal);
        g.fillRect (bar.withHeight (bar.getHeight() * juce::jlimit (0.0f, 1.0f, (bands ? bandGrShownDb[k] : grShownDb) / maxDb)));
        g.setColour (inks.plate);
        for (float db : { 3.0f, 6.0f, 12.0f, 18.0f })
            g.fillRect (bar.getX(), bar.getY() + bar.getHeight() * db / maxDb, bar.getWidth(), 1.0f);
        g.setColour (inks.quiet);
        g.setFont (type::regular (type::small));
        if (bands)
            g.drawText (effect.getGainReductionBandName ((int) k), names.withX (column.getX()).withWidth (cell), juce::Justification::centredBottom);
        else
            for (float db : { 3.0f, 6.0f, 12.0f, 18.0f, 24.0f })
                g.drawText (juce::String ((int) db), juce::Rectangle<float> (bar.getRight() + 6.0f, bar.getY() + bar.getHeight() * db / maxDb - (db > 20.0f ? 12.0f : 7.0f), 18.0f, 14.0f),
                            juce::Justification::centredLeft);
    }
}

//==============================================================================
void EditorView::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (64);
    stripArea = r.removeFromTop (32);
    footerArea = r.removeFromBottom (120);
    bodyArea = r;

    // Header: what it is, which preset, on or off.
    auto header = headerArea.reduced (margin, 0);
    iconArea = header.removeFromLeft (40).withSizeKeepingCentre (40, 40);
    header.removeFromLeft (8);
    effectSelector.setBounds (header.removeFromLeft (332).withSizeKeepingCentre (332, 40));
    header.removeFromLeft (12);
    bypassButton.setBounds (header.removeFromRight (72).withSizeKeepingCentre (72, 30));
    header.removeFromRight (20);
    savePreset.setBounds (header.removeFromRight (52).withSizeKeepingCentre (52, 32));
    header.removeFromRight (2);
    nextPreset.setBounds (header.removeFromRight (28).withSizeKeepingCentre (28, 32));
    header.removeFromRight (2);
    prevPreset.setBounds (header.removeFromLeft (28).withSizeKeepingCentre (28, 32));
    header.removeFromLeft (2);
    presetBox.setBounds (header.withSizeKeepingCentre (header.getWidth(), 32));

    // Under it: Simple or Advanced, the status line and the maker's name.
    auto strip = stripArea.reduced (margin, 0);
    simpleButton.setBounds (strip.removeFromLeft (58));
    strip.removeFromLeft (12);
    advancedButton.setBounds (strip.removeFromLeft (78));
    strip.removeFromLeft (28);
    brandArea = strip.removeFromRight (90);
    statusArea = strip;

    // Footer: the signal path on the left (in, input, mix, output, out), the tools on the right.
    auto foot = footerArea.reduced (margin, 0).withTrimmedTop (12).withTrimmedBottom (10);
    auto place = [&foot] (Knob& k)
    {
        auto b = foot.removeFromLeft (80);
        k.label.setBounds (b.removeFromTop (18));
        k.slider.setBounds (b);
    };
    place (amountKnob);
    foot.removeFromLeft (22);
    inMeterArea = foot.removeFromLeft (14);
    foot.removeFromLeft (4);
    place (inKnob);
    place (mixKnob);
    place (outKnob);
    foot.removeFromLeft (4);
    outMeterArea = foot.removeFromLeft (14);

    foot.removeFromLeft (30);
    const int gap = 16, column = (foot.getWidth() - 2 * gap) / 3;
    auto rows = [] (juce::Rectangle<int> c, juce::Component& label)
    {
        label.setBounds (c.removeFromTop (18));
        c.removeFromTop (4);
        const auto first = c.removeFromTop (30);
        c.removeFromTop (6);
        return std::pair { first, c.removeFromTop (30) };
    };
    {
        auto [slots, undo] = rows (foot.removeFromLeft (column), compareLabel);
        const int w = (slots.getWidth() - 2 * (Lines::numLines - 1)) / Lines::numLines;
        for (auto& b : lineButtons)
        {
            b.setBounds (slots.removeFromLeft (w));
            slots.removeFromLeft (2);
        }
        undoButton.setBounds (undo.removeFromLeft (2 * w + 2));
        redoButton.setBounds (undo.withTrimmedLeft (2).withWidth (2 * w + 2));
    }
    foot.removeFromLeft (gap);
    {
        auto [set, match] = rows (foot.removeFromLeft (column), levelLabel);
        setLevelButton.setBounds (set);
        matchButton.setBounds (match.removeFromLeft (102));
        matchInfoArea = match;
    }
    foot.removeFromLeft (gap);
    {
        auto [delta, focus] = rows (foot, listenLabel);
        deltaButton.setBounds (delta);
        focusButton.setBounds (focus.removeFromLeft (focus.getWidth() / 2 - 1));
        motionButton.setBounds (focus.withTrimmedLeft (2));
    }

    layoutBody();
}

void EditorView::layoutBody()
{
    const auto before = areas.graph;
    const auto& look = getLook (shownEffect);
    areas = { getLocalBounds().toFloat(), headerArea.toFloat(), bodyArea.toFloat(), footerArea.toFloat(), {}, {} };
    auto r = bodyArea.reduced (margin, 8);

    // The bar can go when the instrument itself shows the reduction.
    showGr = processor.getEffectHost().get ((int) shownEffect).hasGainReductionMeter() && (advanced || ! look.showsReduction);
    grArea = {};
    if (showGr)
    {
        grArea = r.removeFromRight (48);
        r.removeFromRight (16);
    }
    // In Advanced, the display above the controls takes the height that leaves whole rows of controls showing.
    auto snapped = [this] (juce::Rectangle<int> area, int wanted, int gap)
    {
        const int room = area.getHeight() - gap, row = ParamPanel::minGroupRow;
        if (panel == nullptr || panel->getContentHeight (area.getWidth()) <= room - wanted)
            return wanted;
        return room - row * juce::jmax (1, juce::roundToInt ((float) (room - wanted) / (float) row));
    };
    if (focusBar != nullptr)
    {
        focusBar->setBounds (r.removeFromTop (FocusBar::height));
        r.removeFromTop (8);
    }
    if (motionBar != nullptr)
    {
        motionBar->setBounds (r.removeFromTop (MotionBar::height));
        r.removeFromTop (8);
    }
    const int bars = (focusBar != nullptr ? 1 : 0) + (motionBar != nullptr ? 1 : 0), display = 164 - 32 * bars;
    if (! advanced && look.drawInstrument != nullptr)
    {
        // The instrument: an object from the theme beside a graph, together as wide as the controls.
        auto strip = r.removeFromTop (display);
        r.removeFromTop (8);
        areas.object = strip.removeFromLeft (strip.getHeight()).toFloat();
        strip.removeFromLeft (16);
        if (loudness != nullptr)
        {
            loudness->setBounds (strip.removeFromRight (LoudnessView::columnWidth));
            strip.removeFromRight (8);
        }
        areas.graph = strip.toFloat();
        if (gainHistory != nullptr)
            gainHistory->setBounds (strip);
        if (noteDial != nullptr)
            noteDial->setBounds (areas.object.toNearestInt());
    }
    else if (gainHistory != nullptr)
    {
        gainHistory->setBounds (r.removeFromTop (snapped (r, 92, 6)));
        r.removeFromTop (6);
    }
    if (advanced && loudness != nullptr)
    {
        loudness->setBounds (r.removeFromTop (LoudnessView::rowHeight));
        r.removeFromTop (6);
    }
    if (curve != nullptr)
    {
        const int below = maisteriStrip != nullptr ? 8 + 46 + 6 : 8;
        curve->setBounds (r.removeFromTop (advanced ? snapped (r, maisteriStrip != nullptr ? 110 : 150, below) : maisteriStrip != nullptr ? (motionBar != nullptr ? 84 : 108) : display));
        r.removeFromTop (8);
    }
    if (maisteriStrip != nullptr)
    {
        maisteriStrip->setBounds (r.removeFromTop (46));
        r.removeFromTop (6);
    }
    if (cabinetStrip != nullptr)
    {
        cabinetStrip->setBounds (r.removeFromBottom (CabinetStrip::height));
        r.removeFromBottom (4);
    }
    viewport.setBounds (r);
    if (before != areas.graph)
        plateCache = {};

    if (panel != nullptr)
    {
        int w = r.getWidth();
        int h = r.getHeight();
        if (advanced)
        {
            const int content = panel->getContentHeight (w);
            if (content > h)
            {
                w -= viewport.getScrollBarThickness() + 4;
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
    chainBar = std::make_unique<ChainBar> (p, theme);
    addAndMakeVisible (*chainBar);
    showSelectedEffect();
    chainBar->onChange = [this] { showSelectedEffect(); };

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    // It opens on the screen where the mouse has just clicked.
    const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (juce::Desktop::getInstance().getMainMouseSource().getScreenPosition());
    const float scale = openingScale (p, screen != nullptr ? screen->userBounds : juce::Rectangle<float>());
    setSize (juce::roundToInt (baseWidth * scale), juce::roundToInt (baseHeight * scale));
    openedWidth = getWidth();
}

float AfaxEditor::openingScale (AfaxProcessor& p, juce::Rectangle<float> room)
{
    float scale = p.getWindowScale() > 0.0f ? p.getWindowScale() : (float) p.getLastWindowSize().get();
    if (! room.isEmpty()) // the host has a frame around it, and a title
        scale = juce::jmin (scale, (room.getWidth() - 16.0f) / (float) baseWidth, (room.getHeight() - 32.0f) / (float) baseHeight);
    return juce::jlimit (0.75f, 2.0f, scale);
}

AfaxEditor::~AfaxEditor()
{
    if (wasResized)
        afaxProcessor.getLastWindowSize().set (afaxProcessor.getWindowScale());
    chainBar->onChange = nullptr;
    view->removeMouseListener (this);
    view.reset();
    chainBar.reset();
    setLookAndFeel (nullptr);
}

void AfaxEditor::showSelectedEffect()
{
    auto& stack = afaxProcessor.getStack();
    const auto layout = stack.getLayout();
    const auto unit = layout[(size_t) juce::jlimit (0, (int) layout.size() - 1, stack.getSelected())];
    if (unit == shown && view != nullptr)
        return;
    if (view != nullptr)
        view->removeMouseListener (this);
    view.reset();
    shown = unit; // kept alive for as long as its controls are on screen
    view = std::make_unique<EditorView> (*unit, theme);
    addAndMakeVisible (*view, 0);
    view->addMouseListener (this, true);
    resized();
}

void AfaxEditor::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        const auto id = c->getProperties()[paramIdProperty].toString();
        if (id.isEmpty())
            continue;
        const bool ofChain = id == ParamIDs::bypass || id == ParamIDs::delta || id == ParamIDs::gainMatch;
        if (! shown->isAddedEffect() || ofChain)
            showHostMenu (afaxProcessor.getState().getParameter (id));
        else if (id != ParamIDs::effect)
            showAutomationMenu (id);
        return;
    }
}

void AfaxEditor::showHostMenu (juce::RangedAudioParameter* parameter)
{
    if (getHostContext() != nullptr && parameter != nullptr)
        if (auto menu = getHostContext()->getContextMenuForParameter (parameter))
            menu->showNativeMenu (getMouseXYRelative());
}

/** The host doesn't know the controls of an added effect. A Stack Control stands in for the ones to automate. */
void AfaxEditor::showAutomationMenu (const juce::String& id)
{
    auto& stack = afaxProcessor.getStack();
    const int control = stack.controlFor (*shown, id), next = stack.getFreeControl();
    juce::PopupMenu m;
    m.setLookAndFeel (&theme);
    if (control >= 0)
    {
        m.addSectionHeader ("Automated as Stack Control " + juce::String (control + 1));
        if (getHostContext() != nullptr)
            m.addItem (2, "The host's menu for it");
        m.addItem (3, "Stop automating");
    }
    else if (next >= 0)
        m.addItem (1, "Automate this control (as Stack Control " + juce::String (next + 1) + ")");
    else
        m.addItem (4, "All " + juce::String (Stack::numControls) + " Stack Controls are in use", false);

    juce::Component::SafePointer<AfaxEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe, unit = shown, id, control] (int result)
    {
        if (safe == nullptr)
            return;
        auto& s = safe->afaxProcessor.getStack();
        if (result == 1)
            s.automate (unit, id);
        else if (result == 2)
            safe->showHostMenu (&s.getControl (control));
        else if (result == 3)
            s.stopAutomating (control);
    });
}

void AfaxEditor::resized()
{
    if (view == nullptr)
        return;
    if (openedWidth > 0 && std::abs (getWidth() - openedWidth) > 4) // less than that is a host's rounding, not somebody's choice
        wasResized = true;
    if (wasResized)
        afaxProcessor.setWindowScale ((float) getWidth() / (float) baseWidth);
    const auto scale = juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth, (float) getHeight() / (float) baseHeight);
    chainBar->setBounds (0, 0, baseWidth, ChainBar::height);
    chainBar->setTransform (scale);
    view->setBounds (0, ChainBar::height, EditorView::baseWidth, EditorView::baseHeight);
    view->setTransform (scale);
}

} // namespace afax
