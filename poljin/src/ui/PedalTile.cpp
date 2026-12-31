// From Takatalvi's ui/PedalTile.cpp at 38f3e2b, changed for Poljin.
#include "PedalTile.h"
#include "cabinet/CabinetData.h"
#include "ownamp/OwnAmp.h"
#include "PedalArt.h"
#include "RailoWords.h"
#include <array>
#include <utility>

namespace poljin::ui {

juce::String pedalName (poljin::PedalId p)
{
    const auto name = text (poljin::pedalInfo (p.type).name);
    return p.copy == 1 ? name : name + " " + juce::String (p.copy);
}

juce::String parameterId (poljin::PedalId p, std::string_view knob)
{
    return "ped_" + text (poljin::pedalInfo (p.type).id) + "_" + juce::String (p.copy) + "_" + text (knob);
}

//==============================================================================
Tile::Tile (Hand& h, Stand on, std::optional<poljin::PedalId> p, juce::AudioProcessorValueTreeState& state, const juce::String& onId, const juce::String& name)
    : stand (on), pedal (p), state_ (state), hand_ (h), name_ (name),
      on_ (*state.getParameter (onId), [this] (float v) { lit_ = v > 0.5f; showLit(); })
{
    setSize (width, height);
    lamp_ = std::make_unique<Lamp> (*state.getParameter (onId), name_ + " on");
    lamp_->setHelpText ("Switches " + name_ + " on and off");
    add (*lamp_);
    lit_ = lamp_->getToggleState();
    if (pedal)
        for (const auto id : printKnobs (pedal->type))
            onPrint_.push_back (std::make_unique<juce::ParameterAttachment> (*state.getParameter (parameterId (*pedal, id)), [this] (float) { repaint (0, 40, width, headerHeight - 40); }));
}

void Tile::reset()
{
    for (auto* c : getChildren())
    {
        if (auto* k = dynamic_cast<Knob*> (c)) k->reset();
        if (auto* m = dynamic_cast<MicControl*> (c)) m->reset();
        if (auto* l = dynamic_cast<LevelBar*> (c)) l->reset();
    }
}

void Tile::addKnob (const juce::String& id, const juce::String& name, const juce::String& help)
{
    knobs_.push_back (std::make_unique<Knob> (*state_.getParameter (id), name, name_ + " " + name));
    knobs_.back()->setHelpText (help);
    add (*knobs_.back());
}

void Tile::resized() { if (lamp_ != nullptr) lamp_->setBounds (getWidth() - 31, 2, 28, 28); }

TileView Tile::view()
{
    TileView v { ground(), getLocalBounds().toFloat(), getLocalBounds().toFloat().withHeight (headerHeight), { 11, 3, width - 44, 22 }, { 11, 23, width - 13, 17 },
                 { 0, 40, width, headerHeight - 40 }, name_, {}, getPosition() };
    if (pedal) v.kind = text (poljin::pedalInfo (pedal->type).kind);
    else { v.nameArea.setY (8.0f); v.picture = {}; if (! lit_) v.name << " off"; } // their menu stands where a pedal has its kind and its picture
    v.chosen = chosen_;
    v.keys = hasKeyboardFocus (true);
    v.lifted = lifted_;
    v.print = &print_;
    v.value = [this] (std::string_view id)
    {
        const auto* p = state_.getParameter (pedal ? parameterId (*pedal, id) : text (id));
        return p != nullptr ? static_cast<const juce::AudioProcessorParameter*> (p)->getValue() : 0.0f;
    };
    return v;
}

void Tile::paint (juce::Graphics& g) { draw::tile (g, view()); }
void Tile::paintOverChildren (juce::Graphics& g) { draw::tileFrame (g, view()); }

void Tile::setChosen (bool on)
{
    if (std::exchange (chosen_, on) == on)
        return;
    setWantsKeyboardFocus (on);
    for (auto* c : getChildren()) c->setWantsKeyboardFocus (on);
    repaint();
}

void Tile::setLifted (bool on)
{
    lifted_ = on;
    if (on) toFront (false);
    repaint();
}

bool Tile::advance (double seconds)
{
    const auto left = target_.toFloat() - at_;
    if (left.getDistanceFromOrigin() < 0.6f)
    {
        if (getPosition() != target_) jump();
        return false;
    }
    at_ += left * static_cast<float> (1.0 - std::exp (-seconds * 17.0)); // most of the way in a tenth of a second, then softly
    setTopLeftPosition (at_.roundToInt());
    return true;
}

void Tile::layKnobs (juce::Rectangle<int> area, std::initializer_list<int> inRows)
{
    area.reduce (4, 0);
    const int rows = static_cast<int> (inRows.size()), row = juce::jmin (76, area.getHeight() / rows), gap = (area.getHeight() - row * rows) / (rows + 1);
    std::size_t next = 0;
    int y = area.getY() + gap;
    for (const int columns : inRows)
    {
        const int here = juce::jmin (columns, static_cast<int> (knobs_.size() - next)), column = area.getWidth() / columns;
        int x = area.getX() + (area.getWidth() - here * column) / 2;
        for (int i = 0; i < here; ++i, x += column) knobs_[next++]->setBounds (x, y, column, row - 2);
        y += row + gap;
    }
}

void Tile::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) hand_.menu (*this, e);
    else hand_.press (*this);
}

