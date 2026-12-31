// From Takatalvi's ui/PedalsView.cpp at 38f3e2b, changed for Poljin.
#include "PedalsView.h"
#include "engine/PedalParams.h"

namespace poljin::ui {

using juce::KeyPress;
using juce::Point;

static juce::String about (PedalType t) { return text (pedalInfo (t).name) + " (" + text (pedalInfo (t).kind) + "): " + text (pedalInfo (t).job); }

//============================================================================== the quick knobs
static const ParamInfo& quickInfo (int i) noexcept { return paramInfo (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + i)); }

/** What it moves up or down here. A map may name pedals that have left the board. */
static juce::StringArray quickNames (int quick, const QuickMap& map, const BoardOrder& o, bool up)
{
    juce::StringArray names;
    for (const auto& t : map[static_cast<std::size_t> (quick)])
    {
        if (up ? t.amount <= 0 : t.amount >= 0) continue;
        if (const int i = findPedalParam (t.id); i >= 0)
        {
            const auto& p = pedalParams()[static_cast<std::size_t> (i)];
            if (placeOf (o, p.pedal) >= 0 && p.kind == PedalParam::Kind::Knob)
                names.add (pedalName (p.pedal) + " " + text (pedalInfo (p.pedal.type).knobs[static_cast<std::size_t> (p.slot)].name));
        }
        else
            for (const auto& p : paramTable())
                if (p.id == t.id) names.add (text (p.name));
    }
    return names;
}

bool quickMoves (int quick, const QuickMap& map, const BoardOrder& o) { return ! quickNames (quick, map, o, true).isEmpty() || ! quickNames (quick, map, o, false).isEmpty(); }

juce::String quickWords (int quick, const QuickMap& map, const BoardOrder& o, int most)
{
    const auto list = [&most] (juce::StringArray names)
    {
        const int left = names.size() - most;
        if (left > 0) { names.removeRange (most, left); names.add (juce::String (left) + " more"); }
        most = juce::jmax (0, most - names.size());
        const auto last = names[names.size() - 1];
        names.remove (names.size() - 1);
        return names.isEmpty() ? last : names.joinIntoString (", ") + " and " + last;
    };
    const auto up = quickNames (quick, map, o, true), down = quickNames (quick, map, o, false);
    if (up.isEmpty() && down.isEmpty()) return text (quickInfo (quick).name) + " has nothing to move on this board";
    if (down.isEmpty()) return "Moves " + list (up);
    if (up.isEmpty()) return "Turns down " + list (down);
    const auto first = list (up);
    return "Moves " + first + ", and turns down " + list (down);
}

//==============================================================================
/** One type on the shelf: a stack of up to two pedals. */
class PedalsView::Card final : public juce::Component
{
public:
    Card (PedalsView& v, PedalType t) : type (t), view_ (v) { setMouseClickGrabsKeyboardFocus (true); }

    void set (int onShelf)
    {
        if (left_ != onShelf) repaint();
        left_ = onShelf;
        const auto& info = pedalInfo (type);
        setTitle (text (info.name) + ", " + text (info.kind));
        setDescription (text (info.job) + ". " + (left_ > 0 ? juce::String (left_) + " on the shelf" : juce::String ("Both in use")));
    }
    void setChosen (bool on) { chosen_ = on; setWantsKeyboardFocus (on); repaint(); }
    bool available() const noexcept { return left_ > 0; }

    void paint (juce::Graphics& g) override { draw::card (g, { type, getLocalBounds().toFloat(), left_, over_, chosen_, hasKeyboardFocus (false), &print_ }); }

    void mouseEnter (const juce::MouseEvent&) override { over_ = true; view_.hint_ = about (type); view_.showHint(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over_ = false; view_.hint_ = {}; view_.showHint(); repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || view_.drag_) return;
        view_.spent_ = false;
        view_.chooseCard (static_cast<int> (type));
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) view_.pickFromShelf (*this, e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (view_.drag_ && view_.drag_->fromShelf && view_.drag_->source == e.source.getIndex()) view_.endDrag (true);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { view_.addFromShelf (type); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { view_.addFromShelf (type); }));
    }

    const PedalType type;

