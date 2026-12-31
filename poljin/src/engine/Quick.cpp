#include "Quick.h"
#include "BoardText.h"
#include "PedalParams.h"
#include <tkt/TextUtil.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace poljin {

namespace {

enum Knob { Drive, Body, Bite, Motion, Space };
constexpr std::array<std::string_view, static_cast<std::size_t> (kNumQuick)> kNames { "drive", "body", "bite", "motion", "space" };

/** What a pedal gives to a quick knob. The same in all of its modes, since its knobs mean the same in all of them. From the
    defaults, both ends of a quick knob stay in the range that a player would choose by hand. */
struct Gives { PedalType pedal; Knob quick; std::string_view knob; float amount; };
constexpr Gives kGives[] {
    // The first one of a pedal is what is taken when there isn't room for all.
    { PedalType::Pakkanen,  Drive,  "drive",   0.3f },
    { PedalType::Ahjo,      Drive,  "gain",    0.25f },
    { PedalType::Halla,     Drive,  "fuzz",    0.25f },
    { PedalType::Pakkanen,  Body,   "tight",  -0.3f }, // it cuts the lows
    { PedalType::Ahjo,      Body,   "low",     0.2f },
    { PedalType::Halla,     Body,   "body",    0.25f },
    { PedalType::Isku,      Body,   "body",    0.2f },
    { PedalType::Napa,      Body,   "low",     0.15f },
    { PedalType::Pakkanen,  Bite,   "tone",    0.2f },
    { PedalType::Ahjo,      Bite,   "high",    0.125f },
    { PedalType::Halla,     Bite,   "tone",    0.125f },
    { PedalType::Napa,      Bite,   "bite",    0.15f },
    { PedalType::Tuisku,    Motion, "depth",   0.4f }, // of 0.8: from a gentle one to all the way down
    { PedalType::Revontuli, Motion, "blend",   0.3f },
    { PedalType::Revontuli, Motion, "depth",   0.25f },
    { PedalType::Avanto,    Motion, "blend",   0.5f }, // of 1: half of the filter at the start
    { PedalType::Avanto,    Motion, "amount",  0.3f },
    { PedalType::Kaiku,     Space,  "blend",   0.25f },
    { PedalType::Kaiku,     Space,  "repeats", 0.15f }, // more, and it would soon never end
    { PedalType::Usva,      Space,  "blend",   0.25f },
    { PedalType::Usva,      Space,  "decay",   0.2f },
    { PedalType::Kaamos,    Space,  "blend",   0.3f },
    { PedalType::Jarvenjaa, Space,  "blend",   0.25f },
    { PedalType::Jarvenjaa, Space,  "repeats", 0.15f },
};

/** Of the amp's Master, against what Drive and Bite make louder. */
constexpr float kLessDrive = -0.05f, kLessDirty = -0.015f, kLessBite = -0.045f;

std::string quoted (std::string_view s) { return "'" + std::string (s) + "'"; }

} // namespace

QuickMap usualQuick (const BoardOrder& board)
{
    QuickMap map;
    const auto add = [&map] (Knob q, std::string id, float amount)
    {
        if (auto& to = map[static_cast<std::size_t> (q)]; to.size() < kMostTargets) to.push_back ({ std::move (id), amount });
    };
    // A drive pedal has a tone of its own, and what it makes brighter comes out louder too. With all the knobs that a board
    // without one turns for Bite, metal boards moved by up to 18 LU from end to end. So then the amp does less, the equalizer nothing, and the
    // Master goes a little the other way, by 1 or 2 dB on every amp.
    const auto isDrive = [] (PedalId p) { return p.type == PedalType::Pakkanen || p.type == PedalType::Ahjo || p.type == PedalType::Halla; };
    const bool dirty = std::any_of (board.pedals.begin(), board.pedals.begin() + board.count, isDrive);
    // The amp hears everything, so it always has a place.
    add (Drive, "amp_gain", dirty ? 0.15f : 0.25f);
    add (Drive, "amp_master", dirty ? kLessDirty : kLessDrive);
    add (Body, "amp_bass", 0.25f);
    if (! dirty) add (Bite, "amp_treble", 0.175f);
    add (Bite, "amp_presence", dirty ? 0.125f : 0.175f);
    if (dirty) add (Bite, "amp_master", kLessBite);
    for (const bool first : { true, false })
        for (int i = 0; i < board.count; ++i)
        {
            const auto pedal = board.pedals[static_cast<std::size_t> (i)];
            std::array<bool, static_cast<std::size_t> (kNumQuick)> seen {};
            for (const auto& g : kGives)
                if (g.pedal == pedal.type && ! (dirty && g.pedal == PedalType::Napa && g.quick == Bite) && std::exchange (seen[static_cast<std::size_t> (g.quick)], true) != first)
                    add (g.quick, "ped_" + std::string (pedalInfo (g.pedal).id) + "_" + std::to_string (pedal.copy) + "_" + std::string (g.knob), g.amount);
        }
    return map;
}

