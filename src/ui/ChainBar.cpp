#include "ChainBar.h"
#include "Pictograms.h"
#include "PluginProcessor.h"
#include "StackPresets.h"
#include "UndoKeys.h"

namespace afax
{

namespace
{
    juce::String utf8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

    // Menu results.
    enum : int { switchIt = 1, duplicateIt, removeIt, moveEarlier, moveLater, automateSwitch, saveStack, openFolder,
                 addFirst = 100, replaceFirst = 200, insertFirst = 300, stackFirst = 1000, fileFirst = 5000 };

    /** How the Stacks menu sorts the ready-made ones. Every preset category is in one of these. */
    struct StackGroup { const char *header, *name, *categories; };
    constexpr StackGroup stackGroups[] {
        { "For a job", "Vocals", "Vocal|Voice" },
        { nullptr, "Drums and bass", "Drums|Bass" },
        { nullptr, "Guitars, keys and synths", "Guitar|Acoustic|Keys|Synth|Strings" },
        { nullptr, "Mix, master and effects", "Mix Bus|Master|Send|Fix|FX" },
        { "One drum", "Kick", "Kick" },
        { nullptr, "Snare and clap", "Snare" },
        { nullptr, "Hats", "Hats" },
        { nullptr, "Cymbals", "Cymbals" },
        { nullptr, "Percussion", "Percussion" },
        { "For a genre", "Pop, hip-hop, R&B and funk", "Pop|Hip-Hop|R&B|Soul|Funk" },
        { nullptr, "Rock, metal and country", "Rock|Metal|Country|Shoegaze|Psychedelic" },
        { nullptr, "Electronic", "Electronic|House|Techno|Trance|Drum and Bass|Dubstep" },
        { nullptr, "Jazz, cinematic, ambient and dub", "Jazz|Cinematic|Ambient|Lo-Fi|Reggae" },
    };

    /** How the names of the stacks for NiilBongo's kits begin. They have menus of their own. */
    constexpr const char* niilBongo = "Drums: NiilBongo ";

    void addEffects (juce::PopupMenu& m, int firstId, int ticked = -1)
    {
        for (const auto& info : getAllEffects())
            m.addItem (firstId + (int) info.id, utf8 (getFullDisplayName (info.id)), (int) info.id != ticked, (int) info.id == ticked);
    }

    const char* const commandKey =
       #if JUCE_MAC
        "Cmd";
       #else
        "Ctrl";
       #endif
} // namespace

//==============================================================================
/** One effect of the chain. */
class ChainBar::Tile final : public juce::Component, public juce::SettableTooltipClient
{
    /** Moves the effect one place, for whom dragging is fiddly. */
    class Arrow final : public juce::Button
    {
    public:
        Arrow (Tile& t, int s) : juce::Button ({}), tile (t), step (s)
        {
            setWantsKeyboardFocus (false); // the tile has keys for it
            setMouseClickGrabsKeyboardFocus (false);
            onClick = [this] { tile.bar.arrowClicked (tile.index, step); };
        }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto [ground, ink] = tile.colours();
            const auto r = getLocalBounds().toFloat();
            if (isEnabled())
                g.fillAll (ground.interpolatedWith (ink, over || down ? 0.3f : 0.14f));
            const float x = r.getCentreX(), y = r.getCentreY(), w = 3.5f * (float) step;
            juce::Path p;
            p.addTriangle (x - w, y - 6.0f, x - w, y + 6.0f, x + w, y);
            g.setColour (isEnabled() ? ink : ground.interpolatedWith (ink, 0.3f));
            g.fillPath (p);
        }

        void mouseExit (const juce::MouseEvent& e) override
        {
            if (! e.source.isTouch()) // a finger leaves after every tap
                tile.bar.arrowLeft();
            juce::Button::mouseExit (e);
        }