private:
    PedalsView& view_;
    Still print_;
    int left_ = -1;
    bool chosen_ = false, over_ = false;
};

//==============================================================================
StartCard::StartCard()
{
    setTitle ("An empty board");
    choose_.setHelpText ("Opens the list of ready boards");
    input_.setHelpText ("Listens to you play for five seconds and sets Input to suit your guitar");
    addAndMakeVisible (choose_);
    addChildComponent (input_);
    setSize (width, 104);
}

void StartCard::setSuggestsInput (bool on)
{
    if (on == input_.isVisible()) return;
    input_.setVisible (on);
    setSize (width, on ? 146 : 104);
    resized();
    repaint();
}

void StartCard::resized()
{
    auto in = getLocalBounds().reduced (18, 0).withTrimmedTop (50);
    for (auto* b : { &choose_, &input_ }) { b->setBounds (in.removeFromTop (34).withWidth (190)); in.removeFromTop (8); }
}

void StartCard::paint (juce::Graphics& g)
{
    draw::sheet (g, getLocalBounds().toFloat());
    write (g, "Start here", getLocalBounds().reduced (18, 0).withTrimmedTop (12).withHeight (26).toFloat(), font (17, true), colours::light);
    const auto beside = [&] (const TextButton& b, const char* words)
    { if (b.isVisible()) write (g, words, b.getBounds().withX (b.getRight() + 14).withRight (getWidth() - 14).toFloat(), font (14), colours::soft); };
    beside (choose_, "or build your own: drag a pedal up from the shelf, or double-click it");
    beside (input_, "Strum hard for five seconds, and the pedals suit your guitar");
}

//==============================================================================
PedalsView::PedalsView (BoardModel& m, OwnFiles own) : model_ (m)
{
    setOpaque (true);
    setTitle ("Pedals");
    for (int i = 0; i < kNumPedalTypes; ++i)
    {
        cards_.push_back (std::make_unique<Card> (*this, static_cast<PedalType> (i)));
        addAndMakeVisible (*cards_.back());
    }
    for (int i = 0; i < kNumQuick; ++i)
    {
        const auto name = text (quickInfo (i).name);
        auto& k = quick_[static_cast<std::size_t> (i)] = std::make_unique<Knob> (*model_.parameters().getParameter (text (quickInfo (i).id)), name, "Quick " + name, 14.0f, 78.0f);
        k->setWantsKeyboardFocus (true);
        k->setRest (0.5f);
        // How far it moves them: from -10 over 0 to 10
        const auto shown = [] (double v) { const double by = (v - 0.5) * 20; return std::abs (by) < 0.05 ? juce::String ("0") : (by > 0 ? "+" : "-") + (std::abs (by) > 9.94 ? juce::String ("10") : juce::String (std::abs (by), 1)); };
        k->setWords (shown, [shown] (double v) { const auto s = shown (v); return s == "0" ? juce::String ("0, at rest") : s; });
        k->onAttention = [this, i] (bool here)
        {
            attended_ = here ? i : -1;
            if (! here) for (int other = 0; other < kNumQuick; ++other) if (quickKnob (other).hasKeyboardFocus (false)) attended_ = other;
            showHint();
        };
        k->own = [this, knob = k.get()] (juce::PopupMenu& m)
        {
            m.addItem ("Reset to the middle", [safe = SafePointer<Knob> (knob)] { if (safe != nullptr) safe->reset(); });
            if (model_.hasOwnQuick()) // what all five move, which a board or a project may bring along
                m.addItem ("Back to the usual", [safe = SafePointer<PedalsView> (this)] { if (safe != nullptr) safe->model_.setQuick ({}); });
        };
        k->setExplicitFocusOrder (kMaxOnBoard + 3 + i);
        addAndMakeVisible (*k);
    }
    addChildComponent (start_);
    model_.addChangeListener (this);
    setSize (minWidth, minHeight);
    amp_ = std::make_unique<AmpTile> (*this, model_.parameters(), own.amp);
    cabinet_ = std::make_unique<CabinetTile> (*this, model_.parameters(), own.cabinet);
    addAndMakeVisible (*amp_);
    addAndMakeVisible (*cabinet_);
    refresh();
    amp_->jump();
    cabinet_->jump();
    for (auto& t : tiles_) t->jump();
    clock_ = { this, [this] (double now) { const double passed = juce::jlimit (0.0, 0.05, now - lastTick_); lastTick_ = now; if (moving_ || messageLeft_ > 0) advance (passed); } };
}

