#pragma once

#include "Stack.h"
#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** The chain along the top of the window: one tile per effect, in the order the sound goes through
    them. Click a tile to see its controls, drag it to another place, click its square to switch it
    off. It looks the same whichever effect is shown, so it always reads as the same thing. */
class ChainBar final : public juce::Component, private juce::Timer
{
public:
    ChainBar (AfaxProcessor& mainEffect, Theme&);
    ~ChainBar() override;

    static constexpr int baseWidth = 900, height = 56, tileWidth = 90, tileHeight = 44;

    /** The chain or the chosen effect has changed; never called from inside a click on the effect's own controls. */
    std::function<void()> onChange;

    /** Runs one refresh now; for tools and tests. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::PopupMenu makeAddMenu() const;
    juce::PopupMenu makeTileMenu (int index) const;
    juce::PopupMenu makeStacksMenu() const;
    void choose (int menuResult, int index); // what an entry of these menus does

    /** Where a tile lands when it is let go at `x`: a gap, 0 to the number of effects. */
    int gapAt (int x) const;

    /** The bar's own colours: near black, whatever the faceplate below looks like. */
    struct Colours
    {
        static inline const juce::Colour back { 0xff1b1b1b }, key { 0xff363636 }, off { 0xff2d2d2d }, ink { 0xfff4f4f4 }, quiet { 0xffb4b4b4 };
    };

private:
    class Tile;
    class Key;

    void timerCallback() override { refresh(); }
    void show (juce::PopupMenu, juce::Component& below, int index);
    void showSaveDialog();
    void changed(); // after an edit made here
    int numberOfTiles() const { return (int) tiles.size(); }

    AfaxProcessor& processor;
    Stack& stack;
    Theme& theme;
    std::vector<std::unique_ptr<Tile>> tiles;
    std::unique_ptr<Key> addKey, stacksKey;
    unsigned shownVersion = 0;
    int dropGap = -1; // where the line is while a tile is dragged
    mutable std::vector<juce::File> listedFiles; // the user's own stacks, as the open menu shows them
    juce::Component::SafePointer<juce::AlertWindow> saveDialog;
};

} // namespace afax
