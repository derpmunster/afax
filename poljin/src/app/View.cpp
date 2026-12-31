#include "View.h"
#include <cmath>

namespace poljin::app {

using ui::font;
using ui::write;
namespace colours = ui::colours;

static constexpr const char *kWelcomed = "welcomed", *kFolder = "folder", *kWindow = "window";

//==============================================================================
void Choice::set (std::vector<Place> places, int index, const juce::String& otherwise)
{
    places_ = std::move (places);
    index_ = index >= 0 && index < static_cast<int> (places_.size()) ? index : -1;
    otherwise_ = otherwise;
    setTitle (getName() + ": " + shown());
    repaint();
}

void Choice::paintButton (juce::Graphics& g, bool over, bool down)
{
    ui::MenuView v;
    v.area = getLocalBounds().toFloat();
    v.text = shown();
    v.places = juce::jmax (1, static_cast<int> (places_.size()));
    v.place = juce::jmax (0, index_);
    v.list = true;
    v.dim = places_.empty();
    v.over = over;
    v.down = down;
    v.keys = hasKeyboardFocus (false);
    ui::draw::menu (g, v);
}

void Choice::clicked()
{
    if (places_.empty()) return;
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    for (std::size_t i = 0; i < places_.size(); ++i)
        m.addItem (places_[i].name, true, static_cast<int> (i) == index_, [safe = SafePointer<Choice> (this), i]
        {
            if (safe == nullptr || i >= safe->places_.size()) return;
            const auto pick = safe->places_[i].pick; // which may replace the list
            pick();
        });
    m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withTargetComponent (this).withMinimumWidth (getWidth()));
}

//==============================================================================
SoundButton::SoundButton (Sound& s) : Button ("Turn sound on"), sound_ (s)
{
    setMouseClickGrabsKeyboardFocus (false);
    setTitle (getButtonText());
    update();
}

void SoundButton::update()
{
    const juce::String now = sound_.isOn() ? "Turn sound off" : "Turn sound on";
    setEnabled (sound_.device() != nullptr);
    if (now == getButtonText()) return;
    setButtonText (now);
    setTitle (now);
    repaint();
}

void SoundButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat();
    ui::draw::button (g, area, getButtonText(), isEnabled(), over, down, hasKeyboardFocus (false));
    if (sound_.isOn() || ! isEnabled() || hasKeyboardFocus (false)) return;
    g.setColour (colours::lamp);
    g.drawRoundedRectangle (area.reduced (1.0f), 4.0f, 2.0f);
}

void SoundButton::clicked()
{
    sound_.setOn (! sound_.isOn());
    update();
}

//==============================================================================
// Every open input has a little noise. Five seconds of perfect zeros mean that the system keeps the sound to itself.
static constexpr int kStill = 5 * 25;
#if JUCE_MAC
static constexpr const char* kNothing = "Nothing comes in. Allow Poljin in System Settings, Privacy & Security, Microphone";
#elif JUCE_WINDOWS
static constexpr const char* kNothing = "Nothing comes in. Allow desktop apps in Settings, Privacy & security, Microphone";
#else
static constexpr const char* kNothing = "Nothing comes in. Check the cable, and the input that is chosen here";
#endif
static constexpr int kLabel = 140, kEdge = 24, kRow = 36;
static constexpr const char* const rowNames[] { "Driver", "Input device", "Guitar is on", "Output device", "Outputs", "Sample rate", "Buffer" };

SoundCard::SoundCard (Sound& s) : sound_ (s), sound_button_ (s)
{
    for (std::size_t i = 0; i < rows_.size(); ++i)
    {
        rows_[i] = std::make_unique<Choice> (rowNames[i]);
        addAndMakeVisible (*rows_[i]);
    }
    row (Driver).setHelpText ("How Poljin reaches the devices. The one with the least delay comes first");
    row (Channel).setHelpText ("The socket that your guitar is plugged into. It is heard in both ears");
    row (Buffer).setHelpText ("A small buffer gives less delay. A bigger one stops crackling");
    addAndMakeVisible (sound_button_);
    addAndMakeVisible (close_);
    close_.onClick = [this] { if (onClose) onClose(); };
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    setWelcome (false);
    refresh();
    sound_.devices().addChangeListener (this);
}

