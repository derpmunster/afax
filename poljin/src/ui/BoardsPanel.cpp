#include "BoardsPanel.h"
#include <algorithm>

namespace poljin::ui {

using juce::KeyPress;

static constexpr int yours = 1; ///< the place of "Yours"; 0 is "All"

static void announce (const juce::String& s) { juce::AccessibilityHandler::postAnnouncement (s, juce::AccessibilityHandler::AnnouncementPriority::medium); }

//==============================================================================
BoardButton::BoardButton() : Button ("Boards")
{
    setMouseClickGrabsKeyboardFocus (false);
    setHelpText ("Opens the list of ready boards and your own");
    setTitle ("Boards: none chosen");
}

void BoardButton::show (const Boards::Current& c)
{
    const auto name = c.name.isEmpty() ? juce::String ("Choose a board") : c.name;
    if (name == name_ && c.changed == edited_) return;
    name_ = name;
    edited_ = c.changed;
    setTitle ("Boards: " + (c.name.isEmpty() ? juce::String ("none chosen") : shown()));
    repaint();
}

void BoardButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    draw::boardName (g, { getLocalBounds().toFloat(), name_, edited_, open_, over, down, hasKeyboardFocus (false) });
}

//==============================================================================
Field::Field (const juce::String& name) : TextEditor (name)
{
    setTitle (name);
    setFont (font (14));
    setIndents (8, 0);
    setJustification (juce::Justification::centredLeft);
    setSelectAllWhenFocused (true);
    setEscapeAndReturnKeysConsumed (false);
    setInputRestrictions (120);
}

//==============================================================================
AskSheet::AskSheet()
{
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &name_, &use_, &category_, &yes_, &no_ }) addAndMakeVisible (*c);
    category_.setHelpText ("Where it stands in the list");
    category_.onClick = [this]
    {
        auto m = categoryMenu();
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withTargetComponent (category_));
    };
    yes_.onClick = [this] { press(); };
    no_.onClick = [this] { close(); };
}

juce::PopupMenu AskSheet::categoryMenu()
{
    juce::PopupMenu m;
    for (const auto& c : categories_)
        m.addItem (c, true, c == category_.text, [safe = SafePointer<AskSheet> (this), c]
        {
            if (safe == nullptr) return;
            safe->category_.text = c;
            safe->category_.setTitle ("Category: " + c);
            safe->category_.repaint();
        });
    return m;
}

void AskSheet::open (const juce::String& title, const juce::String& words, const juce::String& yes, bool fields, bool more)
{
    title_ = title;
    words_ = words;
    fields_ = fields;
    more_ = more;
    yes_.setButtonText (yes);
    name_.setVisible (fields);
    use_.setVisible (more);
    category_.setVisible (more);
    no_.setVisible (done_ != nullptr);
    setTitle (title);
    setDescription (note_.isEmpty() ? words : note_);
    setVisible (true);
    resized();
    repaint();
    if (isShowing()) { if (fields) name_.grabKeyboardFocus(); else yes_.grabKeyboardFocus(); }
    announce (title + ". " + words + note_);
}

void AskSheet::ask (const juce::String& title, const juce::String& words, const juce::String& yes, std::function<void()> f)
{
    note_ = {};
    done_ = [f = std::move (f)] (const Answer&) { f(); return juce::String(); };
    open (title, words, yes, false, false);
}

void AskSheet::tell (const juce::String& title, const juce::String& words)
{
    note_ = {};
    done_ = nullptr;
    open (title, words, "OK", false, false);
}

void AskSheet::form (const juce::String& title, const Answer& start, const juce::StringArray& categories, const juce::String& yes, std::function<juce::String (const Answer&)> done, const juce::String& note)
{
    note_ = note;
    done_ = std::move (done);
    categories_ = categories;
    name_.setText (start.name, false);
    use_.setText (start.use, false);
    category_.text = start.category;
    category_.setTitle ("Category: " + start.category);
    open (title, {}, yes, true, ! categories.isEmpty());
    name_.selectAll();
}