PedalsView::~PedalsView() { model_.removeChangeListener (this); }

//============================================================================== where things are
Point<int> PedalsView::cell (int place) const
{
    const int left = capWidth + (getWidth() - 2 * capWidth - (columns_ * (Tile::width + gapX) - gapX)) / 2;
    return { left + (place % columns_) * (Tile::width + gapX), top + (place / columns_) * (Tile::height + gapY) };
}

int PedalsView::placeUnder (Point<int> centre, int last) const
{
    const auto from = cell (0) - Point<int> (gapX / 2, gapY / 2);
    const int row = juce::jlimit (0, last / columns_, (centre.y - from.y) / (Tile::height + gapY));
    const int column = juce::jlimit (0, columns_ - 1, juce::roundToInt (std::floor (static_cast<float> (centre.x - from.x) / static_cast<float> (Tile::width + gapX))));
    return juce::jmin (last, row * columns_ + column);
}

void PedalsView::resized()
{
    columns_ = juce::jlimit (7, kMaxOnBoard + 2, (getWidth() - 2 * capWidth + gapX) / (Tile::width + gapX));
    start_.setCentrePosition (getWidth() / 2, cell (columns_).y + Tile::height / 2);

    auto below = shelfBounds().withTrimmedTop (titleHeight).withTrimmedBottom (5).reduced (24, 0);
    for (auto& k : quick_) k->setBounds (below.removeFromLeft (quickWidth));
    below.removeFromLeft (24);
    const int step = juce::jmin (112, (below.getWidth() + 5) / cardColumns), row = (below.getHeight() + 4) / 2, left = below.getX() + (below.getWidth() + 5 - step * cardColumns) / 2;
    for (int i = 0; i < static_cast<int> (cards_.size()); ++i)
        cards_[static_cast<std::size_t> (i)]->setBounds (left + (i % cardColumns) * step, below.getY() + (i / cardColumns) * row, step - 5, row - 4);

    if (amp_ != nullptr)
    {
        layOut();
        amp_->jump();
        cabinet_->jump();
        for (auto& t : tiles_) if (! t->isLifted()) t->jump();
    }
}

void PedalsView::layOut()
{
    const auto o = order();
    const bool gap = drag_ && drag_->place >= 0;
    auto shown = o;
    if (drag_) shown = taken (o, *drag_->tile->pedal);
    int place = 0;
    const auto stand = [&] (Tile& t)
    {
        if (gap && place == drag_->place) ++place;
        t.goTo (cell (place++));
    };
    for (int i = 0; i <= shown.count; ++i)
    {
        if (i == shown.beforeAmp) { stand (*amp_); stand (*cabinet_); }
        if (i < shown.count)
            if (auto* t = tileOf (shown.pedals[static_cast<std::size_t> (i)])) stand (*t);
    }
    count_ = shown.count;
    moving_ = true;
}

Tile* PedalsView::tileAt (int place) const
{
    const auto o = order();
    if (place == o.beforeAmp) return amp_.get();
    if (place == o.beforeAmp + 1) return cabinet_.get();
    const auto p = pedalAt (o, place);
    return p ? tileOf (*p) : nullptr;
}

PedalTile* PedalsView::tileOf (PedalId p) const
{
    for (const auto& t : tiles_) if (*t->pedal == p) return t.get();
    return nullptr;
}