SoundCard::~SoundCard() { sound_.devices().removeChangeListener (this); }

void SoundCard::setWelcome (bool on)
{
    welcome_ = on;
    setTitle (on ? "Welcome to Poljin" : "Audio settings");
    repaint();
}

/** What a driver's name means. */
static juce::String driverName (const juce::String& type)
{
    if (type.contains ("Low Latency")) return "Windows, short delay";
    if (type.contains ("Exclusive"))   return "Windows, shortest delay (silences other programs)";
    if (type == "Windows Audio")       return "Windows, normal";
    return type;
}

static juce::String channelName (const juce::StringArray& names, int i, const juce::String& word)
{
    const auto number = juce::String (i + 1), own = names[i].trim();
    const bool saysNothing = own.isEmpty() || own.retainCharacters ("0123456789") == number;
    return word + " " + number + (saysNothing ? juce::String() : " (" + own + ")");
}

void SoundCard::refresh()
{
    auto& devices = sound_.devices();
    const auto now = sound_.setup();
    auto* device = sound_.device();
    const auto* type = devices.getCurrentDeviceTypeObject();

    std::vector<Choice::Place> places;
    int index = -1;
    for (auto* t : devices.getAvailableDeviceTypes())
    {
        if (t->getTypeName() == devices.getCurrentAudioDeviceType()) index = static_cast<int> (places.size());
        places.push_back ({ driverName (t->getTypeName()), [this, name = t->getTypeName()] { tried (sound_.changeType (name)); } });
    }
    row (Driver).set (std::move (places), index, "None");

    for (const bool input : { true, false })
    {
        places = {};
        const auto names = type != nullptr ? type->getDeviceNames (input) : juce::StringArray();
        for (const auto& name : names)
            places.push_back ({ name, [this, name, input]
            {
                change ([&] (Sound::Setup& s)
                {
                    (input ? s.inputDeviceName : s.outputDeviceName) = name;
                    (input ? s.useDefaultInputChannels : s.useDefaultOutputChannels) = false;
                    auto& channels = input ? s.inputChannels : s.outputChannels;
                    channels.clear();
                    channels.setRange (0, input ? 1 : 2, true);
                });
            } });
        row (input ? Input : Output).set (std::move (places), names.indexOf (input ? now.inputDeviceName : now.outputDeviceName), names.isEmpty() ? "None found" : "Choose one");
    }

    places = {};
    index = -1;
    const auto ins = device != nullptr ? device->getInputChannelNames() : juce::StringArray();
    const auto useInputs = [this] (int first, int count) { change ([=] (Sound::Setup& s) { s.useDefaultInputChannels = false; s.inputChannels.clear(); s.inputChannels.setRange (first, count, true); }); };
    for (int i = 0; i < ins.size(); ++i)
    {
        if (now.inputChannels.countNumberOfSetBits() == 1 && now.inputChannels[i]) index = static_cast<int> (places.size());
        places.push_back ({ channelName (ins, i, "Input"), [=] { useInputs (i, 1); } });
    }
    for (int i = 0; i + 1 < ins.size(); i += 2)
    {
        if (now.inputChannels.countNumberOfSetBits() == 2 && now.inputChannels[i] && now.inputChannels[i + 1]) index = static_cast<int> (places.size());
        places.push_back ({ "Inputs " + juce::String (i + 1) + " and " + juce::String (i + 2) + ", in stereo", [=] { useInputs (i, 2); } });
    }
    row (Channel).set (std::move (places), index, "None");

    places = {};
    index = -1;
    const auto outs = device != nullptr ? device->getOutputChannelNames() : juce::StringArray();
    for (int i = 0; i + 1 < outs.size(); i += 2)
    {
        if (now.outputChannels[i]) index = static_cast<int> (places.size());
        places.push_back ({ "Outputs " + juce::String (i + 1) + " and " + juce::String (i + 2),
                            [=, this] { change ([=] (Sound::Setup& s) { s.useDefaultOutputChannels = false; s.outputChannels.clear(); s.outputChannels.setRange (i, 2, true); }); } });
    }
    row (Outputs).set (std::move (places), index, outs.size() == 1 ? "One output" : "None");

    places = {};
    index = -1;
    if (device != nullptr)
        for (const double rate : device->getAvailableSampleRates())
        {
            if (rate < 44000 || rate > 193000) continue;
            if (std::abs (rate - device->getCurrentSampleRate()) < 1) index = static_cast<int> (places.size());
            places.push_back ({ juce::String (rate / 1000, juce::roundToInt (rate) % 1000 == 0 ? 0 : 1) + " kHz", [=, this] { change ([=] (Sound::Setup& s) { s.sampleRate = rate; }); } });
        }
    row (Rate).set (std::move (places), index, device != nullptr ? juce::String (device->getCurrentSampleRate() / 1000, 1) + " kHz" : juce::String ("None"));

    places = {};
    index = -1;
    const auto bufferName = [=] (int size) { return juce::String (size) + " samples (" + juce::String (1000.0 * size / device->getCurrentSampleRate(), 1) + " ms)"; };
    if (device != nullptr && device->getCurrentSampleRate() > 0)
        for (const int size : device->getAvailableBufferSizes())
        {
            if (size == device->getCurrentBufferSizeSamples()) index = static_cast<int> (places.size());
            places.push_back ({ bufferName (size), [=, this] { change ([=] (Sound::Setup& s) { s.bufferSize = size; }); } });
        }
    row (Buffer).set (std::move (places), index, device != nullptr && device->getCurrentSampleRate() > 0 ? bufferName (device->getCurrentBufferSizeSamples()) : juce::String ("None"));

    warning_ = wrong_.isNotEmpty() ? wrong_
             : sound_.trouble().isNotEmpty() ? sound_.trouble()
             : device == nullptr ? juce::String ("No audio device was found. Plug one in, and it shows up here")
             : ins.isEmpty() ? juce::String ("This computer has no audio input that Poljin may use")
             : still_ >= kStill ? juce::String (kNothing)
             : looksLikeMicrophone (now.inputDeviceName) ? juce::String ("If this input is a microphone, use headphones. Through speakers it can howl")
             : juce::String();
    setDescription (warning_);
    sound_button_.update();
    int shown = 0;
    for (int i = 0; i < kRows; ++i)
    {
        const bool on = i == Driver ? row (Driver).places().size() > 1 : i == Outputs ? row (Outputs).places().size() > 1 : true;
        rows_[static_cast<std::size_t> (i)]->setVisible (on);
        shown += on;
    }
    setSize (width, 244 + kRow * shown);
    resized();
    repaint();
}

