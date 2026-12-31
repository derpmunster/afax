// After Takatalvi's core/src/BoardText.cpp at 38f3e2b.
#include "BoardText.h"
#include <tkt/TextUtil.h>
#include <algorithm>
#include <utility>

namespace poljin {

static std::string nameOf (PedalId p) { return std::string (pedalInfo (p.type).id) + "." + std::to_string (p.copy); }

std::string boardText (const BoardOrder& b, const std::vector<Stranger>& strangers)
{
    if (b.count == 0 && strangers.empty()) return {};
    std::string s;
    const auto add = [&s] (const std::string& word) { s += (s.empty() ? "" : " ") + word; };
    for (const bool behind : { false, true })
    {
        const int from = behind ? b.beforeAmp : 0, count = behind ? b.count - b.beforeAmp : b.beforeAmp;
        if (behind) add ("|");
        for (int i = 0; i <= count; ++i)
        {
            for (const auto& p : strangers)
                if (p.behindAmp == behind && std::min (p.at, count) == i) add (p.word);
            if (i < count) add (nameOf (b.pedals[static_cast<std::size_t> (from + i)]));
        }
    }
    return s;
}

/** A pedal's name as Poljin writes one. */
static bool isPedalWord (std::string_view word)
{
    const auto dot = word.find ('.');
    if (dot == 0 || dot == std::string_view::npos || word.size() > 60) return false;
    const auto type = word.substr (0, dot);
    const auto copy = tkt::text::integer (word.substr (dot + 1));
    return copy && *copy >= 1 && *copy < 100 && std::all_of (type.begin(), type.end(), [] (char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

bool ofStranger (std::string_view id, const std::vector<Stranger>& strangers)
{
    return std::any_of (strangers.begin(), strangers.end(), [&] (const Stranger& p)
    {
        auto start = "ped_" + p.word + "_";
        std::replace (start.begin(), start.end(), '.', '_');
        return id.starts_with (start);
    });
}

std::optional<BoardOrder> parseBoard (std::string_view text, std::string& why, std::vector<Stranger>* strangers)
{
    BoardOrder b;
    if (text.size() > 4096) { why = "the text is too long"; return {}; }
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
        const int copy = dot == std::string_view::npos ? 0 : tkt::text::integer (word.substr (dot + 1)).value_or (0);
        const bool known = found != nullptr && copy >= 1 && copy <= kPedalCopies;
        if (strangers != nullptr && isPedalWord (word) && (! known || (b.count == kMaxOnBoard && ! stands (b, { found->type, copy }))))
        {
            if (std::any_of (strangers->begin(), strangers->end(), [&] (const Stranger& p) { return p.word == w; })) { why = "'" + w + "' stands there twice"; return {}; }
            strangers->push_back ({ w, amp, amp ? b.count - b.beforeAmp : b.count });
            continue;
        }
        if (found == nullptr) { why = "there is no pedal called '" + w + "'"; return {}; }
        if (copy < 1 || copy > kPedalCopies) { why = "'" + w + "' needs a copy, " + std::string (found->id) + ".1 or " + std::string (found->id) + ".2"; return {}; }
        const PedalId id { found->type, copy };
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
