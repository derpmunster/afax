// From Takatalvi's ui/PedalsView.cpp at 38f3e2b, changed for Poljin.
#include "PedalsView.h"

namespace poljin::ui {

using juce::KeyPress;
using juce::Point;

static juce::String fullName (PedalType t) { return text (pedalInfo (t).name) + " (" + text (pedalInfo (t).kind) + ")"; }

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
        setTitle (text (info.name));
        setDescription (text (info.job) + ". " + (left_ > 0 ? juce::String (left_) + " on the shelf" : juce::String ("Both in use")));
    }
    void setChosen (bool on) { chosen_ = on; setWantsKeyboardFocus (on); repaint(); }
    bool available() const noexcept { return left_ > 0; }

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat().reduced (0.5f);
        const auto front = all.withTrimmedTop (4.0f).withTrimmedRight (4.0f);
        const auto face = [&] (juce::Rectangle<float> r, bool top)
        {
            const auto c = caseColour (type);
            juce::Path shape;
            shape.addRoundedRectangle (r, 5.0f);
            g.setGradientFill (juce::ColourGradient (c, 0, 26, c.interpolatedWith (colours::dusk, 0.7f), 0, 74, false));
            g.fillPath (shape);
            if (top)
            {
                const juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (shape);
                drawPedalArt (g, type, r.withTrimmedBottom (34.0f), 0.95f);
            }
            g.setColour (over_ && available() ? colours::frost : c.brighter (0.55f));
            g.strokePath (shape, juce::PathStrokeType (1.0f));
        };
        if (left_ == 0)
        {
            juce::Path outline, dashes;
            outline.addRoundedRectangle (front, 5.0f);
            const float pattern[] { 3.0f, 4.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashes, outline, pattern, 2);
            g.setColour (colours::edge);
            g.fillPath (dashes);
        }
        if (left_ == 2) face (front.translated (4.0f, -4.0f), false);
        if (left_ > 0) face (front, true);
        auto foot = front.withTop (front.getBottom() - 34.0f);
        write (g, text (pedalInfo (type).name), foot.removeFromTop (20.0f), font (13.0f, true), left_ > 0 ? colours::frost : colours::faint, juce::Justification::centred);
        write (g, left_ > 0 ? juce::String (left_) + " left" : juce::String ("In use"), foot.withTrimmedBottom (2.0f), font (12.0f), left_ > 0 ? colours::dim : colours::faint, juce::Justification::centred);
        if (chosen_)
        {
            g.setColour (hasKeyboardFocus (false) ? colours::frost : colours::faint);
            g.drawRoundedRectangle (front.reduced (0.5f), 5.0f, 2.0f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { over_ = true; view_.hint_ = fullName (type) + ": " + text (pedalInfo (type).job); view_.showHint(); repaint(); }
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
    int left_ = -1;
    bool chosen_ = false, over_ = false;
};

//==============================================================================
PedalsView::PedalsView (BoardModel& m) : model_ (m)
{
    setOpaque (true);
    setTitle ("Pedals");
    for (int i = 0; i < kNumPedalTypes; ++i)
    {
        cards_.push_back (std::make_unique<Card> (*this, static_cast<PedalType> (i)));
        addAndMakeVisible (*cards_.back());
    }
    for (auto* b : { &undo_, &redo_ }) addAndMakeVisible (*b);
    undo_.onClick = [this] { model_.undo(); refresh(); };
    redo_.onClick = [this] { model_.redo(); refresh(); };

    model_.addChangeListener (this);
    setSize (minWidth, minHeight);
    amp_ = std::make_unique<AmpTile> (*this, model_.parameters());
    addAndMakeVisible (*amp_);
    refresh();
    amp_->jump();
    for (auto& t : tiles_) t->jump();
    clock_ = { this, [this] (double now) { const double passed = juce::jlimit (0.0, 0.05, now - lastTick_); lastTick_ = now; if (moving_ || messageLeft_ > 0) advance (passed); } };
}

PedalsView::~PedalsView() { model_.removeChangeListener (this); }

//============================================================================== where things are
Point<int> PedalsView::cell (int place) const
{
    const int left = capWidth + (getWidth() - 2 * capWidth - (columns_ * (Tile::width + gapX) - gapX)) / 2;
    return { left + (place % columns_) * (Tile::width + gapX), headerHeight + (place / columns_) * (Tile::height + gapY) };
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
    columns_ = juce::jlimit (7, kMaxOnBoard + 1, (getWidth() - 2 * capWidth + gapX) / (Tile::width + gapX));

    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (24, 7);
    redo_.setBounds (header.removeFromRight (redo_.idealWidth()));
    header.removeFromRight (8);
    undo_.setBounds (header.removeFromRight (undo_.idealWidth()));

    auto shelf = shelfBounds().withTrimmedTop (28).withTrimmedBottom (10).reduced (24, 0);
    const int n = static_cast<int> (cards_.size()), step = juce::jmin (104, (shelf.getWidth() + 6) / n);
    int x = shelf.getX() + (shelf.getWidth() - step * n + 6) / 2;
    for (auto& c : cards_) { c->setBounds (x, shelf.getY(), step - 6, shelf.getHeight()); x += step; }

    if (amp_ != nullptr)
    {
        layOut();
        amp_->jump();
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
        if (i == shown.beforeAmp) stand (*amp_);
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

    for (int place = 0; place <= o.count; ++place)
        if (auto* t = tileAt (place))
        {
            t->setTitle (t->pedal ? pedalName (*t->pedal) : juce::String ("Amp"));
            t->setDescription ("Place " + juce::String (place + 1) + " of " + juce::String (o.count + 1)
                               + (t->pedal ? place < o.beforeAmp ? ", before the amp" : ", after the amp" : ""));
            t->setExplicitFocusOrder (place + 1);
        }
    undo_.setEnabled (model_.canUndo());
    redo_.setEnabled (model_.canRedo());
    if (chosen_ >= 0)
    {
        int at = -1;
        for (int place = 0; place <= o.count; ++place)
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
        repaint (getLocalBounds().removeFromTop (headerHeight));
    }
    if (! moving_)
        return;
    moving_ = amp_->advance (seconds);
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
    for (int place = 0; place <= order().count; ++place)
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
    const int place = overShelf || drag_->refused ? -1 : placeUnder (t.getBounds().getCentre(), taken (order(), *t.pedal).count + 1);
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
        case PedalType::Tuisku: case PedalType::Revontuli: case PedalType::Napa: case PedalType::Kaiku: case PedalType::Usva: return o.count + 1;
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
    if (hadKeys || chosen_ < 0) choose (juce::jmin (place, order().count));
}

void PedalsView::movePedal (PedalId p, int place)
{
    const auto o = order();
    if (place < 0 || place > o.count) return;
    if (const auto next = placed (o, p, place))
    {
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
    if (now != amp_.get()) amp_->setChosen (false);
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
        if (step == -columns_) choose (juce::jmin (o.count, juce::jmax (0, placeUnder (cards_[static_cast<std::size_t> (chosenCard_)]->getBounds().getCentre(), o.count))));
        else if (std::abs (step) == 1) chooseCard (chosenCard_ + step);
        return true;
    }
    if (step != 0 && chosen_ < 0) { choose (0); return true; }
    const auto pedal = pedalAt (o, chosen_);
    if (step != 0 && mods.isCommandDown())
    {
        if (pedal) movePedal (*pedal, juce::jlimit (0, o.count, chosen_ + step));
        return true;
    }
    if (step != 0 && ! mods.isAnyModifierKeyDown())
    {
        if (const int to = chosen_ + step; to >= 0 && to <= o.count) choose (to);
        else if (step == columns_)
        {
            if (chosen_ / columns_ < o.count / columns_) choose (o.count);
            else chooseCard ((cell (chosen_).x + Tile::width / 2 - cards_[0]->getX()) / juce::jmax (1, cards_[1]->getX() - cards_[0]->getX()));
        }
        return true;
    }
    if (pedal && (k == KeyPress::deleteKey || k == KeyPress::backspaceKey)) { putBack (*pedal); return true; }
    if (pedal && k == KeyPress::returnKey)
    {
        if (auto* lamp = tileOf (*pedal)->lamp()) lamp->setToggleState (! lamp->getToggleState(), juce::sendNotificationSync);
        return true;
    }
    return false;
}

void PedalsView::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == this && ! drag_) choose (-1);
}

