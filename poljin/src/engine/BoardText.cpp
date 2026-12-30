// After Takatalvi's core/src/BoardText.cpp at 38f3e2b.
#include "BoardText.h"
#include <tkt/TextUtil.h>
#include <algorithm>
#include <utility>

namespace poljin {

static std::string nameOf (PedalId p) { return std::string (pedalInfo (p.type).id) + "." + std::to_string (p.copy); }

std::string boardText (const BoardOrder& b)
{
    if (b.count == 0) return {};
    std::string s;
    for (int i = 0; i <= b.count; ++i)
    {
        if (i == b.beforeAmp) s += s.empty() ? "|" : " |";
        if (i < b.count) s += (s.empty() ? "" : " ") + nameOf (b.pedals[static_cast<std::size_t> (i)]);
    }
    return s;
}

std::optional<BoardOrder> parseBoard (std::string_view text, std::string& why)
{
    BoardOrder b;
    bool amp = false;
    std::string spaced;
    for (const char c : text) spaced += c == '|' ? std::string (" | ") : std::string (1, c);
    const auto words = tkt::text::words (spaced);
    for (const auto word : words)
    {
        const std::string w (word);
        if (w == "|")
        {
            if (amp) { why = "the bar, which is the amp, stands there twice"; return {}; }
            amp = true;
            b.beforeAmp = b.count;
            continue;
        }
        const auto dot = word.find ('.');
        const PedalInfo* found = nullptr;
        for (const auto& info : pedalTable())
            if (info.id == word.substr (0, dot)) found = &info;
        const auto copy = dot == std::string_view::npos ? std::nullopt : tkt::text::integer (word.substr (dot + 1));
        if (found == nullptr) { why = "there is no pedal called '" + w + "'"; return {}; }
        if (! copy || *copy < 1 || *copy > kPedalCopies) { why = "'" + w + "' needs a copy, " + std::string (found->id) + ".1 or " + std::string (found->id) + ".2"; return {}; }
        const PedalId id { found->type, *copy };
        if (stands (b, id)) { why = "'" + w + "' stands there twice"; return {}; }
        if (b.count == kMaxOnBoard) { why = "a board holds " + std::to_string (kMaxOnBoard) + " pedals at most"; return {}; }
        b.pedals[static_cast<std::size_t> (b.count++)] = id;
    }
    if (! amp && ! words.empty()) { why = "there is no bar '|' to say where the amp stands"; return {}; }
    return b;
}

bool isValid (const BoardOrder& b) noexcept
{
    if (b.count < 0 || b.count > kMaxOnBoard || b.beforeAmp < 0 || b.beforeAmp > b.count) return false;
    std::array<bool, kNumPedals> seen {};
    for (int i = 0; i < b.count; ++i)
    {
        const auto p = b.pedals[static_cast<std::size_t> (i)];
        if (static_cast<int> (p.type) < 0 || p.type >= PedalType::Count || p.copy < 1 || p.copy > kPedalCopies) return false;
        if (std::exchange (seen[static_cast<std::size_t> (p.index())], true)) return false;
    }
    return true;
}

BoardOrder tidy (const BoardOrder& b) noexcept
{
    auto out = b;
    for (int i = std::max (0, b.count); i < kMaxOnBoard; ++i) out.pedals[static_cast<std::size_t> (i)] = {};
    return out;
}

bool stands (const BoardOrder& b, PedalId p) noexcept
{
    for (int i = 0; i < b.count; ++i)
        if (b.pedals[static_cast<std::size_t> (i)] == p) return true;
    return false;
}

BoardOrder without (const BoardOrder& b, PedalId p) noexcept
{
    BoardOrder out;
    for (int i = 0; i < b.count; ++i)
    {
        const auto at = b.pedals[static_cast<std::size_t> (i)];
        if (at == p) continue;
        out.pedals[static_cast<std::size_t> (out.count++)] = at;
        if (i < b.beforeAmp) ++out.beforeAmp;
    }
    return out;
}

} // namespace poljin