juce::Component& PedalsView::shelfCard (PedalType t) const { return *cards_[static_cast<std::size_t> (t)]; }

//============================================================================== from the model to the screen
void PedalsView::refresh()
{
    const auto o = order();
    // Somebody else, an opened project perhaps, changed the board under a pedal that is in the hand.
    if (drag_ && ! drag_->fromShelf && placeOf (o, *drag_->tile->pedal) < 0)
        drag_.reset();

    for (std::size_t i = tiles_.size(); i-- > 0;)
        if (placeOf (o, *tiles_[i]->pedal) < 0 && ! (drag_ && drag_->tile == tiles_[i].get()))
        {
            sendAway (std::move (tiles_[i]));
            tiles_.erase (tiles_.begin() + static_cast<std::ptrdiff_t> (i));
        }
    for (int i = 0; i < o.count; ++i)
    {
        const auto p = o.pedals[static_cast<std::size_t> (i)];
        if (tileOf (p) != nullptr) continue;
        tiles_.push_back (std::make_unique<PedalTile> (*this, p, model_.parameters()));
        addAndMakeVisible (*tiles_.back());
        tiles_.back()->put (shelfCard (p.type).getBounds().getCentre() - Point<int> (Tile::width / 2, Tile::height / 2));
    }
    layOut();

    for (auto& c : cards_)
    {
        int left = 0;
        for (int copy = 1; copy <= kPedalCopies; ++copy)
        {
            const PedalId p { c->type, copy };
            left += placeOf (o, p) < 0 && ! (drag_ && *drag_->tile->pedal == p) ? 1 : 0;
        }
        c->set (left);
    }

    for (int place = 0; place <= lastPlace (o); ++place)
        if (auto* t = tileAt (place))
        {
            t->setTitle (t->pedal ? t->name() + ", " + text (pedalInfo (t->pedal->type).kind) : t->name());
            t->setDescription ("Place " + juce::String (place + 1) + " of " + juce::String (lastPlace (o) + 1)
                               + (t->pedal ? place < o.beforeAmp ? ", before the amp" : ", after the cabinet" : ""));
            t->setExplicitFocusOrder (place + 1);
        }
    const auto map = model_.quick();
    for (int i = 0; i < kNumQuick; ++i)
    {
        auto& k = quickKnob (i);
        k.setDim (! quickMoves (i, map, o));
        k.setHelpText (quickWords (i, map, o));
    }
    start_.setVisible (o.count == 0 && ! drag_);
    if (chosen_ >= 0)
    {
        int at = -1;
        for (int place = 0; place <= lastPlace (o); ++place)
            if (auto* t = tileAt (place); t != nullptr && t->isChosen()) at = place;
        chosen_ = at;
    }
    repaint();
}

void PedalsView::sendAway (std::unique_ptr<Tile> t)
{
    t->setInterceptsMouseClicks (false, false);
    t->setLifted (false);
    t->setChosen (false);
    t->goTo (shelfCard (t->pedal->type).getBounds().getCentre() - Point<int> (Tile::width / 2, Tile::height / 2));
    leaving_.push_back (std::move (t));
    moving_ = true;
}

void PedalsView::advance (double seconds)
{
    if (messageLeft_ > 0 && (messageLeft_ -= seconds) <= 0)
    {
        message_ = {};
        showHint();
    }
    if (! moving_)
        return;
    moving_ = amp_->advance (seconds);
    moving_ = cabinet_->advance (seconds) || moving_;
    for (auto& t : tiles_)
        if (! t->isLifted()) moving_ = t->advance (seconds) || moving_;
    for (std::size_t i = leaving_.size(); i-- > 0;)
    {
        auto& t = *leaving_[i];
        const bool on = t.advance (seconds);
        t.setAlpha (juce::jlimit (0.0f, 1.0f, static_cast<float> (t.getPosition().getDistanceFrom (t.target())) / 200.0f));
        if (! on) leaving_.erase (leaving_.begin() + static_cast<std::ptrdiff_t> (i));
        moving_ = moving_ || on;
    }
}