void AskSheet::press()
{
    if (done_ == nullptr) { close(); return; }
    const auto done = done_; // it may open another one
    const auto was = title_;
    const bool fields = fields_;
    if (const auto wrong = done ({ name_.getText().trim(), use_.getText().trim(), category_.text }); wrong.isNotEmpty())
    {
        if (! fields) { tell ("That didn't work", wrong); return; }
        words_ = wrong;
        setDescription (wrong);
        announce (wrong);
        repaint();
    }
    else if (title_ == was) close();
}

void AskSheet::close()
{
    if (! isVisible()) return;
    setVisible (false);
    done_ = nullptr;
    if (onClosed) onClosed();
}

juce::Rectangle<int> AskSheet::card() const
{
    const int words = wordsHeight(), height = fields_ ? (more_ ? 270 : 178) + (words > 0 ? words + 10 : 0) : juce::jmax (170, words + 112);
    return getLocalBounds().withSizeKeepingCentre (cardWidth, height).withY (juce::jlimit (8, 120, (getHeight() - height) / 2));
}

/** A path can be longer than a line, and only words are wrapped. */
static juce::String broken (const juce::String& s, float room)
{
    juce::String out, word;
    for (auto c = s.getCharPointer(); ! c.isEmpty(); ++c)
    {
        const auto letter = juce::String::charToString (*c);
        if (juce::CharacterFunctions::isWhitespace (*c)) { out << word << letter; word = {}; continue; }
        if (word.length() > 20 && juce::GlyphArrangement::getStringWidth (font (14), word + letter) > room) { out << word << "\n"; word = {}; }
        word << letter;
    }
    return out + word;
}

juce::TextLayout AskSheet::laid() const
{
    juce::AttributedString s;
    s.append (broken (fields_ ? note_ : words_, cardWidth - 42.0f), font (14), colours::soft);
    s.setLineSpacing (3);
    juce::TextLayout layout;
    layout.createLayout (s, static_cast<float> (cardWidth - 40));
    return layout;
}

int AskSheet::wordsHeight() const { return (fields_ ? note_ : words_).isEmpty() ? 0 : juce::roundToInt (std::ceil (laid().getHeight())); }
bool AskSheet::hasRoom() const
{
    const auto layout = laid();
    for (int i = 0; i < layout.getNumLines(); ++i) if (layout.getLine (i).getLineBoundsX().getEnd() > cardWidth - 40.0f) return false;
    return getLocalBounds().contains (card());
}

void AskSheet::resized()
{
    auto in = card().reduced (20, 16);
    auto bottom = in.removeFromBottom (30);
    no_.setBounds (bottom.removeFromRight (no_.isVisible() ? juce::jmax (76, no_.idealWidth()) : 0));
    if (no_.isVisible()) bottom.removeFromRight (8);
    yes_.setBounds (bottom.removeFromRight (juce::jmax (76, yes_.idealWidth())));
    in.removeFromTop (34);
    const auto line = [&] { auto l = in.removeFromTop (32); in.removeFromTop (8); return l.withTrimmedLeft (104); };
    name_.setBounds (line());
    if (! more_) return;
    use_.setBounds (line());
    category_.setBounds (line());
}

void AskSheet::paint (juce::Graphics& g)
{
    g.fillAll (colours::deep.withAlpha (0.6f));
    draw::sheet (g, card().toFloat());
    auto in = card().reduced (20, 16);
    write (g, title_, in.removeFromTop (26).toFloat(), font (17, true), colours::light);
    if (fields_)
    {
        const auto label = [&] (const juce::Component& c, const char* words) { write (g, words, c.getBounds().toFloat().withX (static_cast<float> (in.getX())).withWidth (100), font (14), colours::soft); };
        label (name_, "Name");
        if (more_) { label (use_, "What it is for"); label (category_, "Category"); }
        if (words_.isNotEmpty()) write (g, words_, juce::Rectangle<int> (in.getX(), (more_ ? category_ : static_cast<const juce::Component&> (name_)).getBottom() + 5, in.getWidth(), 20).toFloat(), font (14, true), colours::light);
        if (note_.isNotEmpty()) laid().draw (g, in.withTop (yes_.getY() - 12 - wordsHeight()).withBottom (yes_.getY() - 12).toFloat());
        return;
    }
    laid().draw (g, in.withTrimmedTop (8).withTrimmedBottom (38).toFloat()); // of any length, a file's path for one
}

