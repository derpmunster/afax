#pragma once
#include "Params.h"
#include "Pedals.h"
#include <optional>
#include <string>
#include <vector>

namespace poljin {

/** What the five quick knobs move (docs/CONTRACTS.md, "Quick knobs"). Plain data, for any thread but the audio thread. */
struct QuickTarget
{
    std::string id;            ///< a knob's parameter ID: `ped_pakkanen_1_drive`, `amp_gain`. Never a menu, a switch or an amount of dB
    float amount = 0;          ///< -1 to 1: added when the quick knob is at its end, and taken away at its start
    bool operator== (const QuickTarget&) const = default;
};
using QuickMap = std::array<std::vector<QuickTarget>, static_cast<std::size_t> (kNumQuick)>; ///< Drive, Body, Bite, Motion, Space
inline constexpr std::size_t kMostTargets = 6; ///< for one quick knob

/** What the knobs move on a board that says nothing else: only pedals that stand on it, and the amp. */
QuickMap usualQuick (const BoardOrder&);
/** `drive: ped_pakkanen_1_drive +0.4, amp_gain +0.2; space: ped_usva_1_blend +0.5` */
std::string quickText (const QuickMap&);
std::optional<QuickMap> parseQuick (std::string_view, std::string& why);

} // namespace poljin
