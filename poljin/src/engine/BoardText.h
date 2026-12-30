#pragma once
#include "Pedals.h"
#include <optional>

namespace poljin {

/** `routa.1 pakkanen.1 | kaiku.1`, where the bar is the amp. An empty board is an empty text. Presets,
    saved projects and the renderer all use it. */
std::string boardText (const BoardOrder&);
/** Nothing if it breaks a rule, and `why` says which. */
std::optional<BoardOrder> parseBoard (std::string_view, std::string& why);

/** No pedal twice, at most 12, and the amp somewhere among them. */
bool isValid (const BoardOrder&) noexcept;
/** The same board with nothing in the places it does not use, so that == compares what stands on it. */
BoardOrder tidy (const BoardOrder&) noexcept;
bool stands (const BoardOrder&, PedalId) noexcept;
/** The board without that pedal. */
BoardOrder without (const BoardOrder&, PedalId) noexcept;

} // namespace poljin
