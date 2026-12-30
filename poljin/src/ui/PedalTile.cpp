// From Takatalvi's ui/PedalTile.cpp at 38f3e2b, changed for Poljin.
#include "PedalTile.h"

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
Tile::Tile (Hand& h, std::optional<poljin::PedalId> p) : pedal (p), hand_ (h)
{
    setSize (width, height);
}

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

void Tile::layKnobs (std::vector<std::unique_ptr<Knob>>& knobs, juce::Rectangle<int> area)
{
    const int n = static_cast<int> (knobs.size()), rows = (n + 1) / 2;
    if (rows == 0) return;
    area.reduce (6, 0);
    const int row = juce::jmin (70, area.getHeight() / rows), gap = (area.getHeight() - row * rows) / (rows + 1), column = area.getWidth() / 2;
    for (int i = 0; i < n; ++i)
    {
        const bool alone = i == n - 1 && n % 2 == 1;
        knobs[static_cast<std::size_t> (i)]->setBounds (area.getX() + (alone ? column / 2 : (i % 2) * column), area.getY() + gap + (i / 2) * (row + gap), column, row - 2);
    }
}

void Tile::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) hand_.menu (*this, e);
    else hand_.press (*this);
}

void Tile::mouseDrag (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) hand_.drag (*this, e); }
void Tile::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) hand_.drop (*this, e); }

void Tile::paintOverChildren (juce::Graphics& g)
{
    if (lifted_ || chosen_)
    {
        g.setColour (lifted_ ? colours::accent : hasKeyboardFocus (true) ? colours::frost : colours::faint);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 2.0f);
    }
}

std::unique_ptr<juce::AccessibilityHandler> Tile::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { hand_.press (*this); }));
}

//==============================================================================
PedalTile::PedalTile (Hand& h, poljin::PedalId p, juce::AudioProcessorValueTreeState& state)
    : Tile (h, p), info_ (poljin::pedalInfo (p.type)), name_ (pedalName (p))
{
    if (auto* on = state.getParameter (parameterId (p, "on")))
    {
        lamp_ = std::make_unique<Lamp> (*on, name_ + " on");
        add (*lamp_);
        on_ = std::make_unique<juce::ParameterAttachment> (*on, [this] (float v)
        {
            lit_ = v > 0.5f;
            for (auto& k : knobs_) k->setDim (! lit_);
            repaint();
        });
    }
    for (int i = 0; i < info_.numKnobs; ++i)
    {
        const auto& k = info_.knobs[static_cast<std::size_t> (i)];
        if (auto* parameter = state.getParameter (parameterId (p, k.id)))
        {
            knobs_.push_back (std::make_unique<Knob> (*parameter, text (k.name), name_ + " " + text (k.name)));
            add (*knobs_.back());
        }
    }
    if (info_.numMenus > 0 && info_.menus[0].count > 1)
        if (auto* mode = state.getParameter (parameterId (p, info_.menus[0].id)))
        {
            juce::StringArray places;
            for (int i = 0; i < info_.menus[0].count; ++i) places.add (text (info_.menus[0].places[static_cast<std::size_t> (i)]));
            mode_ = std::make_unique<ModeSwitch> (*mode, places, name_ + " mode");
            add (*mode_);
        }
    if (on_ != nullptr) on_->sendInitialUpdate();
    resized(); // the base class set the size before there was anything to lay out
}

void PedalTile::resized()
{
    auto area = getLocalBounds();
    if (lamp_ != nullptr) lamp_->setBounds (area.getRight() - 32, 4, 28, 28);
    area.removeFromTop (62);
    area.removeFromBottom (8);
    if (mode_ != nullptr)
    {
        mode_->setBounds (area.removeFromBottom (24).reduced (12, 0));
        area.removeFromBottom (2);
    }
    layKnobs (knobs_, area);
}

void PedalTile::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    const auto paint = caseColour (pedal->type).withMultipliedSaturation (lit_ ? 1.0f : 0.5f).withMultipliedBrightness (lit_ ? 1.0f : 0.6f);
    juce::Path shape;
    shape.addRoundedRectangle (area, 8.0f);
    g.setGradientFill (juce::ColourGradient (paint, 0, 40, paint.interpolatedWith (colours::dusk, 0.72f), 0, 130, false));
    g.fillPath (shape);

    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);
        drawPedalArt (g, pedal->type, { 0, 0, area.getRight(), 62.0f }, lit_ ? 1.0f : 0.35f);
        const auto ground = paint.interpolatedWith (colours::dusk, 0.16f); // what the case has there, so that the name can be read
        g.setGradientFill (juce::ColourGradient (ground.withAlpha (0.0f), 0, 24, ground.withAlpha (0.95f), 0, 58, false));
        g.fillRect (0.0f, 24.0f, area.getRight() + 1.0f, 38.0f);
    }
    write (g, name_, { 11, 40, 122, 22 }, font (17.0f, true), lit_ ? colours::frost : colours::dim);
    g.setColour (paint.brighter (lit_ ? 0.55f : 0.25f));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
}

//==============================================================================
AmpTile::AmpTile (Hand& h, juce::AudioProcessorValueTreeState& state) : Tile (h, std::nullopt)
{
    for (const auto& [id, name] : std::vector<std::pair<const char*, const char*>> { { "amp_gain", "Gain" }, { "amp_master", "Master" }, { "amp_bass", "Bass" },
                                                                                      { "amp_middle", "Middle" }, { "amp_treble", "Treble" }, { "amp_presence", "Presence" } })
        if (auto* p = state.getParameter (id))
        {
            knobs_.push_back (std::make_unique<Knob> (*p, name, juce::String ("Amp ") + name));
            add (*knobs_.back());
        }
    resized();
}

void AmpTile::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff1a2234));
    g.fillRoundedRectangle (area, 3.0f);
    drawAmpArt (g, area.withHeight (58.0f).reduced (6.0f, 6.0f), false);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x001a2234), 0, 20, juce::Colour (0xf01a2234), 0, 52, false));
    g.fillRect (1.0f, 18.0f, area.getWidth() - 1.0f, 46.0f);
    write (g, "Amp", { 11, 40, 122, 22 }, font (17.0f, true), colours::frost);
    g.setColour (colours::soft.withAlpha (0.8f));
    g.drawRoundedRectangle (area, 3.0f, 1.4f);
    g.setColour (colours::soft.withAlpha (0.35f));
    g.drawRoundedRectangle (area.reduced (3.0f), 2.0f, 1.0f);
}

} // namespace poljin::ui
