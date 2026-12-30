// Copied from github.com/derpmunster/takatalvi, core/include/tkt/TextUtil.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tkt::text {

std::string_view trim (std::string_view) noexcept;
/** Cuts a comment off. '#' starts one only at the start of a line or after a space, because note
    names such as C#1 contain it. */
std::string_view withoutComment (std::string_view) noexcept;
std::vector<std::string_view> words (std::string_view);
std::vector<std::string_view> lines (std::string_view);

/** Plain decimals such as -0.75. Does not depend on the computer's language settings, as strtod
    does, and works on macOS 11, where std::from_chars for double does not exist. */
std::optional<double> number (std::string_view) noexcept;
std::optional<int> integer (std::string_view) noexcept;
/** The other way round: the shortest text that number() reads back as the same float, such as 0.4, -24 or 0. */
std::string plain (float);
/** C4 is 60. Accepts sharps and flats: C#1, Bb0. */
std::optional<int> note (std::string_view) noexcept;

} // namespace tkt::text
