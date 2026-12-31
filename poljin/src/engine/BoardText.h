#pragma once
#include "Pedals.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace poljin {

/** A pedal in a project from a newer Poljin that this one doesn't have. It isn't heard, and it is saved again where it stood. */
struct Stranger
{
    std::string word;          ///< `laine.1`
    bool behindAmp = false;
    int at = 0;                ///< so many pedals that are known stand before it on its side of the amp
    bool operator== (const Stranger&) const = default;
};
/** `routa.1 pakkanen.1 | kaiku.1`, where the bar is the amp. An empty board is an empty text. Presets,
    saved projects and the renderer all use it. */
std::string boardText (const BoardOrder&, const std::vector<Stranger>& = {});
/** Nothing if it breaks a rule, and `why` says which. With `strangers` a pedal that isn't known breaks none and is put there. */
std::optional<BoardOrder> parseBoard (std::string_view, std::string& why, std::vector<Stranger>* strangers = nullptr);
/** Is it a parameter of one of them? */
bool ofStranger (std::string_view id, const std::vector<Stranger>&);

/** No pedal twice, at most 12, and the amp somewhere among them. */
bool isValid (const BoardOrder&) noexcept;
/** The same board with nothing in the places it does not use, so that == compares what stands on it. */
BoardOrder tidy (const BoardOrder&) noexcept;
bool stands (const BoardOrder&, PedalId) noexcept;
/** The board without that pedal. */
BoardOrder without (const BoardOrder&, PedalId) noexcept;

} // namespace poljin
