#pragma once

#include "PluginProcessor.h"
#include "Stack.h"
#include "ui/ChainBar.h"
#include "ui/FocusBar.h"
#include "ui/KnobSlider.h"
#include "ui/MotionBar.h"
#include "ui/NoteDial.h"
#include "ui/PresetBrowser.h"
#include "ui/ParamPanel.h"
#include "ui/ResponseCurve.h"
#include "ui/MaisteriStrip.h"
#include "ui/GainHistoryView.h"
#include "ui/CabinetStrip.h"
#include "ui/Look.h"
#include "ui/Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** One effect's controls, laid out at the 900x600 base size. AfaxEditor scales it as a unit,
    so every control, font and drawing stays in proportion at any window size. */
class EditorView final : public juce::Component, private juce::Timer
{
public:
    EditorView (AfaxProcessor&, Theme&);
    ~EditorView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Runs one UI refresh now (meters, instrument, analyser); for tools and tests. */
    void pollNow();

    /** Shows the loaded preset's name; clicking it opens the preset browser, and clicking again closes it. */
    struct PresetNameBox final : public juce::ComboBox
    {
        std::function<void()> onOpen;
        void showPopup() override
        {
            hidePopup();
            if (onOpen != nullptr)
                onOpen();
        }
        // One click, one call. A ComboBox opens when the button goes down and, because its own menu
        // isn't there by the time it comes up, once more then: a slow click closed the browser again.
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (isEnabled() && ! e.mods.isPopupMenu())
                showPopup();
        }
        void mouseDrag (const juce::MouseEvent&) override {}
        void mouseUp (const juce::MouseEvent&) override {}
    };

    /** Opens or closes the preset list over the effect's controls. */
    void showPresetBrowser (bool shouldShow);
    PresetBrowser* getPresetBrowser() const { return browser.get(); }

    static constexpr int baseWidth = 900;
    static constexpr int baseHeight = 600;
    static constexpr int margin = 24; // everything starts and ends on this line

    /** For pictures and films: instruments move by this clock instead of the computer's. */
    void setClock (double seconds) { fixedClock = seconds; }

