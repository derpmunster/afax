#pragma once
#include "BoardKeeper.h"
#include "ui/Parts.h"
#include <map>
#include <memory>
#include <vector>

namespace poljin {

/** The ready boards: Poljin's own, which are inside the plugin, and the user's, one text file each (engine/BoardFile.h).

    Loading one sets the whole board and every parameter but `input_gain`, `tuner` and `bypass`, puts the quick knobs at rest, and is
    one step of undo (BoardKeeper::undo). Window thread only. Sends a change message when the list has changed; the BoardKeeper sends
    one when a board was loaded, saved or undone, or its order has changed. A knob that is turned sends none, so ask for current() by a timer. */
class Boards final : public juce::ChangeBroadcaster
{
public:
    Boards (BoardKeeper&, const ui::CabinetModel&, const ui::CaptureModel&);

    struct Entry
    {
        juce::String name, category, use;              ///< `use` is one line of what it is for
        juce::StringArray tags;
        bool own = false;                              ///< the user's
        juce::File file;                               ///< of the user's
        std::shared_ptr<const BoardFile> board;
    };
    /** By category in their order, then by name; in each category the user's come last. */
    const std::vector<Entry>& all();
    /** Those of all() that have every word in the name, the category, the tags, the line of what it is for or a pedal's name. */
    std::vector<Entry> find (const juce::String& words, const juce::String& category = {});
    /** Those that have a board, in the order of all(). */
    juce::StringArray categories();
    /** Files in the user's folder that can't be read, each with the reason. */
    const juce::StringArray& unreadable() { all(); return unreadable_; }
    /** Reads the user's folder again: another window or project may have saved something. For when the list is opened. */
    void refresh();

    /** As it is in its file now, which another project may have written since the list was read. What it needs and doesn't bring along, an own
        amp for one, is told through BoardKeeper::tell(). */
    void load (const Entry&);

    struct Current
    {
        juce::String name, category, use;              ///< empty if no ready board was ever loaded
        juce::StringArray tags;
        bool own = false, changed = false;             ///< something that a ready board sets isn't as it was when it was loaded or saved
    };
    Current current() const;

    // These give back what went wrong, for the user to read, or nothing.
    /** What is heard now, but for a recording of the user's: of an own amp or cabinet the file has only the name. notSaved() says so, and is
        for the question before it. The quick knobs are worked into the pedals, so that it sounds the same with them at rest. One of the user's own
        that has the same name is written over: ask first, with isTaken(). */
    juce::String save (const juce::String& name, const juce::String& category, const juce::String& use = {}, const juce::StringArray& tags = {});
    juce::String rename (const Entry&, const juce::String& name);
    juce::String remove (const Entry&);
    juce::String notSaved() const;
    /** Has somebody else saved another board of this name since this Poljin loaded or saved it? */
    bool isNewer (const juce::String& name);
    /** Does one of the user's boards have this name? */
    bool isTaken (const juce::String& name);

    juce::File folder() const { return folder_; }
    void setFolder (const juce::File& f) { folder_ = f; refresh(); }
    static constexpr const char* usualCategory = "My Boards"; ///< for one that is saved without a category

private:
    void read();
    /** What its file says now. Nothing if it is gone or can't be read. */
    static std::optional<BoardFile> present (const juce::File&);
    void sayMissing (const BoardFile&);
    const Entry* ownCalled (const juce::String& name);
    juce::File newFile (const BoardFile&) const;
    juce::String write (const BoardFile&, const juce::File&);

    BoardKeeper& keeper_;
    const ui::CabinetModel& cabinet_; // these two may not be made yet when this is
    const ui::CaptureModel& amp_;
    std::map<juce::String, BoardFile> seen_;           ///< the user's boards by name, as they were when they were loaded or saved here
    juce::File folder_;
    std::vector<Entry> all_;
    juce::StringArray unreadable_;
    bool isRead_ = false;                              ///< only when somebody asks: a host that looks for plugins needs no list

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Boards)
};

} // namespace poljin