    private:
        Tile& tile;
        const int step;
    };

public:
    Tile (ChainBar& b, int i) : bar (b), index (i)
    {
        addChildComponent (earlier);
        addChildComponent (later);
        setWantsKeyboardFocus (true);
        setMouseClickGrabsKeyboardFocus (true);
        setRepaintsOnMouseActivity (true);
    }

    bool update() // true when it looks different now
    {
        const auto layout = bar.stack.getLayout();
        if (index >= (int) layout.size())
            return false;
        auto& unit = *layout[(size_t) index];
        const State now { unit.getSelectedEffect(), unit.isUnitOn(), bar.processor.getState().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f,
                          bar.stack.getSelected() == index };
        if (const bool same = now == state; ! same || getTitle().isEmpty())
        {
            state = now;
            const auto name = utf8 (getEffectInfo (now.effect).displayName);
            setTitle (name + ", effect " + juce::String (index + 1) + " of " + juce::String (layout.size()) + (now.on ? "" : ", off"));
            earlier.setTitle ("Move " + name + " earlier");
            later.setTitle ("Move " + name + " later");
            earlier.setTooltip ("Move " + name + " one place earlier. Keep clicking to move it further.");
            later.setTooltip ("Move " + name + " one place later. Keep clicking to move it further.");
            setTooltip (utf8 (getFullDisplayName (now.effect)) + ". Click to see its controls, use the arrows or drag it to change the order, "
                        "click the square to switch it on or off. Right-click for more.");
            repaint();
        }
        // The level it sends on, falling back like the big meters.
        const float db = juce::Decibels::gainToDecibels (unit.getMeters().chainPeak.exchange (0.0f), -100.0f);
        levelDb = juce::jmax (db, levelDb - 1.2f);
        const int length = juce::roundToInt ((float) (getWidth() - 12) * juce::jlimit (0.0f, 1.0f, (levelDb + 60.0f) / 60.0f));
        if (length != shownLength)
        {
            shownLength = length;
            repaint (levelArea());
        }
        return true;
    }

    /** With one effect there is nothing to move, and the tile is lower. */
    void setMovable (int numTiles)
    {
        for (auto* a : { &earlier, &later })
            a->setVisible (numTiles > 1);
        earlier.setEnabled (index > 0);
        later.setEnabled (index < numTiles - 1);
    }

    void resized() override
    {
        earlier.setBounds (5, 46, 39, 23);
        later.setBounds (getWidth() - 44, 46, 39, 23);
    }

    /** What the tile is painted with now: ground and ink. */
    std::pair<juce::Colour, juce::Colour> colours() const
    {
        const Inks inks (getEffectInfo (state.effect).palette);
        const bool lit = state.on && ! state.bypassed;
        return { lit ? inks.header : Colours::off, lit ? inks.headerInk : Colours::quiet };
    }

    void paint (juce::Graphics& g) override
    {
        const auto& palette = getEffectInfo (state.effect).palette;
        const Inks inks (palette);
        const bool lit = state.on && ! state.bypassed;
        const auto [ground, ink] = colours();
        auto r = getLocalBounds().toFloat();

        // The one whose controls are below has a frame.
        if (state.selected)
        {
            g.setColour (Colours::ink);
            g.fillRect (r);
            r = r.reduced (2.0f);
            g.setColour (Colours::back);
            g.fillRect (r);
            r = r.reduced (1.0f);
        }
        else
            r = r.reduced (3.0f);
        const bool over = isMouseOver();
        g.setColour (over ? ground.interpolatedWith (ink, 0.1f) : ground);
        g.fillRect (r);

        drawPictogram (g, { 7.0f, 5.0f, 20.0f, 20.0f }, state.effect, ink, lit ? Theme::colourOnHeader (inks) : ink, ground);
        const auto lamp = lampArea().toFloat().withSizeKeepingCentre (11.0f, 11.0f);
        g.setColour (ink);
        if (state.on)
            g.fillRect (lamp);
        else
            g.drawRect (lamp, 1.5f);

        g.setFont (type::medium (type::label));
        g.drawFittedText (utf8 (getEffectInfo (state.effect).displayName), nameArea(), juce::Justification::centredLeft, 1, 0.9f);

        g.setColour (ink);
        g.fillRect (levelArea().withWidth (shownLength));
        if (hasKeyboardFocus (false))
            g.drawRect (r, 1.0f);
    }