void SoundCard::resized()
{
    auto area = getLocalBounds().reduced (kEdge, 0).withTrimmedTop (92);
    for (auto& r : rows_) if (r->isVisible()) r->setBounds (area.removeFromTop (kRow).withTrimmedLeft (kLabel).reduced (0, 4));
    meter_ = area.removeFromTop (kRow).withTrimmedLeft (kLabel).withSizeKeepingCentre (getWidth() - 2 * kEdge - kLabel, 8);
    auto bottom = getLocalBounds().reduced (kEdge, 18).removeFromBottom (32);
    sound_button_.setBounds (bottom.removeFromLeft (SoundButton::width));
    close_.setBounds (bottom.removeFromRight (juce::jmax (72, close_.idealWidth())));
}

void SoundCard::paint (juce::Graphics& g)
{
    ui::StepView v;
    v.area = getLocalBounds().toFloat();
    ui::draw::step (g, v); // the card alone
    auto area = getLocalBounds().toFloat().reduced (static_cast<float> (kEdge), 0);
    write (g, getTitle(), area.withTrimmedTop (16).withHeight (26), font (17, true), colours::light);
    write (g, welcome_ ? "Plug your guitar into your audio interface, and choose it here. Play, and the bar moves."
                       : "Choose where your guitar comes in and where you listen.", area.withTrimmedTop (42).withHeight (20), font (14), colours::soft);
    write (g, welcome_ ? "Then turn your speakers down, or put on headphones, and turn the sound on." : "Less delay needs a smaller buffer. If it crackles, choose a bigger one.",
           area.withTrimmedTop (62).withHeight (20), font (14), colours::soft);
    for (int i = 0; i < kRows; ++i)
        if (const auto& r = *rows_[static_cast<std::size_t> (i)]; r.isVisible())
            write (g, rowNames[i], r.getBounds().toFloat().withX (area.getX()).withWidth (kLabel - 12.0f), font (14), colours::soft);

    const auto track = meter_.toFloat();
    write (g, "Your guitar", track.withX (area.getX()).withWidth (kLabel - 12.0f).expanded (0, 8), font (14), colours::soft);
    g.setColour (colours::edge);
    g.fillRect (track);
    if (level_ > 0)
    {
        g.setColour (colours::lamp);
        g.fillRect (track.withWidth (track.getWidth() * level_));
    }
    auto below = juce::Rectangle<float> (area.getX() + kLabel, track.getBottom() + 12, area.getWidth() - kLabel, 20);
    if (const double ms = sound_.delayMs(); ms > 0)
        write (g, "About " + juce::String (juce::jmax (1, juce::roundToInt (ms))) + " ms from your string to your ear", below, font (14), colours::soft);
    if (warning_.isNotEmpty()) write (g, warning_, below.withX (area.getX()).withWidth (area.getWidth()).translated (0, 28), font (14, true), colours::light);
}