bool AskSheet::keyPressed (const KeyPress& key)
{
    if (key == KeyPress (KeyPress::escapeKey)) { close(); return true; }
    if (key == KeyPress (KeyPress::returnKey)) { press(); return true; }
    return false;
}

//============================================================================== the list
void BoardsPanel::Rows::paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool chosen)
{
    if (! juce::isPositiveAndBelow (i, panel.shown_.size())) return;
    const auto& e = panel.shown_[static_cast<std::size_t> (i)];
    draw::row (g, { juce::Rectangle<int> (w, h).toFloat(), e.name, e.use.isEmpty() ? juce::String (" ") : e.use, e.own && e.category != Boards::usualCategory ? e.category + ", yours" : e.category,
                    i == panel.heard(), chosen, chosen && (panel.list_.hasKeyboardFocus (true) || panel.search_.hasKeyboardFocus (true)) });
}

juce::String BoardsPanel::Rows::getNameForRow (int i)
{
    if (! juce::isPositiveAndBelow (i, panel.shown_.size())) return {};
    const auto& e = panel.shown_[static_cast<std::size_t> (i)];
    return e.name + (i == panel.heard() ? ", loaded" : "") + (e.own ? ", yours" : "") + ", " + e.category + (e.use.isEmpty() ? juce::String() : ": " + e.use);
}

void BoardsPanel::Groups::paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool chosen)
{
    draw::row (g, { juce::Rectangle<int> (w, h).toFloat(), panel.names_[i], {}, {}, false, chosen, chosen && panel.groups_.hasKeyboardFocus (true) });
}

BoardsPanel::BoardsPanel (Boards& b) : boards_ (b)
{
    setTitle ("Boards");
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &search_, &save_, &saveAs_, &close_, &groups_, &list_, &unread_, &rename_, &remove_ }) addAndMakeVisible (*c);
    addChildComponent (sheet_);
    list_.setTitle ("Boards");
    list_.setModel (&rowsModel_);
    list_.setRowHeight (rowHeight);
    groups_.setTitle ("Categories");
    groups_.setModel (&groupsModel_);
    groups_.setRowHeight (groupHeight);
    for (auto* l : { &list_, &groups_ }) { l->setOutlineThickness (0); l->getViewport()->setScrollBarThickness (10); }

    search_.setTextToShowWhenEmpty ("Search by name, style, use or pedal", colours::dim);
    search_.onTextChange = [this] { typed(); };
    search_.onKey = [this] (const KeyPress& k)
    {
        const int code = k.getKeyCode();
        if (k.getModifiers().isAnyModifierKeyDown() || (code != KeyPress::upKey && code != KeyPress::downKey && code != KeyPress::pageUpKey && code != KeyPress::pageDownKey && code != KeyPress::returnKey))
            return false;
        typed(); // the news of a letter may still be on its way
        list_.keyPressed (k);
        if (const auto* e = chosen(); e != nullptr && code != KeyPress::returnKey) announce (rowsModel_.getNameForRow (list_.getSelectedRow()));
        return true;
    };
    save_.setHelpText ("Writes your changes into this board of yours");
    saveAs_.setHelpText ("Keeps what you hear now as a new board of your own");
    rename_.setHelpText ("Gives the chosen board of yours another name");
    remove_.setHelpText ("Deletes the chosen board of yours");
    save_.onClick = [this] { save(); };
    saveAs_.onClick = [this] { saveAs(); };
    rename_.onClick = [this] { rename(); };
    remove_.onClick = [this] { remove(); };
    close_.onClick = [this] { close(); };
    unread_.onClick = [this] { sheet_.tell ("These files can't be read", unread()); };
    sheet_.onClosed = [this] { if (isShowing()) list_.grabKeyboardFocus(); };
    boards_.addChangeListener (this);
}