    juce::Rectangle<int> nameArea() const { return { 7, 25, getWidth() - 14, 15 }; } // as far from the right edge as from the left
    juce::Rectangle<int> levelArea() const { return { 6, 42, getWidth() - 12, 2 }; }
    juce::Rectangle<int> lampArea() const { return { getWidth() - 26, 3, 23, 23 }; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        onLamp = ! e.mods.isPopupMenu() && lampArea().contains (e.getPosition());
        if (e.mods.isPopupMenu())
            bar.show (bar.makeTileMenu (index), *this, index);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || onLamp || (! dragging && e.getDistanceFromDragStart() < 6) || bar.numberOfTiles() < 2)
            return;
        dragging = true;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        const int place = bar.placeAt (e.getEventRelativeTo (&bar).x), gap = place == index ? -1 : place > index ? place + 1 : place;
        if (gap != bar.dropGap)
        {
            bar.dropGap = gap;
            bar.repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        bar.dropGap = -1;
        const bool dragged = std::exchange (dragging, false);
        bar.repaint();
        auto& b = bar; // the tile may be gone after an edit
        if (dragged)
        {
            b.stack.select (index);
            b.stack.move (index, b.placeAt (e.getEventRelativeTo (&b).x));
        }
        else if (onLamp)
        {
            if (lampArea().contains (e.getPosition()))
                b.stack.setOn (index, ! b.stack.isOn (index));
        }
        else if (getLocalBounds().contains (e.getPosition()))
            b.stack.select (index);
        b.changed();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        auto& b = bar;
        const int code = key.getKeyCode(), step = code == juce::KeyPress::leftKey ? -1 : code == juce::KeyPress::rightKey ? 1 : 0;
        if (step != 0 && key.getModifiers().isCommandDown())
        {
            b.stack.select (index);
            b.stack.move (index, index + step);
        }
        else if (step != 0)
            b.stack.select (index + step);
        else if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
            b.stack.remove (index);
        else if (code == juce::KeyPress::spaceKey)
            b.stack.setOn (index, ! b.stack.isOn (index));
        else if (code == juce::KeyPress::returnKey)
            b.stack.select (index);
        else
            return false;
        b.changed();
        if (const int now = b.stack.getSelected(); now < b.numberOfTiles() && b.isShowing())
            b.tiles[(size_t) now]->grabKeyboardFocus();
        return true;
    }

    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { auto& b = bar; b.stack.select (index); b.changed(); }));
    }

private:
    struct State
    {
        EffectId effect = EffectId::iikuu;
        bool on = true, bypassed = false, selected = false;
        bool operator== (const State& o) const { return effect == o.effect && on == o.on && bypassed == o.bypassed && selected == o.selected; }
    };

    ChainBar& bar;
    const int index;
    State state;
    float levelDb = -100.0f;
    int shownLength = 0;
    bool dragging = false, onLamp = false;
    Arrow earlier { *this, -1 }, later { *this, 1 };
};