bool PedalsView::commit (const BoardOrder& next, const juce::String& spoken)
{
    const bool ok = next == order() || model_.setOrder (next);
    refresh();
    if (ok && spoken.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement (spoken, juce::AccessibilityHandler::AnnouncementPriority::medium);
    return ok;
}

//============================================================================== dragging
void PedalsView::press (Tile& t)
{
    if (drag_) return;
    spent_ = false;
    for (int place = 0; place <= lastPlace (order()); ++place)
        if (tileAt (place) == &t) choose (place);
}

void PedalsView::drag (Tile& t, const juce::MouseEvent& e)
{
    if (! t.pedal || tileOf (*t.pedal) != &t) return; // the amp stays, the pedals go round it
    if (! drag_)
    {
        if (spent_ || e.getDistanceFromDragStart() < 5) return;
        drag_ = Drag { &t, false, false, e.getMouseDownPosition(), placeOf (order(), *t.pedal), e.source.getIndex() };
        t.setLifted (true);
        message_ = {};
    }
    if (drag_->tile == &t && drag_->source == e.source.getIndex())
        moveDrag (e.getEventRelativeTo (this).getPosition());
}

void PedalsView::drop (Tile& t, const juce::MouseEvent& e)
{
    if (drag_ && drag_->tile == &t && drag_->source == e.source.getIndex()) endDrag (true);
}

void PedalsView::pickFromShelf (Card& card, const juce::MouseEvent& e)
{
    const auto pointer = e.getEventRelativeTo (this).getPosition();
    if (! drag_)
    {
        if (spent_ || e.getDistanceFromDragStart() < 5) return;
        const auto p = nextCopy (card.type);
        if (! p) { say ("Both copies of " + text (pedalInfo (card.type).name) + " are in use"); return; }
        tiles_.push_back (std::make_unique<PedalTile> (*this, *p, model_.parameters()));
        auto& t = *tiles_.back();
        addAndMakeVisible (t);
        drag_ = Drag { &t, true, order().count >= kMaxOnBoard, { Tile::width / 2, Tile::height / 2 }, -1, e.source.getIndex() };
        t.setLifted (true);
        message_ = {};
        if (drag_->refused) say ("The board is full with 12 pedals. Put one back first");
        refresh();
    }
    if (drag_->fromShelf && drag_->source == e.source.getIndex())
        moveDrag (pointer);
}

void PedalsView::moveDrag (Point<int> pointer)
{
    auto& t = *drag_->tile;
    const auto space = getLocalBounds().withTrimmedRight (Tile::width).withTrimmedBottom (Tile::height / 2).withTrimmedTop (-Tile::height / 3);
    t.put (space.getConstrainedPoint (pointer - drag_->grip));
    const bool overShelf = pointer.y >= shelfBounds().getY();
    int place = -1;
    if (! overShelf && ! drag_->refused)
        if (const auto next = placed (order(), *t.pedal, placeUnder (t.getBounds().getCentre(), lastPlace (taken (order(), *t.pedal)) + 1)))
            place = placeOf (*next, *t.pedal); // nothing lands between the amp and the cabinet
    if (place == drag_->place)
        return;
    for (const int p : { drag_->place, place })
        if (p >= 0) repaint (cellBounds (p).expanded (3));
    if ((place < 0) != (drag_->place < 0)) repaint();
    drag_->place = place;
    layOut();
}

void PedalsView::endDrag (bool land)
{
    const auto d = *std::exchange (drag_, std::nullopt);
    d.tile->setLifted (false);
    const auto p = *d.tile->pedal;
    repaint();
    if (land && d.refused)
        say ("The board is full with 12 pedals. Put one back first");
    else if (land && d.place >= 0)
    {
        if (const auto next = placed (order(), p, d.place))
        {
            commit (*next, pedalName (p) + " to place " + juce::String (d.place + 1));
            choose (placeOf (order(), p));
            return;
        }
    }
    else if (land && ! d.fromShelf)
    {
        putBack (p);
        return;
    }
    refresh(); // whatever is not in the order goes back to where it came from
}

//============================================================================== the shelf
std::optional<PedalId> PedalsView::nextCopy (PedalType type) const
{
    for (int copy = 1; copy <= kPedalCopies; ++copy)
        if (const PedalId p { type, copy }; placeOf (order(), p) < 0) return p;
    return {};
}

/** Where most players would put it. */
static int usualPlace (PedalType t, const BoardOrder& o)
{
    switch (t)
    {
        case PedalType::Routa: return 0;
        case PedalType::Tuisku: case PedalType::Revontuli: case PedalType::Napa: case PedalType::Kaiku: case PedalType::Usva: case PedalType::Hoyry:
        case PedalType::Jarvenjaa: case PedalType::Kaamos: case PedalType::Kantele: return lastPlace (o) + 1;
        default: return o.beforeAmp;
    }
}

void PedalsView::addFromShelf (PedalType type)
{
    if (drag_) return;
    const auto p = nextCopy (type);
    if (! p) { say ("Both copies of " + text (pedalInfo (type).name) + " are in use"); return; }
    if (const auto next = placed (order(), *p, usualPlace (type, order())))
        commit (*next, pedalName (*p) + " is on the board");
    else
        say ("The board is full with 12 pedals. Put one back first");
}

void PedalsView::putBack (PedalId p)
{
    const int place = placeOf (order(), p);
    const bool hadKeys = chosen_ == place;
    commit (taken (order(), p), pedalName (p) + " is back on the shelf");
    if (hadKeys || chosen_ < 0) choose (juce::jmin (place, lastPlace (order())));
}

void PedalsView::movePedal (PedalId p, int place)
{
    const auto o = order();
    if (place < 0 || place > lastPlace (o)) return;
    auto next = placed (o, p, place);
    if (next && *next == o && place == o.beforeAmp + 1) next = placed (o, p, o.beforeAmp); // to the left over both the cabinet and the amp
    if (next)
    {
        place = placeOf (*next, p);
        commit (*next, pedalName (p) + " to place " + juce::String (place + 1));
        choose (placeOf (order(), p));
    }
}

//============================================================================== keys
void PedalsView::choose (int place)
{
    if (chosenCard_ >= 0) { cards_[static_cast<std::size_t> (chosenCard_)]->setChosen (false); chosenCard_ = -1; }
    chosen_ = place;
    auto* now = place >= 0 ? tileAt (place) : nullptr;
    if (now != nullptr) now->setChosen (true);
    for (auto* t : { static_cast<Tile*> (amp_.get()), static_cast<Tile*> (cabinet_.get()) }) if (t != now) t->setChosen (false);
    for (auto& t : tiles_) if (t.get() != now) t->setChosen (false);
    if (now != nullptr && now->isShowing() && ! now->hasKeyboardFocus (true)) now->grabKeyboardFocus();
    showHint();
}

void PedalsView::chooseCard (int i)
{
    choose (-1);
    chosenCard_ = juce::jlimit (0, static_cast<int> (cards_.size()) - 1, i);
    auto& c = *cards_[static_cast<std::size_t> (chosenCard_)];
    c.setChosen (true);
    if (c.isShowing()) c.grabKeyboardFocus();
    showHint();
}

bool PedalsView::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();
    const int k = key.getKeyCode();
    if (k == KeyPress::escapeKey)
    {
        if (drag_) { endDrag (false); spent_ = true; return true; }
        if (auto* t = chosen_ >= 0 ? tileAt (chosen_) : nullptr; t != nullptr && t->hasKeyboardFocus (true) && ! t->hasKeyboardFocus (false))
        {
            t->grabKeyboardFocus(); // out of the knobs
            return true;
        }
        return false;
    }

    const auto is = [&] (char c, int m) { return key == KeyPress (c, m, 0); };
    const int cmd = juce::ModifierKeys::commandModifier;
    const bool back = is ('z', cmd), forth = is ('y', cmd) || is ('z', cmd | juce::ModifierKeys::shiftModifier);
    if (back || forth)
    {
        if (! drag_)
        {
            if (back) model_.undo(); else model_.redo();
            refresh();
        }
        return true;
    }
    if (drag_) return false;

    const int step = k == KeyPress::leftKey ? -1 : k == KeyPress::rightKey ? 1 : k == KeyPress::upKey ? -columns_ : k == KeyPress::downKey ? columns_ : 0;
    const auto o = order();
    if (chosenCard_ >= 0)
    {
        if (k == KeyPress::returnKey) { addFromShelf (static_cast<PedalType> (chosenCard_)); return true; }
        if (step == 0 || mods.isAnyModifierKeyDown()) return false;
        const bool lower = chosenCard_ >= cardColumns;
        if (step == -columns_ && lower) chooseCard (chosenCard_ - cardColumns);
        else if (step == -columns_) choose (placeUnder (cards_[static_cast<std::size_t> (chosenCard_)]->getBounds().getCentre(), lastPlace (o)));
        else if (step == columns_ && ! lower) chooseCard (chosenCard_ + cardColumns);
        else if (std::abs (step) == 1) chooseCard (chosenCard_ + step);
        return true;
    }
    if (step != 0 && chosen_ < 0) { choose (0); return true; }
    const auto pedal = pedalAt (o, chosen_);
    if (step != 0 && mods.isCommandDown())
    {
        if (pedal) movePedal (*pedal, juce::jlimit (0, lastPlace (o), chosen_ + step));
        return true;
    }
    if (step != 0 && ! mods.isAnyModifierKeyDown())
    {
        if (const int to = chosen_ + step; to >= 0 && to <= lastPlace (o)) choose (to);
        else if (step == columns_)
        {
            if (chosen_ / columns_ < lastPlace (o) / columns_) choose (lastPlace (o));
            else chooseCard (juce::jlimit (0, cardColumns - 1, (cell (chosen_).x + Tile::width / 2 - cards_[0]->getX()) / juce::jmax (1, cards_[1]->getX() - cards_[0]->getX())));
        }
        return true;
    }
    if (pedal && (k == KeyPress::deleteKey || k == KeyPress::backspaceKey)) { putBack (*pedal); return true; }
    if (chosen_ >= 0 && k == KeyPress::returnKey)
    {
        if (auto* lamp = tileAt (chosen_)->lamp()) lamp->setToggleState (! lamp->getToggleState(), juce::sendNotificationSync);
        return true;
    }
    return false;
}

