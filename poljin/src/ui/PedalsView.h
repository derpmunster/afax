// From Takatalvi's ui/PedalsView.h at 38f3e2b, changed for Poljin.
#pragma once
#include <array>
#include "BoardEdit.h"
#include "BoardModel.h"
#include "PedalTile.h"

namespace poljin::ui {

/** What a quick knob moves, in plain words. Without `most`, all of it. */
juce::String quickWords (int quick, const poljin::QuickMap&, const poljin::BoardOrder&, int most = static_cast<int> (poljin::kMostTargets));
/** Whether it moves anything at all on this board. */
bool quickMoves (int quick, const poljin::QuickMap&, const poljin::BoardOrder&);

/** What lies on an empty board: the ways to a first sound. */
class StartCard final : public juce::Component
{
public:
    StartCard();
    void setSuggestsInput (bool); ///< the second line, about the input
    bool suggestsInput() const noexcept { return input_.isVisible(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    TextButton& chooseButton() noexcept { return choose_; }
    TextButton& inputButton() noexcept { return input_; }
    static constexpr int width = 720;

private:
    TextButton choose_ { "Choose a ready board" }, input_ { "Set input" };
};

/** The pedalboards. The signal goes from the string through the pedals, the amp and its cabinet to the
    output, in two rows that are read like text. Below them stand the five quick knobs, and the shelf with all pedals that are not in use.

    The model has the only true order. A drag shows what would happen and commits one order when it lands. */
class PedalsView final : public juce::Component,
                         public Tile::Hand,
                         private juce::ChangeListener
{
public:
    /** The smallest size it can be laid out in. */
    static constexpr int minWidth = 1180, minHeight = 692;

    PedalsView (BoardModel&, CabinetModel&);
    ~PedalsView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    /** Moves everything on by this much time. The screen's own clock calls it, and a test may. */
    void advance (double seconds);

    // For the tests, and for whoever wants to point at something.
    Tile* tileAt (int place) const;
    PedalTile* tileOf (poljin::PedalId) const;
    juce::Component& shelfCard (poljin::PedalType) const;
    juce::Point<int> placeCentre (int place) const { return cell (place) + juce::Point<int> (Tile::width / 2, Tile::height / 2); }
    int landing() const noexcept { return drag_ ? drag_->place : -1; }
    bool isDragging() const noexcept { return drag_.has_value(); }
    int chosenPlace() const noexcept { return chosen_; }
    void choose (int place);
    juce::String message() const { return message_; }
    /** What a control outside of it says about itself, or nothing. */
    void showHelp (const juce::String& s) { if (! drag_) { hint_ = s; showHint(); } }
    void say (const juce::String&, double seconds = 4);
    StartCard& start() noexcept { return start_; }
    juce::String shownHint() const { return hint_; }
    Knob& quickKnob (int i) const noexcept { return *quick_[static_cast<std::size_t> (i)]; }
    CabinetTile& cabinet() const noexcept { return *cabinet_; }
    /** With the quick knobs. A pedal that is let go anywhere on it is put back. */
    juce::Rectangle<int> shelfBounds() const { return getLocalBounds().removeFromBottom (shelfHeight); }

private:
    class Card;

    struct Drag
    {
        Tile* tile = nullptr;
        bool fromShelf = false, refused = false;
        juce::Point<int> grip;  ///< where on the tile the hand is
        int place = -1;         ///< where it would land; -1 is the shelf
        int source = 0;         ///< which finger
    };

    // Tile::Hand
    void press (Tile&) override;
    void drag (Tile&, const juce::MouseEvent&) override;
    void drop (Tile&, const juce::MouseEvent&) override;
    void menu (Tile&, const juce::MouseEvent&) override;
    void hover (Tile*, const juce::String&) override;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    // Cards
    void pickFromShelf (Card&, const juce::MouseEvent&);
    void addFromShelf (poljin::PedalType);
    std::optional<poljin::PedalId> nextCopy (poljin::PedalType) const;
    void chooseCard (int);

    void moveDrag (juce::Point<int> pointer);
    void endDrag (bool land);
    void refresh();                          ///< from the model
    void layOut();                           ///< gives every tile its place, with a gap where a pedal would land
    bool commit (const poljin::BoardOrder&, const juce::String& spoken);
    void putBack (poljin::PedalId);
    void movePedal (poljin::PedalId, int place);
    void sendAway (std::unique_ptr<Tile>);   ///< back to the shelf, where it disappears
    void showHint() { repaint (shelfBounds().withHeight (titleHeight)); }

    poljin::BoardOrder order() const { return model_.order(); }
    juce::Point<int> cell (int place) const;
    int placeUnder (juce::Point<int> centre, int last) const;
    juce::Rectangle<int> cellBounds (int place) const { return { cell (place).x, cell (place).y, Tile::width, Tile::height }; }
    juce::Path signal() const;
    int lastCell() const { return count_ + 1 + (drag_ && drag_->place >= 0 ? 1 : 0); }
    juce::String words (float room) const; ///< for the line over the quick knobs and the shelf

    static constexpr int top = 8, shelfHeight = 136, titleHeight = 27, gapX = 10, gapY = 10, capWidth = 49;
    static constexpr int cardColumns = 9, quickWidth = 78; ///< the shelf has two rows

    BoardModel& model_;
    std::vector<std::unique_ptr<PedalTile>> tiles_; ///< as in the order, and the one from the shelf that is in the hand
    std::unique_ptr<AmpTile> amp_;
    std::unique_ptr<CabinetTile> cabinet_;
    std::vector<std::unique_ptr<Tile>> leaving_;
    std::vector<std::unique_ptr<Card>> cards_;
    std::array<std::unique_ptr<Knob>, static_cast<std::size_t> (kNumQuick)> quick_;
    Still wood_;
    StartCard start_;
    std::optional<Drag> drag_;
    bool spent_ = false; ///< the drag was called off, and the button is still down
    int chosen_ = -1, chosenCard_ = -1, attended_ = -1, columns_ = 7, count_ = 0;
    juce::String message_, hint_;
    double messageLeft_ = 0, lastTick_ = 0;
    bool moving_ = false;
    juce::VBlankAttachment clock_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalsView)
};

} // namespace poljin::ui