/** "+ Add effect" and "Stacks". */
class ChainBar::Key final : public juce::Button
{
public:
    explicit Key (const juce::String& title) : juce::Button (title)
    {
        setButtonText (title);
        setTriggeredOnMouseDown (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto ink = isEnabled() ? Colours::ink : Colours::quiet.withMultipliedAlpha (0.6f);
        g.setColour (! isEnabled() ? Colours::back : over || down ? Colours::key.brighter (0.15f) : Colours::key);
        g.fillRect (r);
        g.setColour (ink);
        g.setFont (type::medium (type::value));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
        if (! isEnabled())
            g.drawRect (r, 1.0f);
        if (hasKeyboardFocus (true))
        {
            g.setColour (Colours::ink);
            g.drawRect (r, 1.5f);
        }
    }
};

//==============================================================================
ChainBar::ChainBar (AfaxProcessor& p, Theme& t) : processor (p.getMain()), stack (p.getStack()), theme (t)
{
    setOpaque (true);
    addKey = std::make_unique<Key> ("+");
    stacksKey = std::make_unique<Key> ("Stacks");
    addKey->onClick = [this] { show (makeAddMenu(), *addKey, stack.size()); };
    stacksKey->onClick = [this] { show (makeStacksMenu(), *stacksKey, 0); };
    stacksKey->setTooltip ("Ready-made chains for genres and jobs, and your own. Loading one replaces the chain; Undo brings yours back.");
    addAndMakeVisible (*addKey);
    addAndMakeVisible (*stacksKey);
    setSize (baseWidth, height);
    refresh();
    startTimerHz (20);
}

ChainBar::~ChainBar()
{
    stopTimer();
    if (saveDialog != nullptr) // it must not outlive the theme that draws it
    {
        saveDialog->setLookAndFeel (nullptr);
        saveDialog->exitModalState (0);
    }
}

void ChainBar::refresh()
{
    const auto version = stack.getVersion();
    const int n = stack.size();
    const bool isNew = version != shownVersion || n != numberOfTiles();
    if (n != numberOfTiles())
    {
        while (numberOfTiles() > n)
            tiles.pop_back();
        while (numberOfTiles() < n)
        {
            tiles.push_back (std::make_unique<Tile> (*this, numberOfTiles()));
            tiles.back()->setExplicitFocusOrder (numberOfTiles());
            addAndMakeVisible (*tiles.back());
        }
        const bool full = n >= Stack::maxUnits;
        addKey->setEnabled (! full);
        addKey->setTooltip (full ? "Eight effects is the most one chain can hold. Take one out to add another." : "Add an effect at the end of the chain");
        resized();
        repaint();
    }
    for (auto& t : tiles)
        t->update();
    if (isNew)
    {
        shownVersion = version;
        if (onChange != nullptr)
            onChange();
    }
}

void ChainBar::changed() { refresh(); }

void ChainBar::resized()
{
    auto r = getLocalBounds().reduced (24, 6);
    stacksKey->setBounds (r.removeFromRight (72));
    r.removeFromRight (8);
    r.setX (r.getX() - 3); // the first tile's colour starts on the margin
    for (auto& t : tiles)
    {
        const auto place = r.removeFromLeft (tileWidth);
        t->setBounds (numberOfTiles() > 1 ? place : place.withSizeKeepingCentre (tileWidth, 44));
        t->setMovable (numberOfTiles());
    }
    r.removeFromLeft (5);
    const bool roomy = r.getWidth() >= 110;
    addKey->setButtonText (roomy ? "+ Add effect" : "+");
    addKey->setTitle ("Add effect");
    const int addWidth = roomy ? 104 : juce::jmin (34, r.getWidth());
    addKey->setBounds (r.removeFromLeft (addWidth).withSizeKeepingCentre (addWidth, 38));
    stacksKey->setBounds (stacksKey->getBounds().withSizeKeepingCentre (72, 38));
}

void ChainBar::paint (juce::Graphics& g)
{
    g.fillAll (Colours::back);
    if (dropGap >= 0)
    {
        g.setColour (Colours::ink);
        g.fillRect (21 + dropGap * tileWidth - 1, 3, 3, height - 6);
    }
}

int ChainBar::placeAt (int x) const { return juce::jlimit (0, juce::jmax (0, numberOfTiles() - 1), (int) std::floor ((float) (x - 21) / (float) tileWidth)); }

void ChainBar::arrowClicked (int index, int step)
{
    const bool goesOn = run.tile == index && run.step == step && run.version == stack.getVersion();
    const int from = goesOn ? run.effect : index, to = from + step;
    if (to < 0 || to >= stack.size())
        return;
    stack.select (from);
    stack.move (from, to);
    changed();
    run = { index, step, to, stack.getVersion() };
}

bool ChainBar::keyPressed (const juce::KeyPress& key)
{
    if (! handleUndoKey (processor.getUndo(), key))
        return false;
    changed();
    return true;
}

//==============================================================================
juce::PopupMenu ChainBar::makeAddMenu() const
{
    juce::PopupMenu m;
    m.addSectionHeader ("Add at the end");
    addEffects (m, addFirst);
    return m;
}

juce::PopupMenu ChainBar::makeTileMenu (int index) const
{
    const auto layout = stack.getLayout();
    const int n = (int) layout.size();
    juce::PopupMenu m;
    if (index < 0 || index >= n)
        return m;
    const auto& unit = layout[(size_t) index];
    juce::PopupMenu replace, insert;
    addEffects (replace, replaceFirst, (int) unit->getSelectedEffect());
    addEffects (insert, insertFirst);
    auto item = [&m] (int id, const juce::String& text, bool enabled, const juce::String& keys)
    {
        juce::PopupMenu::Item i (text);
        i.itemID = id;
        i.isEnabled = enabled;
        i.shortcutKeyDescription = keys;
        m.addItem (std::move (i));
    };
    item (switchIt, unit->isUnitOn() ? "Switch off" : "Switch on", true, "Space");
    m.addSeparator();
    m.addSubMenu ("Replace with", replace);
    m.addSubMenu ("Add in front of it", insert, n < Stack::maxUnits);
    item (duplicateIt, "Duplicate", n < Stack::maxUnits, {});
    m.addSeparator();
    item (moveEarlier, "Move earlier", index > 0, juce::String (commandKey) + "+Left");
    item (moveLater, "Move later", index < n - 1, juce::String (commandKey) + "+Right");
    m.addSeparator();
    if (unit->isAddedEffect())
    {
        const int control = stack.controlFor (*unit, ParamIDs::bypass), next = stack.getFreeControl();
        if (control >= 0)
            m.addItem (automateSwitch, "Stop automating its switch (Stack Control " + juce::String (control + 1) + ")");
        else
            m.addItem (automateSwitch, next < 0 ? juce::String ("Automate its switch: all Stack Controls are in use")
                                                : "Automate its switch (as Stack Control " + juce::String (next + 1) + ")", next >= 0);
        m.addSeparator();
    }
    item (removeIt, "Remove", n > 1, "Delete");
    return m;
}

juce::PopupMenu ChainBar::makeStacksMenu() const
{
    juce::PopupMenu m;
    const auto& all = getStackPresets();
    auto addStack = [&all] (juce::PopupMenu& menu, size_t i, const juce::String& shown)
    {
        juce::PopupMenu::Item item (shown);
        item.itemID = stackFirst + (int) i;
        item.shortcutKeyDescription = juce::String (all[i].steps.size()) + " effects";
        menu.addItem (std::move (item));
    };
    for (const auto& group : stackGroups)
    {
        if (group.header != nullptr)
            m.addSectionHeader (group.header);
        const auto categories = juce::StringArray::fromTokens (group.categories, "|", {});
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i)
        {
            const auto name = juce::String::fromUTF8 (all[i].name);
            if (categories.contains (name.upToFirstOccurrenceOf (": ", false, false)) && ! name.startsWith (niilBongo))
                addStack (sub, i, name);
        }
        m.addSubMenu (group.name, sub);
    }
    // NiilBongo's kits, each with its tracks in order: "Drums: NiilBongo House 1, Kicks and Subs"
    std::vector<std::pair<juce::String, juce::PopupMenu>> kits;
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto name = juce::String::fromUTF8 (all[i].name);
        if (! name.startsWith (niilBongo))
            continue;
        const auto track = name.fromFirstOccurrenceOf (niilBongo, false, false);
        const auto kit = track.upToFirstOccurrenceOf (", ", false, false).upToLastOccurrenceOf (" ", false, false);
        if (kits.empty() || kits.back().first != kit)
            kits.push_back ({ kit, {} });
        addStack (kits.back().second, i, track.fromFirstOccurrenceOf (kit + " ", false, false));
    }
    juce::PopupMenu multitrack;
    for (const auto& [kit, tracks] : kits)
        multitrack.addSubMenu (kit, tracks);
    m.addSectionHeader ("One stack for each track");
    m.addSubMenu ("NiilBongo's multitrack kits", multitrack);
    m.addSeparator();
    listedFiles = stack.getUserFiles();
    juce::PopupMenu mine;
    for (size_t i = 0; i < listedFiles.size(); ++i)
        mine.addItem (fileFirst + (int) i, listedFiles[i].getFileNameWithoutExtension());
    m.addSubMenu ("My stacks", mine, ! listedFiles.empty());
    m.addItem (saveStack, "Save this chain as a stack...");
    m.addItem (openFolder, "Open the folder of my stacks", ! listedFiles.empty());
    return m;
}