void PedalsView::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == this && ! drag_) choose (-1);
}

//============================================================================== words
static juce::String aboutTile (const Tile& t)
{
    if (t.pedal) return about (t.pedal->type);
    return t.stand == Stand::Amp ? "Amp: click its name to choose another. Pedals can stand before it and after the cabinet"
                                 : "Cabinet: click its name to choose another, or to load your own. Drag the microphones in front of the speaker";
}

void PedalsView::hover (Tile* t, const juce::String& help)
{
    if (drag_) return;
    hint_ = t == nullptr ? juce::String() : help.isEmpty() ? aboutTile (*t) : t->pedal || help.startsWith ("Switches") ? help : t->name() + ": " + help;
    showHint();
}

void PedalsView::say (const juce::String& s, double seconds)
{
    messageLeft_ = seconds;
    if (std::exchange (message_, s) == s) return;
    showHint();
    juce::AccessibilityHandler::postAnnouncement (s, juce::AccessibilityHandler::AnnouncementPriority::high);
}

void PedalsView::menu (Tile& t, const juce::MouseEvent&)
{
    press (t);
    if (drag_) return;
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader (t.name());
    const juce::Component::SafePointer<Tile> safe (&t);
    m.addItem (t.lamp()->getToggleState() ? "Turn off" : "Turn on", [safe] { if (safe != nullptr) safe->lamp()->setToggleState (! safe->lamp()->getToggleState(), juce::sendNotificationSync); });
    if (t.pedal) m.addItem ("Put back on the shelf", [this, p = *t.pedal] { putBack (p); });
    m.addSeparator();
    m.addItem ("Reset its knobs", [safe] { if (safe != nullptr) safe->reset(); });
    m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (t).withMousePosition());
}