void SoundCard::visibilityChanged()
{
    if (! isVisible()) { stopTimer(); wrong_.clear(); return; }
    sound_.takePeak();
    level_ = 0;
    still_ = 0;
    refresh();
    startTimerHz (25);
}

void SoundCard::update()
{
    // From -54 dBFS up, and it falls slowly enough to be seen.
    const float peak = sound_.takePeak(), db = juce::Decibels::gainToDecibels (peak, -100.0f), now = juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
    const float to = juce::jmax (now, level_ - 0.03f);
    if (std::abs (std::exchange (level_, to) - to) > 0.001f) repaint (meter_.expanded (2));
    sound_button_.update();
    const bool was = still_ >= kStill;
    still_ = peak > 0 || sound_.device() == nullptr ? 0 : juce::jmin (still_ + 1, kStill);
    if (was != (still_ >= kStill)) refresh();
}

bool SoundCard::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress (juce::KeyPress::escapeKey)) return false;
    if (onClose) onClose();
    return true;
}

//==============================================================================
void View::Strip::paint (juce::Graphics& g)
{
    ui::draw::strip (g, getLocalBounds().toFloat());
    write (g, words, room.toFloat(), font (14), colours::soft);
}

View::View (Session& s) : session_ (s), sound_button_ (s.sound()), card_ (s.sound())
{
    setLookAndFeel (&look_);
    setOpaque (true);
    setWantsKeyboardFocus (true);
    editor_.reset (dynamic_cast<ui::Window*> (session_.processor().createEditorAndMakeActive()));
    jassert (editor_ != nullptr);
    editor_->setResizable (true, false); // the window has its own edges
    addAndMakeVisible (*editor_);
    addAndMakeVisible (strip_);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &sound_button_, &tempo_, &tap_, &open_, &save_, &settings_ }) strip_.addAndMakeVisible (*c);
    addChildComponent (shade_);
    shade_.addAndMakeVisible (card_);
    card_.setVisible (false);
    addChildComponent (ask_);
    ask_.onClosed = [this] { reach(); if (isShowing()) grabKeyboardFocus(); };
    open_.setHelpText ("Opens a file that was saved here: the board with all its versions, and the input. A single board is in the list of boards");
    save_.setHelpText ("Saves all of Poljin in a file: the board with its versions, and the input. Poljin also remembers it by itself. For a single board, use Save as in the list of boards");
    open_.onClick = [this] { askToOpen(); };
    save_.onClick = [this] { askToSave(); };
    tempo_.onValueChange = [this] { session_.sound().setTempo (tempo_.getValue()); };
    tap_.onTempo = [this] (double bpm) { tempo_.setValue (bpm, juce::sendNotificationSync); };
    settings_.onClick = [this] { showCard (! card_.isVisible()); };
    shade_.onClick = card_.onClose = [this] { showCard (false); };
    sound_button_.onClick = card_.soundButton().onClick = [this] { update(); card_.soundButton().update(); };
    update();
    startTimerHz (5);
    setSize (width, height);
    if (! session_.kept().getBoolValue (kWelcomed))
    {
        card_.setWelcome (true);
        showCard (true);
    }
}

