#pragma once
#include "Controls.h"
#include "plugin/Boards.h"
#include <functional>
#include <vector>

/** The ready boards: what stands in the bar for them, and the list that lies over the board. */
namespace poljin::ui {

/** The name of the board. A click opens the list. */
class BoardButton final : public juce::Button
{
public:
    BoardButton();
    void show (const Boards::Current&);
    void setOpen (bool o) { if (std::exchange (open_, o) != o) repaint(); }
    juce::String shown() const { return name_ + (edited_ ? ", edited" : ""); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    juce::String name_ { "Choose a board" };
    bool edited_ = false, open_ = false;
};

/** A button with a drawing. Its name is for screen readers. */
class MarkButton final : public juce::Button
{
public:
    MarkButton (const juce::String& name, Mark m) : Button (name), mark_ (m) { setTitle (name); setMouseClickGrabsKeyboardFocus (false); }
    void paintButton (juce::Graphics& g, bool over, bool down) override { draw::mark (g, getLocalBounds().toFloat(), mark_, isEnabled(), over, down, hasKeyboardFocus (false)); }

private:
    const Mark mark_;
};

/** One line to type in, with what it is for in front of it. */
class Field final : public juce::TextEditor
{
public:
    explicit Field (const juce::String& name);
    std::function<bool (const juce::KeyPress&)> onKey; ///< hears of each key first
    bool keyPressed (const juce::KeyPress& k) override { return (onKey && onKey (k)) || TextEditor::keyPressed (k); }
};

/** A question over the list, or a form: a name, what the board is for, and its category. */
class AskSheet final : public juce::Component
{
public:
    AskSheet();
    void ask (const juce::String& title, const juce::String& words, const juce::String& yes, std::function<void()>);
    void tell (const juce::String& title, const juce::String& words);
    struct Answer { juce::String name, use, category; };
    /** `done` gives back what is wrong with it, for the user to read, or nothing. Without categories it asks only for the name.
        `note` is something to know before. */
    void form (const juce::String& title, const Answer& start, const juce::StringArray& categories, const juce::String& yes, std::function<juce::String (const Answer&)> done, const juce::String& note = {});
    void close();
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {} ///< goes no further
    bool keyPressed (const juce::KeyPress&) override;

    // For tests
    Field& name() noexcept { return name_; }
    Field& use() noexcept { return use_; }
    juce::Button& category() noexcept { return category_; }
    TextButton& yesButton() noexcept { return yes_; }
    TextButton& noButton() noexcept { return no_; }
    juce::String title() const { return title_; }
    juce::String words() const { return words_; }
    juce::String note() const { return note_; }
    bool hasRoom() const; ///< for all of the words
    juce::PopupMenu categoryMenu();

private:
    struct Pick final : juce::Button
    {
        Pick() : Button ("Category") { setMouseClickGrabsKeyboardFocus (false); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        { draw::menu (g, { {}, getLocalBounds().toFloat(), {}, text, 1, 0, true, false, over, down, hasKeyboardFocus (false) }); }
        juce::String text;
    };
    void open (const juce::String& title, const juce::String& words, const juce::String& yes, bool fields, bool more);
    void press();
    juce::Rectangle<int> card() const;
    juce::TextLayout laid() const;   ///< the words of any length: those of a question, or the note of a form
    int wordsHeight() const;

    static constexpr int cardWidth = 520;
    juce::String title_, words_, note_;
    Field name_ { "Name" }, use_ { "What it is for" };
    Pick category_;
    TextButton yes_ { "Save" }, no_ { "Cancel" };
    juce::StringArray categories_;
    std::function<juce::String (const Answer&)> done_;
    bool fields_ = false, more_ = false;
};

/** The list of the boards. It lies over the pedals, stays open while people try one after the other, and closes with Esc or a click
    beside it. All of the keys work: letters search, arrows go through the list, Return loads. */
class BoardsPanel final : public juce::Component, private juce::ChangeListener
{
public:
    explicit BoardsPanel (Boards&);
    ~BoardsPanel() override;

    void open();
    void close();
    std::function<void (bool)> onOpen;  ///< true: it has opened
    std::function<void()> onChange;     ///< a board was loaded or saved
    /** The next or the one before: of what the list shows while it is open, and otherwise of all boards. */
    void step (int by);
    /** Marks the one that is heard. */
    void show (const Boards::Current&);

    void save();
    void saveAs();
    void rename();
    void remove();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // For tests, and for whoever wants to point at something
    Field& search() noexcept { return search_; }
    AskSheet& sheet() noexcept { return sheet_; }
    juce::ListBox& list() noexcept { return list_; }
    juce::ListBox& groups() noexcept { return groups_; }
    TextButton& saveButton() noexcept { return save_; }
    TextButton& renameButton() noexcept { return rename_; }
    TextButton& removeButton() noexcept { return remove_; }
    TextButton& unreadableButton() noexcept { return unread_; }
    const std::vector<Boards::Entry>& shown() const noexcept { return shown_; }
    const Boards::Entry* chosen() const;
    int heard() const;                  ///< its place in the list, or -1
    const juce::StringArray& groupNames() const noexcept { return names_; }
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (1000, 0).withY (8).withHeight (juce::jmin (592, getHeight() - 16)); }

private:
    struct Rows final : juce::ListBoxModel
    {
        explicit Rows (BoardsPanel& p) : panel (p) {}
        int getNumRows() override { return static_cast<int> (panel.shown_.size()); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        juce::String getNameForRow (int) override;
        void listBoxItemClicked (int row, const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) panel.load (row); }
        void returnKeyPressed (int row) override { panel.load (row); }
        void deleteKeyPressed (int) override { panel.remove(); }
        void selectedRowsChanged (int) override { panel.choiceChanged(); }
        BoardsPanel& panel;
    };
    struct Groups final : juce::ListBoxModel
    {
        explicit Groups (BoardsPanel& p) : panel (p) {}
        int getNumRows() override { return panel.names_.size(); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        juce::String getNameForRow (int row) override { return panel.names_[row]; }
        void selectedRowsChanged (int) override { panel.find(); }
        BoardsPanel& panel;
    };
    juce::String unread();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { if (isVisible()) reload(); }
    void reload();                      ///< all of it, and stays where it was
    void find();                        ///< what the list shows
    void typed();                       ///< the search has other words
    void load (int row);
    void choiceChanged();
    void say (const juce::String& wrong);
    void overwrite (const AskSheet::Answer&, const juce::StringArray& tags);

    static constexpr int rowHeight = 30, groupHeight = 25, groupWidth = 176;

    Boards& boards_;
    Boards::Current current_;
    std::vector<Boards::Entry> shown_;
    juce::String searched_;             ///< what shown_ was found with
    juce::StringArray names_;           ///< "All", "Yours", and the categories
    Rows rowsModel_ { *this };
    Groups groupsModel_ { *this };
    juce::ListBox list_, groups_;
    Field search_ { "Search" };
    TextButton save_ { "Save" }, saveAs_ { "Save as" }, close_ { "Close" }, rename_ { "Rename" }, remove_ { "Delete" }, unread_ { "Which files?" };
    AskSheet sheet_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoardsPanel)
};

} // namespace poljin::ui