void Tile::mouseDrag (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) hand_.drag (*this, e); }
void Tile::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) hand_.drop (*this, e); }

std::unique_ptr<juce::AccessibilityHandler> Tile::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { hand_.press (*this); }));
}

//==============================================================================
PedalTile::PedalTile (Hand& h, poljin::PedalId p, juce::AudioProcessorValueTreeState& state)
    : Tile (h, Stand::Pedal, p, state, parameterId (p, "on"), pedalName (p))
{
    const auto& info = poljin::pedalInfo (p.type);
    for (int i = 0; i < info.numKnobs; ++i)
        if (const auto& k = info.knobs[static_cast<std::size_t> (i)]; state.getParameter (parameterId (p, k.id)) != nullptr)
            addKnob (parameterId (p, k.id), text (k.name));
    for (int m = 0; m < info.numMenus; ++m)
    {
        const auto& menu = info.menus[static_cast<std::size_t> (m)];
        if (menu.count < 2) continue; // nothing to choose from yet
        std::vector<MenuSwitch::Place> places;
        for (int i = 0; i < menu.count; ++i) places.push_back ({ i, text (menu.places[static_cast<std::size_t> (i)]) });
        menus_.push_back (std::make_unique<MenuSwitch> (*state.getParameter (parameterId (p, menu.id)), std::move (places), name() + " " + text (menu.name).toLowerCase()));
        add (*menus_.back());
    }
    if (keyMode() >= 0)
    {
        onMode_ = std::make_unique<juce::ParameterAttachment> (*state.getParameter (parameterId (p, "mode")),
                                                               [this] (float v) { mode_ = juce::jlimit (0, pedalInfo (pedal->type).menus[0].count - 1, juce::roundToInt (v)); sayRailo(); showLit(); });
        onMode_->sendInitialUpdate();
    }
    showLit();
    resized();
}

/** Kantele's Scale is its first mode, and Chord follows what is played. */
int PedalTile::keyMode() const noexcept { return pedal->type == PedalType::Railo ? railo::harmony : pedal->type == PedalType::Kantele ? 0 : -1; }

/** The key does nothing outside of one mode. It is dim then, and says why. It can still be set. */
void PedalTile::lit (bool on)
{
    Tile::lit (on);
    for (auto& m : menus_) m->setDim (! on);
    if (keyMode() < 0 || menus_.size() < 2) return;
    const bool used = mode_ == keyMode();
    menus_[1]->setDim (! on || ! used);
    menus_[1]->setHelpText (used ? juce::String ("The key of the song. Follow finds it as you play, Hold keeps the one it has")
                                 : "The key does nothing in this mode. Only " + text (pedalInfo (pedal->type).menus[0].places[static_cast<std::size_t> (keyMode())]) + " needs it");
}

