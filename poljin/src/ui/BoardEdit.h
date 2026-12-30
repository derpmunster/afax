// From Takatalvi's ui/BoardEdit.h at 38f3e2b, changed for Poljin.
#pragma once
#include <algorithm>
#include <optional>
#include "engine/Pedals.h"

/** Orders as the hand sees them: one row in which the amp and the cabinet have a place each. Place 0 is nearest the
    string, and with n pedals the row has n + 2 places. Nothing here knows of a window. */
namespace poljin::ui {

inline int placeOf (const poljin::BoardOrder& o, poljin::PedalId p) noexcept
{
    for (int i = 0; i < o.count; ++i)
        if (o.pedals[static_cast<std::size_t> (i)] == p)
            return i < o.beforeAmp ? i : i + 2;
    return -1;
}

inline int lastPlace (const poljin::BoardOrder& o) noexcept { return o.count + 1; }

/** Nothing for the places of the amp and the cabinet. */
inline std::optional<poljin::PedalId> pedalAt (const poljin::BoardOrder& o, int place) noexcept
{
    if (place < 0 || place > lastPlace (o) || place == o.beforeAmp || place == o.beforeAmp + 1)
        return {};
    return o.pedals[static_cast<std::size_t> (place < o.beforeAmp ? place : place - 2)];
}

inline poljin::BoardOrder taken (const poljin::BoardOrder& o, poljin::PedalId p) noexcept
{
    poljin::BoardOrder left;
    for (int i = 0; i < o.count; ++i)
        if (const auto q = o.pedals[static_cast<std::size_t> (i)]; ! (q == p))
        {
            left.pedals[static_cast<std::size_t> (left.count++)] = q;
            left.beforeAmp += i < o.beforeAmp ? 1 : 0;
        }
    return left;
}

/** The order after `p` is put on `place`, wherever it was. The others make room. Nothing stands
    between the amp and the cabinet: what is put there comes after them. Nothing if the board is full. */
inline std::optional<poljin::BoardOrder> placed (const poljin::BoardOrder& o, poljin::PedalId p, int place) noexcept
{
    auto to = taken (o, p);
    if (to.count >= poljin::kMaxOnBoard)
        return {};
    const bool before = place <= to.beforeAmp;
    const int at = before ? std::max (0, place) : std::clamp (place - 2, to.beforeAmp, to.count);
    for (int i = to.count; i > at; --i)
        to.pedals[static_cast<std::size_t> (i)] = to.pedals[static_cast<std::size_t> (i - 1)];
    to.pedals[static_cast<std::size_t> (at)] = p;
    ++to.count;
    to.beforeAmp += before ? 1 : 0;
    return to;
}

} // namespace poljin::ui