View::~View()
{
    session_.processor().editorBeingDeleted (editor_.get());
    editor_ = nullptr;
    setLookAndFeel (nullptr);
}

void View::showCard (bool on)
{
    if (! on && card_.isVisible())
    {
        session_.kept().setValue (kWelcomed, true);
        card_.setWelcome (false);
    }
    shade_.setVisible (on);
    card_.setVisible (on);
    reach();
    if (on && card_.isShowing()) card_.grabKeyboardFocus();
    else if (! on && isShowing()) grabKeyboardFocus();
}

void View::reach()
{
    const bool under = card_.isVisible() || ask_.isVisible();
    editor_->setAccessible (! under);
    editor_->setEnabled (! under);
}

void View::focusGained (FocusChangeType)
{
    if (ask_.isVisible()) ask_.grabKeyboardFocus();
    else if (card_.isVisible()) card_.grabKeyboardFocus();
}

juce::String View::status() const
{
    auto& sound = session_.sound();
    if (sound.device() == nullptr) return "No audio device. Look in Audio settings";
    if (sound.trouble().isNotEmpty()) return "The audio device has stopped. Look in Audio settings";
    if (! sound.isOn()) return "Nothing is heard yet. Turn your speakers down first, or use headphones";
    const auto s = sound.setup();
    const auto from = s.inputDeviceName.isEmpty() ? juce::String ("No input") : s.inputDeviceName + ", input " + juce::String (s.inputChannels.findNextSetBit (0) + 1);
    return from + (s.inputChannels.countNumberOfSetBits() > 1 ? " and " + juce::String (s.inputChannels.getHighestBit() + 1) : juce::String());
}

void View::update()
{
    sound_button_.update();
    tempo_.setValue (session_.sound().tempo(), juce::dontSendNotification);
    if (auto now = status(); now != std::exchange (strip_.words, now)) strip_.repaint();
}

void View::resized()
{
    if (getWidth() < 1 || getHeight() < 1) return;
    const float w = static_cast<float> (getWidth()), h = static_cast<float> (getHeight());
    const float zoom = juce::jmin (w / static_cast<float> (width), h / static_cast<float> (height));
    auto area = getLocalBounds();
    const int top = juce::roundToInt (static_cast<float> (stripHeight) * zoom);
    editor_->setBounds (area.withTrimmedTop (top));
    shade_.setBounds (area.withTrimmedTop (top));
    const auto scale = juce::AffineTransform::scale (zoom);
    strip_.setTransform (scale);
    strip_.setBounds (0, 0, juce::roundToInt (std::ceil (w / zoom)), stripHeight);
    auto strip = strip_.getLocalBounds().reduced (24, 7);
    sound_button_.setBounds (strip.removeFromLeft (SoundButton::width));
    strip.removeFromLeft (14);
    tempo_.setBounds (strip.removeFromLeft (TempoBox::width));
    strip.removeFromLeft (4);
    tap_.setBounds (strip.removeFromLeft (TapButton::width));
    settings_.setBounds (strip.removeFromRight (settings_.idealWidth()));
    for (auto* b : { &save_, &open_ })
    {
        strip.removeFromRight (8);
        b->setBounds (strip.removeFromRight (b->idealWidth()));
    }
    strip_.room = strip.reduced (14, 0);
    ask_.setTransform (scale);
    ask_.setBounds (0, stripHeight, juce::roundToInt (std::ceil (w / zoom)), juce::roundToInt (std::ceil (h / zoom)) - stripHeight);
    card_.setTransform (scale);
    card_.setTopLeftPosition ((juce::roundToInt (w / zoom) - SoundCard::width) / 2, 60);
}