//==============================================================================
bool canBeQuick (std::string_view id, std::string& why)
{
    if (const int k = findPedalParam (id); k >= 0)
    {
        const auto& p = pedalParams()[static_cast<std::size_t> (k)];
        if (p.kind == PedalParam::Kind::On) { why = quoted (id) + " is a switch"; return false; }
        if (p.kind == PedalParam::Kind::Menu) { why = quoted (id) + " is a menu"; return false; }
        if (pedalInfo (p.pedal.type).knobs[static_cast<std::size_t> (p.slot)].id == "level") { why = quoted (id) + " is a level knob, which no quick knob moves"; return false; }
        return true;
    }
    for (const auto& p : paramTable())
        if (p.id == id)
        {
            if (p.kind == ParamInfo::Kind::Switch) { why = quoted (id) + " is a switch"; return false; }
            if (p.kind == ParamInfo::Kind::Menu) { why = quoted (id) + " is a menu"; return false; }
            if (p.kind == ParamInfo::Kind::Decibels) { why = quoted (id) + " is in dB and no knob from 0 to 1"; return false; }
            if (p.param >= ParamId::QuickDrive) { why = quoted (id) + " is a quick knob itself"; return false; }
            return true;
        }
    why = "there is no parameter called " + quoted (id);
    return false;
}