BoardsPanel::~BoardsPanel()
{
    boards_.removeChangeListener (this);
    list_.setModel (nullptr);
    groups_.setModel (nullptr);
}

//==============================================================================
const Boards::Entry* BoardsPanel::chosen() const
{
    const int i = list_.getSelectedRow();
    return juce::isPositiveAndBelow (i, shown_.size()) ? &shown_[static_cast<std::size_t> (i)] : nullptr;
}

static int placeOf (const std::vector<Boards::Entry>& in, const juce::String& name, bool own)
{
    const auto at = std::find_if (in.begin(), in.end(), [&] (const Boards::Entry& e) { return e.own == own && e.name == name; });
    return at == in.end() ? -1 : static_cast<int> (at - in.begin());
}

int BoardsPanel::heard() const { return current_.name.isEmpty() ? -1 : placeOf (shown_, current_.name, current_.own); }

void BoardsPanel::open()
{
    if (isVisible()) return;
    search_.setText ({}, false);
    names_.clear();
    current_ = boards_.current();
    setVisible (true);
    boards_.refresh(); // another project may have saved something
    reload();
    groups_.selectRow (0);
    if (const int at = heard(); at >= 0) list_.selectRow (at);
    else list_.selectRow (0);
    if (isShowing()) list_.grabKeyboardFocus(); // and not the search: the space bar still belongs to the host
    if (onOpen) onOpen (true);
}

void BoardsPanel::close()
{
    if (! isVisible()) return;
    sheet_.setVisible (false);
    setVisible (false);
    if (onOpen) onOpen (false);
}

void BoardsPanel::reload()
{
    const auto before = names_[juce::jmax (0, groups_.getSelectedRow())];
    names_ = { "All", "Yours" };
    names_.addArray (boards_.categories());
    groups_.updateContent();
    groups_.selectRow (juce::jmax (0, names_.indexOf (before)), false, true);
    find();
}

void BoardsPanel::find()
{
    const auto* was = chosen();
    const auto name = was != nullptr ? was->name : juce::String();
    const bool own = was != nullptr && was->own;
    const int group = groups_.getSelectedRow();
    searched_ = search_.getText();
    shown_ = boards_.find (searched_, group > yours ? names_[group] : juce::String());
    if (group == yours) std::erase_if (shown_, [] (const Boards::Entry& e) { return ! e.own; });
    list_.updateContent();
    const int at = placeOf (shown_, name, own);
    list_.selectRow (at >= 0 ? at : 0);
    choiceChanged();
    repaint();
}

void BoardsPanel::typed()
{
    if (search_.getText() == searched_) return;
    find();
    if (shown_.empty() && searched_.trim().isNotEmpty()) groups_.selectRow (0); // it may stand in another category
}

/** A few of them, and how many more there are and where. */
juce::String BoardsPanel::unread()
{
    static constexpr int most = 4;
    const auto& all = boards_.unreadable();
    juce::StringArray lines;
    for (int i = 0; i < juce::jmin (most, all.size()); ++i) lines.add ((all[i].length() > 160 ? all[i].substring (0, 160) + "..." : all[i] + "."));
    if (all.size() > most) lines.add ("And " + juce::String (all.size() - most) + " more in " + boards_.folder().getFullPathName());
    return lines.joinIntoString ("\n");
}

void BoardsPanel::choiceChanged()
{
    const auto* e = chosen();
    for (auto* b : { &rename_, &remove_ }) b->setEnabled (e != nullptr && e->own);
    save_.setEnabled (current_.own && current_.changed);
    unread_.setVisible (! boards_.unreadable().isEmpty());
}

void BoardsPanel::show (const Boards::Current& c)
{
    const bool same = c.name == current_.name && c.own == current_.own;
    current_ = c;
    if (! isVisible()) return;
    choiceChanged();
    if (! same) list_.repaint();
}