void PedalTile::sayRailo()
{
    if (pedal->type == PedalType::Kantele && ! menus_.empty()) menus_[0]->setHelpText ("Scale lets the strings of the key ring, and Chord only the notes that you play");
    if (pedal->type != PedalType::Railo) return;
    static constexpr const char* help[3][2] {
        { "How much there is of the octave below", "How much there is of the octave above" },
        { "The harmony below what you play: off, 3rd, 4th, 5th, 6th, 7th or octave, in the key", "The harmony above what you play: off, 3rd, 4th, 5th, 6th, 7th or octave, in the key" },
        { "How many semitones the pitch goes down, up to 12. Up pulls against it", "How many semitones the pitch goes up, up to 12. Down pulls against it" } };
    for (std::size_t k = 0; k < 2; ++k)
    {
        auto& knob = *knobs()[k];
        knob.setHelpText (help[mode_][k]);
        if (mode_ == railo::octaves) knob.setWords ({}, {});
        else knob.setWords ([m = mode_] (double v) { return railo::shown (m, v); }, [m = mode_] (double v) { return railo::spoken (m, v); });
    }
    if (! menus_.empty()) menus_[0]->setHelpText ("Octaves adds an octave, Harmony a voice in the key, and Bend moves the pitch");
}

void PedalTile::resized()
{
    Tile::resized();
    auto area = getLocalBounds().withTrimmedTop (headerHeight).withTrimmedBottom (6);
    if (! menus_.empty())
    {
        // Two stand side by side, and the one with the longer words gets more room.
        const int gap = 4, gaps = gap * (static_cast<int> (menus_.size()) - 1);
        int needed = 0;
        for (const auto& m : menus_) needed += MenuSwitch::idealWidth (m->places(), m->opensList());
        auto row = area.removeFromBottom (26).reduced (needed + gaps > area.getWidth() - 12 ? 3 : 6, 0); // Railo's go nearer to the edge
        area.removeFromBottom (2);
        const int room = row.getWidth() - gaps;
        for (const auto& m : menus_)
        {
            m->setBounds (m == menus_.back() ? row : row.removeFromLeft (MenuSwitch::idealWidth (m->places(), m->opensList()) * room / needed));
            row.removeFromLeft (gap);
        }
    }
    if (knobs().size() > 4) layKnobs (area.withTrimmedTop (5), { 2, 2, 2 }); // their scales keep off the picture
    else if (! knobs().empty()) layKnobs (area, { 2, 2 });
}

//==============================================================================
/** Only what is built. */
static std::vector<MenuSwitch::Place> placesOf (poljin::ParamId id)
{
    std::vector<MenuSwitch::Place> places;
    for (int i = 0; i < poljin::menuCount (id); ++i)
        if (poljin::menuReady (id, i)) places.push_back ({ i, text (poljin::menuName (id, i)) });
    return places;
}

static constexpr int modelY = 35, modelHeight = 26;

AmpTile::AmpTile (Hand& h, juce::AudioProcessorValueTreeState& state, CaptureModel& own)
    : Tile (h, Stand::Amp, std::nullopt, state, "amp_on", "Amp"), own_ (own),
      model_ (*state.getParameter ("amp_model"), placesOf (poljin::ParamId::AmpModel), "Amp model", true),
      onModel_ (*state.getParameter ("amp_model"), [this] (float v) { if (std::exchange (isOwn_, juce::roundToInt (v) == poljin::kOwnAmpPlace) != isOwn_) { showLit(); resized(); } })
{
    add (model_);
    model_.more = [this] (juce::PopupMenu& m)
    {
        m.addSeparator();
        m.addItem ("Load your own amp...", [safe = SafePointer<AmpTile> (this)] { if (safe != nullptr) safe->load(); });
    };
    for (const auto& [id, name] : { std::pair { "amp_gain", "Gain" }, std::pair { "amp_master", "Master" }, std::pair { "amp_bass", "Bass" }, std::pair { "amp_middle", "Middle" },
                                    std::pair { "amp_treble", "Treble" }, std::pair { "amp_presence", "Presence" }, std::pair { "amp_sag", "Sag" } }) addKnob (id, name);
    own_.addChangeListener (this);
    onModel_.sendInitialUpdate();
    showLit();
    resized();
}

AmpTile::~AmpTile() { own_.removeChangeListener (this); }

void AmpTile::load()
{
    chooser_ = std::make_unique<juce::FileChooser> ("Choose an amp capture (NAM)", juce::File(), "*.nam");
    chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<AmpTile> (this)] (const juce::FileChooser& c)
    {
        if (safe == nullptr || c.getResult() == juce::File()) return;
        safe->own_.load (c.getResult(), [safe] (const juce::String& wrong)
        {
            if (safe == nullptr) return;
            if (wrong.isNotEmpty())
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("This amp can't be used").withMessage (wrong).withButton ("OK").withAssociatedComponent (safe.getComponent()), nullptr);
            else
                safe->onModel_.setValueAsCompleteGesture (static_cast<float> (poljin::kOwnAmpPlace));
        });
    });
}