//============================================================================== words
void PedalsView::hover (Tile* t)
{
    if (drag_) return;
    hint_ = t == nullptr ? juce::String() : t->pedal ? pedalName (*t->pedal) + ": " + text (pedalInfo (t->pedal->type).job)
          : juce::String ("The amp and its cabinet. Pedals can stand before it and after it");
    showHint();
}

void PedalsView::say (const juce::String& s)
{
    messageLeft_ = 4;
    if (std::exchange (message_, s) == s) return;
    repaint (getLocalBounds().removeFromTop (headerHeight));
    juce::AccessibilityHandler::postAnnouncement (s, juce::AccessibilityHandler::AnnouncementPriority::high);
}

void PedalsView::showHint() { repaint (getLocalBounds().removeFromTop (headerHeight)); }

void PedalsView::menu (Tile& t, const juce::MouseEvent&)
{
    press (t);
    if (! t.pedal || drag_) return;
    const auto p = *t.pedal;
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader (pedalName (p));
    if (auto* lamp = tileOf (p)->lamp())
        m.addItem (lamp->getToggleState() ? "Turn off" : "Turn on", [lamp] { lamp->setToggleState (! lamp->getToggleState(), juce::sendNotificationSync); });
    m.addItem ("Put back on the shelf", [this, p] { putBack (p); });
    m.addSeparator();
    m.addItem ("Reset its knobs", [this, p] { if (auto* tile = tileOf (p)) for (auto& k : tile->knobs()) k->reset(); });
    m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (t).withMousePosition());
}