//============================================================================== the picture
/** The line runs behind the tiles and shows between them. */
juce::Path PedalsView::signal() const
{
    const int last = lastCell();
    const auto y = [this] (int row) { return static_cast<float> (cell (row * columns_).y + 31); };
    const float left = static_cast<float> (cell (0).x), right = static_cast<float> (cell (columns_ - 1).x + Tile::width);
    juce::Path p;
    p.startNewSubPath (left - 14.0f, y (0));
    for (int row = 0; row <= last / columns_; ++row)
    {
        if (row > 0)
        {
            const float between = static_cast<float> (cell (row * columns_).y) - static_cast<float> (gapY) * 0.5f;
            p.lineTo (right + 12.0f, y (row - 1));
            p.lineTo (right + 12.0f, between);
            p.lineTo (left - 12.0f, between);
            p.lineTo (left - 12.0f, y (row));
        }
        if (row == last / columns_) p.lineTo (static_cast<float> (cell (last).x + Tile::width) + 20.0f, y (row));
    }
    return p;
}

void PedalsView::paint (juce::Graphics& g)
{
    BoardView v;
    v.area = getLocalBounds().toFloat();
    v.shelf = shelfBounds().toFloat();
    v.divider = static_cast<float> (quick_.back()->getRight() + 12);
    v.signal = signal();
    v.input = { static_cast<float> (cell (0).x) - 25.0f, static_cast<float> (cell (0).y + 31) };
    const auto last = cell (lastCell());
    v.output = { static_cast<float> (last.x + Tile::width) + 25.0f, static_cast<float> (last.y + 31) };
    if (drag_ && drag_->place >= 0) v.landing = cellBounds (drag_->place).toFloat().reduced (1.5f);
    v.overShelf = drag_ && drag_->place < 0;
    v.wood = &wood_;
    draw::board (g, v);

    if (lastCell() < columns_ && ! drag_ && count_ > 0)
        draw::plate (g, cellBounds (columns_).withX (0).withWidth (getWidth()).toFloat(),
                     "Room for " + juce::String (kMaxOnBoard - count_) + " more", 15.0f);

    auto title = v.shelf.withHeight (static_cast<float> (titleHeight)).withTrimmedTop (3).reduced (24.0f, 0.0f);
    write (g, juce::String (order().count) + " of " + juce::String (kMaxOnBoard) + " pedals", title.removeFromRight (110.0f), font (13.0f), colours::soft, juce::Justification::centredRight);
    const auto f = font (14.0f, message_.isNotEmpty() || v.overShelf);
    write (g, words (title.getWidth()), title, f, colours::light);
}

juce::String PedalsView::words (float room) const
{
    if (drag_ && drag_->place < 0 && ! drag_->fromShelf) return "Let go to put " + drag_->tile->name() + " back on the shelf";
    if (message_.isNotEmpty()) return message_;
    if (hint_.isNotEmpty()) return hint_;
    if (attended_ >= 0)
    {
        auto s = quickWords (attended_, model_.quick(), order());
        for (int most = static_cast<int> (kMostTargets) - 1; most > 0 && juce::GlyphArrangement::getStringWidth (font (14.0f), s) > room; --most) s = quickWords (attended_, model_.quick(), order(), most);
        return s;
    }
    if (chosenCard_ >= 0) return about (static_cast<PedalType> (chosenCard_));
    const auto* t = chosen_ >= 0 ? tileAt (chosen_) : nullptr;
    return t != nullptr ? aboutTile (*t) : juce::String ("Drag the pedals into any order, before the amp or after the cabinet");
}

} // namespace poljin::ui