void BoardsPanel::load (int row)
{
    if (! juce::isPositiveAndBelow (row, shown_.size())) return;
    const auto e = shown_[static_cast<std::size_t> (row)];
    if (const auto now = boards_.current(); now.name != e.name || now.own != e.own || now.changed) boards_.load (e); // or it would be a step of undo for nothing
    show (boards_.current());
    list_.selectRow (row);
    if (onChange) onChange();
}

void BoardsPanel::step (int by)
{
    current_ = boards_.current();
    const bool here = isVisible() && ! shown_.empty();
    const auto all = here ? shown_ : boards_.all();
    if (all.empty()) return;
    const int count = static_cast<int> (all.size()), at = current_.name.isEmpty() ? -1 : placeOf (all, current_.name, current_.own);
    const int to = at < 0 ? (by > 0 ? 0 : count - 1) : (at + by + count) % count;
    if (here) { load (to); return; }
    const auto& e = all[static_cast<std::size_t> (to)];
    boards_.load (e);
    announce (e.name + ". " + e.use);
    if (onChange) onChange();
}

//============================================================================== the user's own
void BoardsPanel::say (const juce::String& wrong) { if (wrong.isNotEmpty()) sheet_.tell ("That didn't work", wrong); }

void BoardsPanel::save()
{
    const auto now = boards_.current();
    if (! now.own || ! boards_.isTaken (now.name)) { saveAs(); return; }
    const auto lost = boards_.notSaved();
    sheet_.ask ("Save your changes?", (boards_.isNewer (now.name) ? "Another project has saved a newer board \"" + now.name + "\" in the meantime. This writes over it."
                                                                  : "This writes over your board \"" + now.name + "\".") + (lost.isEmpty() ? juce::String() : "\n" + lost), "Save", [this, now]
    {
        const auto wrong = boards_.save (now.name, now.category, now.use, now.tags);
        show (boards_.current());
        if (onChange) onChange();
        say (wrong);
    });
}

void BoardsPanel::overwrite (const AskSheet::Answer& a, const juce::StringArray& tags)
{
    const auto wrong = boards_.save (a.name, a.category, a.use, tags);
    show (boards_.current());
    if (wrong.isNotEmpty()) { say (wrong); return; }
    search_.setText ({}, false);
    groups_.selectRow (0);
    find();
    list_.selectRow (juce::jmax (0, heard()));
    if (onChange) onChange();
}

void BoardsPanel::saveAs()
{
    const auto now = boards_.current();
    juce::StringArray categories { Boards::usualCategory };
    for (const auto& c : boardCategories()) categories.add (text (c));
    for (const auto& c : boards_.categories()) categories.addIfNotAlreadyThere (c);
    sheet_.form ("Save as a board of your own", { now.name.isEmpty() ? juce::String ("My board") : now.own ? now.name : "My " + now.name, now.use, now.category.isEmpty() ? juce::String (Boards::usualCategory) : now.category },
                 categories, "Save", [this, tags = now.tags] (const AskSheet::Answer& a)
    {
        if (a.name.isEmpty()) return juce::String ("The board needs a name");
        if (boards_.isTaken (a.name))
            sheet_.ask ("Replace it?", "You already have a board called \"" + a.name + "\". This writes over it.", "Replace", [this, a, tags] { overwrite (a, tags); });
        else
            overwrite (a, tags);
        return juce::String();
    }, boards_.notSaved());
}

void BoardsPanel::rename()
{
    const auto* one = chosen();
    if (one == nullptr || ! one->own) return;
    sheet_.form ("Rename " + one->name, { one->name, {}, {} }, {}, "Rename", [this, e = *one] (const AskSheet::Answer& a)
    {
        if (a.name.isEmpty()) return juce::String ("The board needs a name");
        if (a.name != e.name && boards_.isTaken (a.name)) return juce::String ("You already have a board of that name");
        const auto wrong = boards_.rename (e, a.name);
        if (wrong.isNotEmpty()) { say (wrong); return juce::String(); }
        show (boards_.current());
        find();
        if (const int at = placeOf (shown_, a.name, true); at >= 0) list_.selectRow (at);
        if (onChange) onChange();
        return juce::String();
    });
}