bool View::keyPressed (const juce::KeyPress& key)
{
    if (ask_.isVisible()) return ask_.keyPressed (key);
    if (card_.isVisible() && key == juce::KeyPress (juce::KeyPress::escapeKey)) { showCard (false); return true; } // wherever the keys are
    const auto command = juce::ModifierKeys::commandModifier;
    if (key == juce::KeyPress ('s', command, 0)) { askToSave(); return true; }
    if (key == juce::KeyPress ('o', command, 0)) { askToOpen(); return true; }
    return ! card_.isVisible() && editor_->keyPressed (key); // also while nothing in it has the keys
}

//==============================================================================
juce::File View::folder() const
{
    const juce::File last (session_.kept().getValue (kFolder));
    return last.isDirectory() ? last : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}

void View::say (const juce::String& title, const juce::String& words)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle (title).withMessage (words).withButton ("OK").withAssociatedComponent (this), nullptr);
}

void View::askToOpen()
{
    chooser_ = std::make_unique<juce::FileChooser> ("Open file", folder(), juce::String ("*") + Session::suffix);
    chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<View> (this)] (const juce::FileChooser& c)
    {
        const auto file = c.getResult();
        if (safe == nullptr || file == juce::File()) return;
        safe->session_.kept().setValue (kFolder, file.getParentDirectory().getFullPathName());
        safe->open (file);
    });
}

void View::openNow (const juce::File& file)
{
    if (const auto wrong = session_.open (file); wrong.isNotEmpty()) say ("This file can't be opened", wrong);
    update();
}

void View::open (const juce::File& file)
{
    if (const auto wrong = Session::check (file); wrong.isNotEmpty()) { say ("This file can't be opened", wrong); return; }
    if (! session_.isUnsaved()) { openNow (file); return; }
    showCard (false);
    ask_.ask ("Open \"" + file.getFileNameWithoutExtension() + "\"?", "What you have now isn't saved in a file. The board and its versions 1 to 4 will be replaced, and undo doesn't bring them back.", "Open",
              [this, file] { openNow (file); });
    reach();
    if (ask_.isShowing()) ask_.yesButton().grabKeyboardFocus();
}

void View::askToSave()
{
    chooser_ = std::make_unique<juce::FileChooser> ("Save file", folder().getChildFile (juce::String ("My Poljin") + Session::suffix), juce::String ("*") + Session::suffix);
    chooser_->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                           [safe = SafePointer<View> (this)] (const juce::FileChooser& c)
    {
        if (safe == nullptr || c.getResult() == juce::File()) return;
        const auto file = c.getResult().withFileExtension (Session::suffix);
        safe->session_.kept().setValue (kFolder, file.getParentDirectory().getFullPathName());
        if (const auto wrong = safe->session_.save (file); wrong.isNotEmpty()) safe->say ("This file wasn't saved", wrong);
    });
}

//==============================================================================
AppWindow::AppWindow (Session& s, bool onDesktop) : DocumentWindow ("Poljin", colours::felt, allButtons, onDesktop), session_ (s)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new View (s), true);
    setResizable (true, false);
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto screen = display != nullptr ? display->userBounds.toNearestInt() : juce::Rectangle<int> (1280, 800);
    setResizeLimits (juce::jmin (900, screen.getWidth()), juce::jmin (600, screen.getHeight()), 10000, 10000);
    // The first time: whole, also on a small laptop.
    const float zoom = juce::jmin (1.0f, 0.96f * static_cast<float> (screen.getWidth()) / static_cast<float> (View::width), 0.90f * static_cast<float> (screen.getHeight()) / static_cast<float> (View::height));
    centreWithSize (juce::roundToInt (zoom * static_cast<float> (View::width)), juce::roundToInt (zoom * static_cast<float> (View::height)));
    if (const auto last = session_.kept().getValue (kWindow); last.isNotEmpty()) restoreWindowStateFromString (last);
}

AppWindow::~AppWindow()
{
    session_.kept().setValue (kWindow, getWindowStateAsString());
    clearContentComponent();
}

void AppWindow::closeButtonPressed()
{
    if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit();
}

} // namespace poljin::app