juce::String AmpTile::line() const { return own_.isLoading() ? juce::String ("Loading...") : own_.exists() ? own_.name() : own_.problem().isNotEmpty() ? juce::String ("Load your amp again") : juce::String ("No capture yet"); }

/** What the knobs do depends on whether it is an amp of Poljin's or a capture. */
void AmpTile::lit (bool on)
{
    Tile::lit (on);
    model_.setDim (! on);
    model_.setHelpText (! isOwn_ ? juce::String()
                        : own_.problem().isNotEmpty() ? own_.problem() + " Until then you hear the clean one"
                        : own_.exists() && own_.isLarge() ? juce::String ("The project remembers only where this large capture is, so keep its file. If it includes a cabinet, turn the cabinet off")
                        : own_.exists() ? juce::String ("If your capture includes a cabinet, turn the cabinet off")
                        : juce::String ("Load your own amp from this list. Until then you hear the clean one"));
    const std::array<const char*, 7> usual { "How far the preamp is driven", "How loud the power amp works, and how much it adds of its own", "", "", "", "The highest part of the sound, set in the power amp", "How far the amp gives in under a hard stroke" },
                                     captured { "How loud the guitar goes into your capture", "How loud your capture comes out", "", "", "", "The highest part of the sound", "Your capture has its own sag, so this does nothing" };
    for (std::size_t i = 0; i < knobs().size(); ++i) knobs()[i]->setHelpText (isOwn_ && own_.exists() ? captured[i] : usual[i]);
    auto& sag = *knobs().back();
    sag.setAlpha (isOwn_ && own_.exists() ? 0.55f : 1.0f); // a knob that does nothing looks the same as the others on a tile that is on
    if (isOwn_ && own_.exists()) sag.setDim (true);
}

void AmpTile::resized()
{
    Tile::resized();
    model_.setBounds (5, modelY, width - 10, modelHeight);
    layKnobs (getLocalBounds().withTrimmedTop (modelY + modelHeight + (hasLine() ? 17 : 0)).withTrimmedBottom (6), { 2, 3, 2 });
}

void AmpTile::paint (juce::Graphics& g)
{
    Tile::paint (g);
    if (hasLine()) write (g, line(), juce::Rectangle<int> (6, modelY + modelHeight + 1, width - 12, 17).toFloat(), font (13), paintOf (ground()).words, juce::Justification::centred);
}

//==============================================================================
CabinetTile::CabinetTile (Hand& h, juce::AudioProcessorValueTreeState& state, CabinetModel& own)
    : Tile (h, Stand::Cabinet, std::nullopt, state, "cab_on", "Cabinet"), own_ (own),
      model_ (parameter (poljin::ParamId::CabModel), placesOf (poljin::ParamId::CabModel), "Cabinet model", true),
      kind1_ (parameter (poljin::ParamId::CabMic), placesOf (poljin::ParamId::CabMic), "Mic 1 kind"),
      kind2_ (parameter (poljin::ParamId::CabMic2), placesOf (poljin::ParamId::CabMic2), "Mic 2 kind"),
      mic1_ (parameter (poljin::ParamId::CabPosition), parameter (poljin::ParamId::CabDistance), 1),
      mic2_ (parameter (poljin::ParamId::CabPosition2), parameter (poljin::ParamId::CabDistance2), 2),
      blend_ (parameter (poljin::ParamId::CabBlend), "Blend", 40, 24),
      onModel_ (parameter (poljin::ParamId::CabModel), [this] (float v) { cabinet_ = static_cast<poljin::CabinetKind> (juce::jlimit (0, poljin::kNumCabinets - 1, juce::roundToInt (v))); showLit(); }),
      onBlend_ (parameter (poljin::ParamId::CabBlend), [this] (float v) { blended_ = v; showLit(); })
{
    add (model_);
    model_.more = [this] (juce::PopupMenu& m)
    {
        m.addSeparator();
        m.addItem ("Load your own cabinet...", [safe = SafePointer<CabinetTile> (this)] { if (safe != nullptr) safe->load(); });
    };
    kind1_.setCaption ("1");
    kind2_.setCaption ("2");
    for (auto* c : std::initializer_list<juce::Component*> { &mic2_, &mic1_, &kind1_, &kind2_, &blend_ }) add (*c);
    for (auto* m : { &mic1_, &mic2_ }) m->onMove = [this] { repaint (picture_); };
    own_.addChangeListener (this);
    onModel_.sendInitialUpdate();
    onBlend_.sendInitialUpdate();
    resized();
}