void BoardsPanel::remove()
{
    const auto* one = chosen();
    if (one == nullptr || ! one->own) return;
    sheet_.ask ("Delete this board?", "\"" + one->name + "\" is deleted for good. Projects that use it stay as they are.", "Delete", [this, e = *one]
    {
        const int row = list_.getSelectedRow();
        const auto wrong = boards_.remove (e);
        find();
        list_.selectRow (juce::jmin (row, static_cast<int> (shown_.size()) - 1));
        if (onChange) onChange();
        say (wrong);
    });
}

//==============================================================================
void BoardsPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == this && ! card().contains (e.getPosition())) close();
}

bool BoardsPanel::keyPressed (const KeyPress& key)
{
    if (sheet_.isVisible()) return sheet_.keyPressed (key);
    if (key == KeyPress (KeyPress::escapeKey)) { close(); return true; }
    if (key == KeyPress ('f', juce::ModifierKeys::commandModifier, 0)) { search_.grabKeyboardFocus(); return true; }
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()) return false;
    const int code = key.getKeyCode();
    if (code == KeyPress::upKey || code == KeyPress::downKey || code == KeyPress::returnKey) return list_.keyPressed (key);
    const auto letter = key.getTextCharacter();
    if (letter > ' ' && letter != 127)
    {
        search_.setText (search_.getText() + juce::String::charToString (letter), true);
        if (search_.isShowing()) search_.grabKeyboardFocus();
        search_.moveCaretToEnd();
        typed();
        return true;
    }
    return false;
}

void BoardsPanel::resized()
{
    sheet_.setBounds (getLocalBounds());
    auto in = card().reduced (18, 14);
    auto top = in.removeFromTop (30);
    close_.setBounds (top.removeFromRight (close_.idealWidth()));
    top.removeFromRight (20);
    for (auto* b : { &saveAs_, &save_ }) { b->setBounds (top.removeFromRight (b->idealWidth())); top.removeFromRight (8); }
    top.removeFromLeft (groupWidth + 14);
    search_.setBounds (top.removeFromLeft (330));
    in.removeFromTop (12);
    auto bottom = in.removeFromBottom (30);
    in.removeFromBottom (8);
    for (auto* b : { &remove_, &rename_ }) { b->setBounds (bottom.removeFromRight (b->idealWidth())); bottom.removeFromRight (8); }
    unread_.setBounds (bottom.removeFromRight (unread_.idealWidth()));
    groups_.setBounds (in.removeFromLeft (groupWidth));
    in.removeFromLeft (14);
    list_.setBounds (in);
}

void BoardsPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::deep.withAlpha (0.55f));
    draw::sheet (g, card().toFloat());
    const auto in = card().reduced (18, 14);
    write (g, "Boards", in.withHeight (30).withTrimmedLeft (10).withWidth (groupWidth - 10).toFloat(), font (17, true), colours::light);
    g.setColour (colours::line);
    g.fillRect (groups_.getRight() + 6, groups_.getY(), 2, groups_.getHeight());
    if (shown_.empty())
    {
        const bool searched = search_.getText().trim().isNotEmpty();
        const bool own = groups_.getSelectedRow() == yours;
        write (g, searched ? own ? "None of your own boards has all of these words" : groups_.getSelectedRow() > yours ? "No board in this category has all of these words" : "No board has all of these words"
                           : boards_.unreadable().isEmpty() ? "You have no boards of your own yet. Choose Save as to keep what you hear now" : "None of your own boards can be read",
               list_.getBounds().withHeight (60).toFloat(), font (15), colours::soft, juce::Justification::centred);
    }
    const int bad = boards_.unreadable().size();
    const auto count = juce::String (shown_.size()) + (shown_.size() == 1 ? " board" : " boards");
    write (g, bad == 0 ? count : count + ". " + juce::String (bad) + (bad == 1 ? " file" : " files") + " in your folder can't be read",
           juce::Rectangle<int> (list_.getX() + 10, rename_.getY(), (unread_.isVisible() ? unread_.getX() : rename_.getX()) - list_.getX() - 18, 30).toFloat(), font (13), colours::soft);
}

} // namespace poljin::ui