//============================================================================== the picture
void PedalsView::paintSignal (juce::Graphics& g) const
{
    // The line runs behind the pedals and shows between them.
    const int last = count_ + (drag_ && drag_->place >= 0 ? 1 : 0);
    const auto y = [this] (int row) { return static_cast<float> (cell (row * columns_).y + 31); };
    const float left = static_cast<float> (cell (0).x), right = static_cast<float> (cell (columns_ - 1).x + Tile::width);
    juce::Path p;
    p.startNewSubPath (left - 16.0f, y (0));
    for (int row = 0; row <= last / columns_; ++row)
    {
        if (row > 0)
        {
            const float between = static_cast<float> (cell (row * columns_).y) - static_cast<float> (gapY) * 0.5f;
            p.lineTo (right + 12.0f, y (row - 1));
            p.lineTo (right + 12.0f, between);
            p.lineTo (left - 14.0f, between);
            p.lineTo (left - 14.0f, y (row));
        }
        if (row == last / columns_) p.lineTo (static_cast<float> (cell (last).x + Tile::width) + 8.0f, y (row));
    }
    g.setColour (colours::soft.withAlpha (0.75f));
    g.strokePath (p.createPathWithRoundedCorners (7.0f), juce::PathStrokeType (2.0f));

    // the string
    const juce::Point<float> s { left - 29.0f, y (0) };
    juce::Path strings;
    for (const float bow : { -7.0f, -2.5f, 2.5f, 7.0f })
    {
        strings.startNewSubPath (s.x, s.y - 20.0f);
        strings.quadraticTo (s.x + bow * 2.0f, s.y, s.x, s.y + 20.0f);
    }
    g.strokePath (strings, juce::PathStrokeType (1.2f));
    write (g, "Input", { s.x - 22.0f, s.y + 24.0f, 44.0f, 16.0f }, font (12.0f), colours::dim, juce::Justification::centred);

    // the speaker
    const juce::Point<float> e { static_cast<float> (cell (last).x + Tile::width) + 25.0f, y (last / columns_) };
    g.setColour (colours::night);
    g.fillEllipse (juce::Rectangle<float> (34, 34).withCentre (e));
    g.setColour (colours::soft);
    for (const float d : { 34.0f, 25.0f, 9.0f }) g.drawEllipse (juce::Rectangle<float> (d, d).withCentre (e), 1.4f);
    write (g, "Speaker", { e.x - 25.0f, e.y + 24.0f, 50.0f, 16.0f }, font (12.0f), colours::dim, juce::Justification::centred);
}

void PedalsView::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff101a30), 0, 0, colours::night, 0, static_cast<float> (getHeight()) * 0.75f, false));
    g.fillAll();

    // words
    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (24, 7).toFloat();
    header.setRight (static_cast<float> (undo_.getX()) - 16.0f);
    write (g, juce::String (order().count) + " of " + juce::String (kMaxOnBoard) + " pedals", header.removeFromRight (100.0f), font (13.0f), colours::dim, juce::Justification::centredRight);
    const auto chosenHint = [this]() -> juce::String
    {
        const auto p = chosenCard_ >= 0 ? std::optional<PedalId> (PedalId { static_cast<PedalType> (chosenCard_), 1 }) : pedalAt (order(), chosen_);
        return p ? fullName (p->type) + ": " + text (pedalInfo (p->type).job) : juce::String ("Drag the pedals into any order, before or after the amp");
    };
    write (g, message_.isNotEmpty() ? message_ : hint_.isNotEmpty() ? hint_ : chosenHint(), header, font (14.0f, message_.isNotEmpty()), message_.isNotEmpty() ? colours::frost : colours::soft);

    // the landing place
    if (drag_ && drag_->place >= 0)
    {
        const auto r = cellBounds (drag_->place).toFloat().reduced (1.5f);
        g.setColour (colours::accent.withAlpha (0.10f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (colours::accent);
        g.drawRoundedRectangle (r, 8.0f, 2.0f);
    }
    paintSignal (g);
    if (count_ < columns_ && ! drag_)
        write (g, count_ == 0 ? "The board is empty. Drag a pedal up from the shelf, or double-click it" : "Room for " + juce::String (kMaxOnBoard - count_) + " more",
               juce::Rectangle<int> (0, cell (columns_).y, getWidth(), Tile::height).toFloat(), font (15.0f), colours::faint, juce::Justification::centred);

    // the shelf
    const auto shelf = shelfBounds().toFloat();
    const bool target = drag_ && drag_->place < 0;
    g.setColour (colours::dusk);
    g.fillRect (shelf);
    g.setColour (target ? colours::accent : colours::line);
    g.fillRect (shelf.withHeight (target ? 2.0f : 1.0f));
    write (g, target && ! drag_->fromShelf ? "Let go to put " + pedalName (*drag_->tile->pedal) + " back on the shelf" : juce::String ("Shelf"),
           shelf.withHeight (28.0f).reduced (24.0f, 0.0f), font (13.0f, true), target ? colours::frost : colours::dim);
}

} // namespace poljin::ui