CabinetTile::~CabinetTile() { own_.removeChangeListener (this); }

juce::RangedAudioParameter& CabinetTile::parameter (poljin::ParamId p) const { return *state_.getParameter (text (poljin::paramInfo (p).id)); }

void CabinetTile::load()
{
    chooser_ = std::make_unique<juce::FileChooser> ("Choose a cabinet recording (WAV)", juce::File(), "*.wav");
    chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<CabinetTile> (this)] (const juce::FileChooser& c)
    {
        if (safe == nullptr || c.getResult() == juce::File()) return;
        if (const auto wrong = safe->own_.load (c.getResult()); wrong.isNotEmpty())
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("This cabinet can't be used").withMessage (wrong).withButton ("OK").withAssociatedComponent (safe.getComponent()), nullptr);
        else
            safe->onModel_.setValueAsCompleteGesture (static_cast<float> (poljin::CabinetKind::Own));
    });
}

/** What does nothing now is dim, and says why. It can still be set. */
void CabinetTile::lit (bool on)
{
    const bool own = cabinet_ == poljin::CabinetKind::Own, kinds = ! own && poljin::cab::cabinetModel (cabinet_) != nullptr;
    const juce::String notHere = own ? "Your own cabinet has its microphone in the recording" : "This cabinet has one kind of microphone, and only one";
    model_.setHelpText (own && ! own_.exists() ? "Load your own cabinet from this list. Until then you hear " + text (poljin::cabinetTable()[static_cast<std::size_t> (poljin::CabinetKind::TwoOpen)].name) : juce::String());
    mic1_.setDim (! on || own);
    mic1_.setHelpText (own ? notHere : juce::String ("Mic 1: drag it across from the center of the speaker to its edge, and down to move it away"));
    kind1_.setDim (! on || ! kinds);
    kind1_.setHelpText (kinds ? juce::String ("The kind of mic 1") : notHere);
    blend_.setDim (! on || ! kinds);
    blend_.setHelpText (kinds ? juce::String ("How much there is of mic 2") : notHere);
    const bool second = on && kinds && blended_ > 0;
    const juce::String help = ! kinds ? notHere : blended_ > 0 ? juce::String ("Mic 2: drag it across from the center to the edge, and down to move it away") : juce::String ("Mic 2 is silent. Turn up Blend to hear it");
    mic2_.setDim (! second);
    kind2_.setDim (! second);
    mic2_.setHelpText (help);
    kind2_.setHelpText (help);
}

void CabinetTile::resized()
{
    Tile::resized();
    auto area = getLocalBounds().reduced (6, 0).withTrimmedTop (modelY).withTrimmedBottom (6);
    model_.setBounds (area.removeFromTop (modelHeight).expanded (1, 0));
    area.removeFromTop (5);
    blend_.setBounds (area.removeFromBottom (26));
    area.removeFromBottom (2);
    kind2_.setBounds (area.removeFromBottom (26));
    area.removeFromBottom (3);
    kind1_.setBounds (area.removeFromBottom (26));
    area.removeFromBottom (4);
    picture_ = area;
    const auto travel = area.toFloat().withTrimmedTop (43.0f).withTrimmedBottom (13.0f).reduced (13.0f, 0.0f);
    mic1_.setTravel (travel);
    mic2_.setTravel (travel);
}

void CabinetTile::paint (juce::Graphics& g)
{
    Tile::paint (g);
    SpeakerView v { ground(), picture_.toFloat(), picture_.toFloat().withTrimmedTop (43.0f).withTrimmedBottom (13.0f).reduced (13.0f, 0.0f), { mic1_.getBounds().getCentre().toFloat(), mic2_.getBounds().getCentre().toFloat() } };
    v.openBack = text (poljin::cabinetTable()[static_cast<std::size_t> (cabinet_)].name).contains ("open");
    v.dim = ! isLit();
    v.secondDim = mic2_.isDim();
    if (cabinet_ == poljin::CabinetKind::Own) v.words = own_.exists() ? own_.name() : juce::String ("No recording yet");
    draw::speaker (g, v);
}

} // namespace poljin::ui