private:
    void timerCallback() override;
    void applyEffect (EffectId id);
    void setFaceplate();
    void rebuildControls();
    void layoutBody();
    void setAdvanced (bool);
    bool isBypassed() const;
    std::pair<bool, float> getLevelMatch() const;
    bool updateStatus(); // true when the status line changed
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, const float* levelsDb, const juce::String& label);
    void drawInstrument (juce::Graphics&);
    void readScope();
    bool somethingToShow();
    bool hasInstrument() const { return ! areas.object.isEmpty(); }
    void drawGainReduction (juce::Graphics&, juce::Rectangle<int>);
    void refreshPresetList();
    void stepPreset (int delta);
    void showSaveDialog();
    void refreshWorkflowButtons();

    void refreshTools();
    /** Somebody picks a value of a menu or a switch. Is it more than that one control? Then the effect sets all of them, as one
        step to undo. */
    bool pick (const juce::String& controlId, int value);

    /** A button with a right-click: a Compare slot offers "copy here", Set Level goes back to zero. */
    struct LineButton final : public juce::TextButton
    {
        std::function<void()> onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onRightClick != nullptr)
                onRightClick();
            else
                juce::TextButton::mouseDown (e);
        }
    };

    struct Knob
    {
        KnobSlider slider;
        ControlLabel label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text);

    AfaxProcessor& processor;
    Theme& theme;
    EffectId shownEffect;
    bool shownBypassed = false;
    bool advanced = false;
    juce::String shownStatus;
    bool shownWarning = false;
    float shownGauge = -1.0f;

    juce::ComboBox effectSelector;
    std::unique_ptr<ChoiceAttachment> effectAttachment;
    ParamButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    ParamButton deltaButton { "Delta" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;
    juce::TextButton simpleButton { "Simple" }, advancedButton { "Advanced" };

    // Presets: < [name] > Save
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "Save" };
    PresetNameBox presetBox;
    PresetFilter presetFilter;
    std::unique_ptr<PresetBrowser> browser;
    juce::Component::SafePointer<juce::AlertWindow> saveDialog;
    std::vector<PresetManager::Entry> presetEntries;
    juce::String shownPresetName;

    // Tools in the footer: Compare (four sets of settings), Undo and Redo, level, and what to hear.
    ControlLabel compareLabel, levelLabel, listenLabel;
    std::array<LineButton, Lines::numLines> lineButtons;
    ParamButton matchButton { "Level Match" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> matchAttachment;
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    juce::Rectangle<int> matchInfoArea;
    double fixedClock = -1.0;
    float shownMatchDb = 0.0f;
    bool shownMatching = false;

    // Focus and Set Level, for every effect but Maisteri and Kuri-Kalle.
    ParamButton focusButton { "Focus" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> focusAttachment;
    std::unique_ptr<FocusBar> focusBar;
    LineButton setLevelButton;

    // Amount and Motion.
    Knob amountKnob;
    ParamButton motionButton { "Motion" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> motionAttachment;
    std::unique_ptr<MotionBar> motionBar;
    std::unique_ptr<NoteDial> noteDial;

    Knob inKnob, mixKnob, outKnob;

    std::unique_ptr<ResponseCurve> curve;
    std::unique_ptr<MaisteriStrip> maisteriStrip;
    std::unique_ptr<LoudnessView> loudness; // Kuri-Kalle's figures (Maisteri's are in its strip)
    std::unique_ptr<GainHistoryView> gainHistory;
    std::unique_ptr<CabinetStrip> cabinetStrip;
    std::unique_ptr<ParamPanel> panel;
    juce::Viewport viewport;

    float inLevelDb[2] { -100.0f, -100.0f }, outLevelDb[2] { -100.0f, -100.0f };
    float grShownDb = 0.0f;
    std::vector<float> bandGrShownDb; // one bar per band, for effects that work in bands
    bool showGr = false;

    juce::Rectangle<int> headerArea, stripArea, bodyArea, footerArea;
    juce::Rectangle<int> iconArea, statusArea, brandArea, inMeterArea, outMeterArea, grArea;
    Look::Areas areas;

    juce::Image plateCache; // the faceplate, drawn once
    float plateCacheScale = 0.0f;

    LevelHistory history;
    std::vector<float> scope, shownControls;
    int quietTicks = 0; // since the last sound or change
    double clock = 0.0, lastTick = 0.0; // seconds; the clock only runs while there is something to show

    juce::TooltipWindow tooltips { this, 600 };
};

/** The plugin's window: the chain along the top, and the controls of the chosen effect below it. */
class AfaxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AfaxEditor (AfaxProcessor&);
    ~AfaxEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    /** Right-click on a control: the host's menu for that parameter (automation, MIDI link...). */
    void mouseUp (const juce::MouseEvent&) override;

    EditorView& getView() { return *view; }
    ChainBar& getChainBar() { return *chainBar; }

    static constexpr int baseWidth = EditorView::baseWidth;
    static constexpr int baseHeight = EditorView::baseHeight + ChainBar::height;

    /** The scale of a new window: the one this project's window had, or the last one that somebody chose anywhere, as far as
        it fits on a screen with this much room (none: any). */
    static float openingScale (AfaxProcessor&, juce::Rectangle<float> room);

private:
    void showSelectedEffect();
    void showHostMenu (juce::RangedAudioParameter*);
    void showAutomationMenu (const juce::String& paramId);

    AfaxProcessor& afaxProcessor;
    Theme theme;
    Stack::Unit shown; // the effect that `view` controls
    std::unique_ptr<ChainBar> chainBar;
    std::unique_ptr<EditorView> view;
    int openedWidth = 0;
    bool wasResized = false; // by somebody, since it opened
};

} // namespace afax
