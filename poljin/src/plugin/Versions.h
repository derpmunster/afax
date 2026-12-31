#pragma once
#include "engine/BoardFile.h"
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <memory>
#include <optional>

namespace poljin {

/** The ready board that a board began as. */
struct ReadyBoard
{
    BoardFile board;               ///< as it was when it was loaded or saved, with the quick knobs
    bool own = false;              ///< the user's, and not Poljin's
};

/** Versions 1 to 4 of the whole board. One of them is heard and lives in the parameters; this keeps the other three. As in ÄfÄX, an
    empty one that is chosen begins as a copy of the one before it. Plain data: BoardKeeper switches, and undo puts a former one back.

    What belongs to the player (`input_gain`, `tuner`, `bypass`) is the same in all of them, and so is the recording of an own cabinet. */
struct Versions
{
    static constexpr int count = 4;
    struct Kept
    {
        BoardFile board;           ///< with where the quick knobs stand
        std::shared_ptr<const ReadyBoard> ready;
    };

    std::array<std::optional<Kept>, static_cast<std::size_t> (count)> kept; ///< nothing for the one that is heard
    std::array<std::string, static_cast<std::size_t> (count)> unread; ///< the text of one that can't be read, which is saved again until something else takes its place
    int now = 0;

    /** As properties of the project. One that can't be read is empty, and its text is in `unread`. */
    void save (juce::ValueTree&) const;
    static Versions load (const juce::ValueTree&);
};

/** A ready board as text, in a project. */
void saveReady (juce::ValueTree&, const juce::String& name, const ReadyBoard*);
std::shared_ptr<const ReadyBoard> loadReady (const juce::ValueTree&, const juce::String& name);

} // namespace poljin