void ChainBar::show (juce::PopupMenu menu, juce::Component& below, int index)
{
    menu.setLookAndFeel (&theme);
    juce::Component::SafePointer<ChainBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (below).withParentComponent (nullptr),
                        [safe, index] (int result) { if (safe != nullptr && result != 0) safe->choose (result, index); });
}

void ChainBar::choose (int result, int index)
{
    if (result >= fileFirst)
    {
        const auto i = (size_t) (result - fileFirst);
        if (i < listedFiles.size() && ! stack.loadFile (listedFiles[i]))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Stacks", "This file can't be read: " + listedFiles[i].getFullPathName());
    }
    else if (result >= stackFirst)
    {
        if (const auto i = (size_t) (result - stackFirst); i < getStackPresets().size())
            stack.load (getStackPresets()[i]);
    }
    else if (result >= insertFirst)
        stack.add (static_cast<EffectId> (result - insertFirst), index);
    else if (result >= replaceFirst)
    {
        stack.select (index);
        stack.replace (index, static_cast<EffectId> (result - replaceFirst));
    }
    else if (result >= addFirst)
        stack.add (static_cast<EffectId> (result - addFirst));
    else
        switch (result)
        {
            case switchIt:    stack.setOn (index, ! stack.isOn (index)); break;
            case duplicateIt: stack.duplicate (index); break;
            case removeIt:    stack.remove (index); break;
            case moveEarlier: stack.move (index, index - 1); break;
            case moveLater:   stack.move (index, index + 1); break;
            case automateSwitch:
                if (const auto layout = stack.getLayout(); index < (int) layout.size())
                {
                    const auto& unit = layout[(size_t) index];
                    if (const int control = stack.controlFor (*unit, ParamIDs::bypass); control >= 0)
                        stack.stopAutomating (control);
                    else
                        stack.automate (unit, ParamIDs::bypass);
                }
                break;
            case saveStack:  showSaveDialog(); break;
            case openFolder: stack.getUserFolder().revealToUser(); break;
            default: break;
        }
    changed();
}

void ChainBar::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Save stack", "Name this chain of " + juce::String (stack.size()) + (stack.size() == 1 ? " effect." : " effects."),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&theme);
    saveDialog = w;
    w->addTextEditor ("name", {}, "Name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ChainBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (result == 1 && safe != nullptr && name.isNotEmpty() && ! safe->stack.saveFile (name))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save stack",
                                                    "Could not write the file to " + safe->stack.getUserFolder().getFullPathName());
    }), true);
}

} // namespace afax
