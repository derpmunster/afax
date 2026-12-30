// From Takatalvi's ui/PedalTile.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Controls.h"
#include "PedalArt.h"
#include <optional>

namespace poljin::ui {

/** What stands on the board draws itself, moves smoothly to its place, and tells the board of the hand on it. */
class Tile : public juce::Component
{
public:
    static constexpr int width = 142, height = 240;

    /** The board. Positions are on it. */
    struct Hand
    {
        virtual ~Hand() = default;
        virtual void press (Tile&) = 0;
        virtual void drag (Tile&, const juce::MouseEvent&) = 0;
        virtual void drop (Tile&, const juce::MouseEvent&) = 0;
        virtual void menu (Tile&, const juce::MouseEvent&) = 0;
        virtual void hover (Tile*) = 0;
    };

    Tile (Hand& h, std::optional<poljin::PedalId> p);

    /** Nothing for the amp. */
    const std::optional<poljin::PedalId> pedal;

    void setChosen (bool); ///< the keys go to this one, and Tab goes through its controls
    bool isChosen() const noexcept { return chosen_; }
    void setLifted (bool);
    bool isLifted() const noexcept { return lifted_; }

    void goTo (juce::Point<int> target) noexcept { target_ = target; }
    juce::Point<int> target() const noexcept { return target_; }
    void jump() { at_ = target_.toFloat(); setTopLeftPosition (target_); }
    void put (juce::Point<int> p) { at_ = p.toFloat(); setTopLeftPosition (p); }
    bool advance (double seconds); ///< true while it is still on its way

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hand_.hover (this); }
    void mouseExit (const juce::MouseEvent&) override { hand_.hover (nullptr); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void paintOverChildren (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

protected:
    void add (juce::Component& c) { addAndMakeVisible (c); c.setWantsKeyboardFocus (false); c.addMouseListener (&watch_, false); }
    void layKnobs (std::vector<std::unique_ptr<Knob>>&, juce::Rectangle<int>);

private:
    /** Hovering over a knob is still hovering over the pedal. */
    struct Watch final : juce::MouseListener
    {
        explicit Watch (Tile& t) : tile (t) {}
        void mouseEnter (const juce::MouseEvent&) override { tile.hand_.hover (&tile); }
        Tile& tile;
    };

    Hand& hand_;
    Watch watch_ { *this };
    juce::Point<int> target_;
    juce::Point<float> at_;
    bool chosen_ = false, lifted_ = false;
};

/** One pedal: its picture and name, its lamp, its knobs and its switch. */
class PedalTile final : public Tile
{
public:
    PedalTile (Hand&, poljin::PedalId, juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;

    Lamp* lamp() noexcept { return lamp_.get(); }
    std::vector<std::unique_ptr<Knob>>& knobs() noexcept { return knobs_; }
    ModeSwitch* modeSwitch() noexcept { return mode_.get(); }
    juce::String name() const { return name_; }

private:
    const poljin::PedalInfo& info_;
    const juce::String name_;
    std::unique_ptr<Lamp> lamp_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    std::unique_ptr<ModeSwitch> mode_;
    std::unique_ptr<juce::ParameterAttachment> on_;
    bool lit_ = true;
};

/** The amp and its cabinet. The pedals move, it does not. */
class AmpTile final : public Tile
{
public:
    AmpTile (Hand&, juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override { layKnobs (knobs_, getLocalBounds().withTrimmedTop (66).withTrimmedBottom (8)); }

private:
    std::vector<std::unique_ptr<Knob>> knobs_;
};

/** `Pakkanen`, or `Pakkanen 2` for the second copy. */
juce::String pedalName (poljin::PedalId);

/** "ped_pakkanen_1_drive", also "on" and "mode". */
juce::String parameterId (poljin::PedalId, std::string_view knob);

} // namespace poljin::ui
