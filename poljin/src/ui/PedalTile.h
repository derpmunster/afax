// From Takatalvi's ui/PedalTile.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Controls.h"
#include "Parts.h"
#include "cabinet/Cabinets.h"
#include "engine/Params.h"
#include <initializer_list>
#include <optional>

namespace poljin::ui {

/** What stands on the board draws itself, moves smoothly to its place, and tells the board of the hand on it. */
class Tile : public juce::Component, public Grounded
{
public:
    static constexpr int width = 146, height = 268, headerHeight = 76;

    /** The board. Positions are on it. */
    struct Hand
    {
        virtual ~Hand() = default;
        virtual void press (Tile&) = 0;
        virtual void drag (Tile&, const juce::MouseEvent&) = 0;
        virtual void drop (Tile&, const juce::MouseEvent&) = 0;
        virtual void menu (Tile&, const juce::MouseEvent&) = 0;
        virtual void hover (Tile*, const juce::String& help) = 0; ///< nothing, or a tile and what the control under the pointer says
    };

    Tile (Hand&, Stand, std::optional<poljin::PedalId>, juce::AudioProcessorValueTreeState&, const juce::String& onId, const juce::String& name);

    const Stand stand;
    /** Nothing for the amp and the cabinet. */
    const std::optional<poljin::PedalId> pedal;

    juce::String name() const { return name_; }
    Lamp* lamp() noexcept { return lamp_.get(); }
    std::vector<std::unique_ptr<Knob>>& knobs() noexcept { return knobs_; }
    void reset(); ///< its knobs and what is like them, not its menus
    Ground ground() const override { return { stand, pedal ? std::optional (pedal->type) : std::nullopt, lit_ }; }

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
    void mouseEnter (const juce::MouseEvent&) override { hand_.hover (this, {}); }
    void mouseExit (const juce::MouseEvent&) override { hand_.hover (nullptr, {}); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void paintOverChildren (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void paint (juce::Graphics&) override;
    void resized() override;

protected:
    void add (juce::Component& c) { addAndMakeVisible (c); c.setWantsKeyboardFocus (false); c.addMouseListener (&watch_, true); }
    void addKnob (const juce::String& id, const juce::String& name, const juce::String& help = {});
    /** So many knobs side by side in each row, and what is left in the last one. */
    void layKnobs (juce::Rectangle<int>, std::initializer_list<int> inRows);
    virtual void lit (bool on) { for (auto& k : knobs_) k->setDim (! on); } ///< it was switched on or off
    bool isLit() const noexcept { return lit_; }
    void showLit() { lit (lit_); repaint(); }

    juce::AudioProcessorValueTreeState& state_;

private:
    TileView view();

    /** Hovering over a knob is still hovering over the pedal. */
    struct Watch final : juce::MouseListener
    {
        explicit Watch (Tile& t) : tile (t) {}
        void mouseEnter (const juce::MouseEvent& e) override { tile.hand_.hover (&tile, e.eventComponent->getHelpText()); }
        Tile& tile;
    };

    Hand& hand_;
    const juce::String name_;
    Watch watch_ { *this };
    std::unique_ptr<Lamp> lamp_;
    std::vector<std::unique_ptr<Knob>> knobs_;
    juce::ParameterAttachment on_;
    juce::Point<int> target_;
    juce::Point<float> at_;
    Still print_;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> onPrint_; ///< the knobs that the picture follows
    bool chosen_ = false, lifted_ = false, lit_ = true;
};

/** One pedal: its picture and name, its lamp, its knobs and its menus. */
class PedalTile final : public Tile
{
public:
    PedalTile (Hand&, poljin::PedalId, juce::AudioProcessorValueTreeState&);
    void resized() override;
    std::vector<std::unique_ptr<MenuSwitch>>& menus() noexcept { return menus_; }

private:
    void lit (bool) override;
    void sayRailo(); ///< what its knobs mean in the mode that it is in
    /** The mode in which the key does something, or -1 for a pedal without one. */
    int keyMode() const noexcept;
    std::vector<std::unique_ptr<MenuSwitch>> menus_;
    std::unique_ptr<juce::ParameterAttachment> onMode_; ///< of those with a key
    int mode_ = 0;
};

/** The amp. The pedals move, it does not. */
class AmpTile final : public Tile, private juce::ChangeListener
{
public:
    AmpTile (Hand&, juce::AudioProcessorValueTreeState&, CaptureModel&);
    ~AmpTile() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    /** Of the user's own amp: its name, or what is missing. */
    juce::String line() const;

private:
    void lit (bool) override;
    void load();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { showLit(); resized(); }
    /** Under the amp's name, for the user's own. While one is read it says so, whatever amp plays until then. */
    bool hasLine() const { return isOwn_ || own_.isLoading(); }

    CaptureModel& own_;
    MenuSwitch model_;
    juce::ParameterAttachment onModel_;
    std::unique_ptr<juce::FileChooser> chooser_;
    bool isOwn_ = false;
};

/** The cabinet, which stands right after the amp: a speaker with the microphones in front of it. */
class CabinetTile final : public Tile, private juce::ChangeListener
{
public:
    CabinetTile (Hand&, juce::AudioProcessorValueTreeState&, CabinetModel&);
    ~CabinetTile() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    MicControl& mic (int i) noexcept { return i == 0 ? mic1_ : mic2_; }
    MenuSwitch& model() noexcept { return model_; }

private:
    void lit (bool) override;
    void load();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { showLit(); }
    juce::RangedAudioParameter& parameter (poljin::ParamId) const;

    CabinetModel& own_;
    MenuSwitch model_, kind1_, kind2_;
    MicControl mic1_, mic2_;
    LevelBar blend_;
    juce::ParameterAttachment onModel_, onBlend_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> picture_;
    poljin::CabinetKind cabinet_ {};
    float blended_ = 0;
};

/** `Pakkanen`, or `Pakkanen 2` for the second copy. */
juce::String pedalName (poljin::PedalId);

/** "ped_pakkanen_1_drive", also "on" and "mode". */
juce::String parameterId (poljin::PedalId, std::string_view knob);

} // namespace poljin::ui