static bool isKnown (std::string_view id)
{
    return findPedalParam (id) >= 0 || std::any_of (paramTable().begin(), paramTable().end(), [&] (const auto& p) { return p.id == id; });
}
static bool looksLikeId (std::string_view id)
{
    return id.size() <= 64 && std::all_of (id.begin(), id.end(), [] (char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

bool hasUnknown (const QuickMap& map, const std::vector<Stranger>& strangers)
{
    return std::any_of (map.begin(), map.end(), [&] (const auto& all) { return std::any_of (all.begin(), all.end(), [&] (const QuickTarget& t) { return ! isKnown (t.id) && ! ofStranger (t.id, strangers); }); });
}

QuickMap onlyKnown (QuickMap map)
{
    for (auto& all : map) std::erase_if (all, [] (const QuickTarget& t) { return ! isKnown (t.id); });
    return map;
}

bool isValid (const QuickMap& map, std::string& why)
{
    for (std::size_t q = 0; q < map.size(); ++q)
    {
        const auto& all = map[q];
        if (all.size() > kMostTargets) { why = std::string (kNames[q]) + " moves more than " + std::to_string (kMostTargets) + " knobs"; return false; }
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            if (! canBeQuick (all[i].id, why)) return false;
            if (! (std::abs (all[i].amount) <= 1)) { why = "the amount of " + quoted (all[i].id) + " isn't from -1 to 1"; return false; }
            for (std::size_t k = 0; k < i; ++k)
                if (all[k].id == all[i].id) { why = std::string (kNames[q]) + " moves " + quoted (all[i].id) + " twice"; return false; }
        }
    }
    return true;
}

std::string quickText (const QuickMap& map)
{
    std::string s;
    for (std::size_t q = 0; q < map.size(); ++q)
        for (std::size_t i = 0; i < map[q].size(); ++i)
        {
            const auto& t = map[q][i];
            s += i > 0 ? ", " : (s.empty() ? "" : "; ") + std::string (kNames[q]) + ": ";
            const auto amount = tkt::text::plain (t.amount);
            s += t.id + (amount.front() == '-' ? " " : " +") + amount;
        }
    return s;
}

/** Without what stands before the next `mark`, which `rest` keeps the end of. */
static std::string_view upTo (std::string_view& rest, char mark)
{
    const auto at = rest.find (mark);
    const auto part = rest.substr (0, at);
    rest = at == std::string_view::npos ? std::string_view {} : rest.substr (at + 1);
    return tkt::text::trim (part);
}

static constexpr std::size_t kLongestText = 8192;

static std::optional<QuickMap> parse (std::string_view text, std::string& why, bool ofProject)
{
    const auto whole = text;
    if (text.size() > kLongestText) { why = "the text is too long"; return {}; }
    QuickMap map;
    std::array<bool, static_cast<std::size_t> (kNumQuick)> seen {};
    while (! tkt::text::trim (text).empty())
    {
        auto part = upTo (text, ';');
        if (part.find (':') == std::string_view::npos) { why = "'" + std::string (part) + "' doesn't begin with a quick knob and a colon, as in 'space: ped_usva_1_blend +0.5'"; return {}; }
        const auto name = upTo (part, ':');
        const auto q = static_cast<std::size_t> (std::find (kNames.begin(), kNames.end(), name) - kNames.begin());
        if (q == kNames.size() && ofProject) continue;
        if (q == kNames.size()) { why = "there is no quick knob called " + quoted (name) + "; they are drive, body, bite, motion and space"; return {}; }
        if (std::exchange (seen[q], true)) { why = std::string (name) + " stands there twice"; return {}; }
        do
        {
            const auto target = upTo (part, ',');
            const auto words = tkt::text::words (target);
            const auto amount = words.size() == 2 ? tkt::text::number (words[1]) : std::nullopt;
            if (! amount) { why = quoted (target) + " isn't a parameter and an amount, as in 'ped_usva_1_blend +0.5'"; return {}; }
            map[q].push_back ({ std::string (words[0]), static_cast<float> (*amount) });
        }
        while (! part.empty());
    }
    if (! ofProject) return isValid (map, why) ? std::optional (map) : std::nullopt;
    for (auto& all : map) // what is known keeps to the rules, and there is no end of what isn't
    {
        std::vector<QuickTarget> good;
        std::size_t known = 0;
        for (const auto& t : all)
        {
            if (! (std::abs (t.amount) <= 1) || good.size() >= 64 || std::any_of (good.begin(), good.end(), [&] (const auto& g) { return g.id == t.id; })) continue;
            if (isKnown (t.id) ? canBeQuick (t.id, why) && ++known <= kMostTargets : looksLikeId (t.id)) good.push_back (t);
        }
        all = std::move (good);
    }
    if (map == QuickMap {} && ! tkt::text::trim (whole).empty()) { why = "nothing in it can be moved"; return {}; }
    return map;
}

std::optional<QuickMap> parseQuick (std::string_view text, std::string& why) { return parse (text, why, false); }
std::optional<QuickMap> parseProjectQuick (std::string_view text, std::string& why) { return parse (text, why, true); }

//==============================================================================
QuickPlan quickPlan (const QuickMap& map, const BoardOrder& board)
{
    QuickPlan plan;
    for (auto& pedal : plan.ofPedal) pedal.fill (-1);
    plan.ofParam.fill (-1);
    const auto place = [&plan] (std::int8_t& at, const QuickPlan::Target& t) -> QuickPlan::Target&
    {
        if (at < 0) { at = static_cast<std::int8_t> (plan.targets.size()); plan.targets.push_back (t); }
        return plan.targets[static_cast<std::size_t> (at)];
    };
    static_assert (kNumQuick * kMostTargets < 127);
    for (std::size_t q = 0; q < map.size(); ++q)
        for (const auto& t : map[q])
        {
            if (const int k = findPedalParam (t.id); k >= 0)
            {
                const auto& p = pedalParams()[static_cast<std::size_t> (k)];
                if (! stands (board, p.pedal) || p.kind != PedalParam::Kind::Knob) continue;
                const auto pedal = static_cast<std::size_t> (p.pedal.index());
                place (plan.ofPedal[pedal][static_cast<std::size_t> (p.slot)], { p.pedal.index(), p.slot, ParamId::Count, {} }).amounts[q] += t.amount;
            }
            else
                for (const auto& p : paramTable())
                    if (p.id == t.id) place (plan.ofParam[static_cast<std::size_t> (p.param)], { -1, 0, p.param, {} }).amounts[q] += t.amount;
        }
    return plan;
}

} // namespace poljin
