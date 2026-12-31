#pragma once
#include "BoardText.h"
#include "Quick.h"
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poljin {

/** A ready board: what stands on it, what is set, and what it is for. One text file each, in content/boards and in the user's folder:

        poljin board 1
        name = Glass Morning
        category = Clean
        tags = glassy, wide
        for = Open chords that ring into each other
        board = paine.1 | usva.1
        quick = space: ped_usva_1_blend +0.4        (left out: the usual map)

        amp_gain = 0.3
        ped_usva_1_mode = 2     # Plate

    What isn't in it has its default, and what is wrong with it is said. Lines that begin with # are for people.

    A project and a user's own board name everything that is heard, also what stands at its default, so that they sound the same when a later
    Poljin has other defaults. There, `usual = ` holds what the usual map was. `own amp = ` and `own cabinet = ` give the names of recordings
    of the user's that were chosen. The recordings themselves are in no board. */
struct BoardFile
{
    std::string name, category, use;                ///< UTF-8
    std::vector<std::string> tags;
    BoardOrder order {};
    std::optional<QuickMap> quick;
    std::vector<std::pair<std::string, float>> values; ///< plain, only what differs from its default, in the order of the tables
    std::optional<std::string> ownAmp {}, ownCabinet {};   ///< the name, which is empty if none was loaded
    // Of a project from a newer Poljin: what this one doesn't know, to be saved again
    std::vector<Stranger> strangers {};
    std::vector<std::pair<std::string, std::string>> strangeLines {};
    bool operator== (const BoardFile&) const = default;
};
inline constexpr std::string_view kBoardFileEnd = ".board";

/** The categories of the ready boards, in the order in which they are listed. A user's own may have others. */
const std::vector<std::string_view>& boardCategories();

/** `input_gain`, `tuner` and `bypass` belong to the player and not to a board. */
bool keptByBoards (std::string_view id) noexcept;

/** `whole`: with what stands at its default, as projects and users' own boards keep it. */
std::string boardFileText (const BoardFile&, bool whole = false);
/** Nothing if anything in it is unknown or out of its range, and `why` says what and in which line. A project also keeps where the
    quick knobs stood in such a text; a file may not, since they rest when a board is loaded. And in a project, what isn't known is kept apart,
    and a number that is out of its range goes to the nearest one, so that one line of a newer Poljin doesn't take the whole board away. */
std::optional<BoardFile> parseBoardFile (std::string_view, std::string& why, bool ofProject = false);

/** One line without spaces at its ends, as a file can keep it. */
std::string oneLine (std::string_view);
/** A file's name for a board of any name. Other names give other files, also where A and a are the same, and every system takes it. */
std::string boardFileName (std::string_view name);

} // namespace poljin
