// From Takatalvi's ui/BoardEdit.h at 38f3e2b, changed for Poljin.
#pragma once
#include <optional>
#include "engine/Pedals.h"

/** Orders as the hand sees them: one row in which the amp has a place too. Place 0 is nearest the string,
    and with n pedals the row has n + 1 places. Nothing here knows of a window. */
namespace poljin::ui {

inline int placeOf (const poljin::BoardOrder& o, poljin::PedalId p) noexcept
{
    for (int i = 0; i < o.count; ++i)
        if (o.pedals[static_cast<std::size_t> (i)] == p)
            return i < o.beforeAmp ? i : i + 1;
    return -1;
}

/** Nothing for the amp's own place. */
inline std::optional<poljin::PedalId> pedalAt (const poljin::BoardOrder& o, int place) noexcept
{
    if (place < 0 || place > o.count || place == o.beforeAmp)
        return {};
    return o.pedals[static_cast<std::size_t> (place < o.beforeAmp ? place : place - 1)];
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

/** The order after `p` is put on `place`, wherever it was. The amp and the others make room. Nothing if the
    board is full. */
inline std::optional<poljin::BoardOrder> placed (const poljin::BoardOrder& o, poljin::PedalId p, int place) noexcept
{
    auto to = taken (o, p);
    if (to.count >= poljin::kMaxOnBoard)
        return {};
    place = place < 0 ? 0 : place > to.count + 1 ? to.count + 1 : place;
    const bool before = place <= to.beforeAmp;
    const int at = before ? place : place - 1;
    for (int i = to.count; i > at; --i)
        to.pedals[static_cast<std::size_t> (i)] = to.pedals[static_cast<std::size_t> (i - 1)];
    to.pedals[static_cast<std::size_t> (at)] = p;
    ++to.count;
    to.beforeAmp += before ? 1 : 0;
    return to;
}

} // namespace poljin::ui
