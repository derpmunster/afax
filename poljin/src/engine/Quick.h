#pragma once
#include "Params.h"
#include "BoardText.h"
#include "Pedals.h"
#include <cstdint>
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
/** `drive: ped_pakkanen_1_drive +0.4, amp_gain +0.2; space: ped_usva_1_blend +0.5`. A knob that moves nothing isn't mentioned, so a
    map that moves nothing at all is an empty text. */
std::string quickText (const QuickMap&);
std::optional<QuickMap> parseQuick (std::string_view, std::string& why);
/** For a project, which may come from a newer Poljin: nothing that isn't known here makes it refuse the rest. A target that has the look of
    an ID stays in the map, where it moves nothing and is saved again. More quick knobs than five are left out. */
std::optional<QuickMap> parseProjectQuick (std::string_view, std::string& why);
/** A knob that this Poljin doesn't have, but for those of a pedal it doesn't have either. */
bool hasUnknown (const QuickMap&, const std::vector<Stranger>&);
/** Without all targets that aren't known here. */
QuickMap onlyKnown (QuickMap);
/** The rules that parseQuick() keeps, for a map that was made in another way. */
bool isValid (const QuickMap&, std::string& why);
/** False for what no quick knob moves; `why` says what it is. */
bool canBeQuick (std::string_view id, std::string& why);

//==============================================================================
/** A map as the audio thread reads it: places in tables and no text. Made by quickPlan() on another thread. */
struct QuickPlan
{
    using Amounts = std::array<float, static_cast<std::size_t> (kNumQuick)>;
    struct Target
    {
        int pedal = -1, slot = 0;           ///< or, if pedal is -1,
        ParamId param = ParamId::Count;
        Amounts amounts {};
    };
    std::vector<Target> targets;            ///< every knob that is moved, once
    std::array<std::array<std::int8_t, static_cast<std::size_t> (kPedalSlots)>, static_cast<std::size_t> (kNumPedals)> ofPedal {}; ///< the place in targets, or -1
    std::array<std::int8_t, static_cast<std::size_t> (kNumParams)> ofParam {};
};
/** Without the pedals that don't stand on the board. */
QuickPlan quickPlan (const QuickMap&, const BoardOrder&);

/** A knob's value in the sound. With the quick knobs in the middle it is `own` to the last bit. */
inline float quickValue (float own, const QuickPlan::Amounts& amounts, const QuickPlan::Amounts& quick) noexcept
{
    float sum = 0;
    for (std::size_t k = 0; k < quick.size(); ++k) sum += amounts[k] * 2.0f * (quick[k] - 0.5f);
    const float to = own + sum;
    return sum == 0 ? own : to < 0 ? 0.0f : to > 1 ? 1.0f : to;
}

} // namespace poljin
