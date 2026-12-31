#include "BoardFile.h"
#include "PedalParams.h"
#include "../drive/Amps.h"
#include "../ownamp/OwnAmp.h"
#include <tkt/TextUtil.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace poljin {

using tkt::text::trim;

static constexpr std::string_view kFirstLine = "poljin board ";
static constexpr int kVersion = 1;

const std::vector<std::string_view>& boardCategories()
{
    static const std::vector<std::string_view> all { "Clean", "Blues", "Country", "Funk", "Indie", "Classic Rock", "Hard Rock", "Metal", "Doom",
                                                     "Shoegaze", "Ambient", "Post-Rock", "Surf", "Lo-Fi", "Pop", "Bass" };
    return all;
}

bool keptByBoards (std::string_view id) noexcept
{
    return id == paramInfo (ParamId::Input).id || id == paramInfo (ParamId::Tuner).id || id == paramInfo (ParamId::Bypass).id;
}

std::string oneLine (std::string_view s)
{
    std::string out;
    for (const char c : s) out += static_cast<unsigned char> (c) < 32 || c == 127 ? ' ' : c;
    return std::string (trim (out));
}

std::string boardFileName (std::string_view name)
{
    // What can be read of it, and a number of the whole name (FNV-1a), which keeps "A/B" and "a:b" apart.
    std::uint64_t hash = 14695981039346656037ull;
    std::string safe;
    for (const char c : name)
    {
        hash = (hash ^ static_cast<unsigned char> (c)) * 1099511628211ull;
        const bool good = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (safe.size() >= 40) continue;
        if (good) safe += c;
        else if (! safe.empty() && safe.back() != ' ') safe += ' ';
    }
    while (! safe.empty() && safe.back() == ' ') safe.pop_back();
    char number[24];
    std::snprintf (number, sizeof number, "%016llx", static_cast<unsigned long long> (hash));
    return (safe.empty() ? "board" : safe) + "-" + number + std::string (kBoardFileEnd);
}

//==============================================================================
namespace {

/** What a line may set, whatever table it is from. */
struct Settable { float min = 0, max = 1, def = 0; bool whole = false; std::string_view word; PedalId pedal; bool ofPedal = false, menu = false; };

std::optional<Settable> settable (std::string_view id)
{
    Settable s;
    if (const int k = findPedalParam (id); k >= 0)
    {
        const auto& p = pedalParams()[static_cast<std::size_t> (k)];
        s.def = p.def;
        s.pedal = p.pedal;
        s.ofPedal = true;
        s.whole = p.kind != PedalParam::Kind::Knob;
        if (s.menu = p.kind == PedalParam::Kind::Menu; s.menu) s.max = static_cast<float> (pedalInfo (p.pedal.type).menus[static_cast<std::size_t> (p.slot - kMaxKnobs)].count - 1);
        return s;
    }
    for (const auto& p : paramTable())
        if (p.id == id)
        {
            s = { p.min, p.max, p.def, p.kind == ParamInfo::Kind::Menu || p.kind == ParamInfo::Kind::Switch, {}, {}, false, false };
            if (s.menu = p.kind == ParamInfo::Kind::Menu; s.menu) s.max = static_cast<float> (menuCount (p.param) - 1);
            return s;
        }
    return {};
}

/** The name of a place in a menu, for whoever reads the file. */
std::string_view placeName (std::string_view id, int place)
{
    if (const int k = findPedalParam (id); k >= 0)
    {
        const auto& p = pedalParams()[static_cast<std::size_t> (k)];
        return p.kind == PedalParam::Kind::Menu ? pedalInfo (p.pedal.type).menus[static_cast<std::size_t> (p.slot - kMaxKnobs)].places[static_cast<std::size_t> (place)] : std::string_view {};
    }
    for (const auto& p : paramTable())
        if (p.id == id && p.kind == ParamInfo::Kind::Menu) return menuName (p.param, place);
    return {};
}

bool isQuick (std::string_view id) { return id.starts_with ("quick_"); }

/** In the order of the tables, so that two boards that are the same are ==. */
std::size_t placeOf (std::string_view id)
{
    if (const int k = findPedalParam (id); k >= 0) return static_cast<std::size_t> (kNumParams + k);
    for (const auto& p : paramTable()) if (p.id == id) return static_cast<std::size_t> (p.param);
    return 0;
}

} // namespace

std::string boardFileText (const BoardFile& b, bool whole)
{
    std::string tags;
    for (const auto& t : b.tags) tags += (tags.empty() ? "" : ", ") + t;
    std::string s = std::string (kFirstLine) + std::to_string (kVersion) + "\nname = " + b.name + "\ncategory = " + b.category + "\ntags = " + tags
                  + "\nfor = " + b.use + "\nboard = " + boardText (b.order, b.strangers) + "\n";
    if (b.quick) s += "quick = " + quickText (*b.quick) + "\n";
    else if (whole) s += "usual = " + quickText (usualQuick (b.order)) + "\n";
    if (b.ownAmp) s += "own amp = " + *b.ownAmp + "\n";
    if (b.ownCabinet) s += "own cabinet = " + *b.ownCabinet + "\n";

    const auto line = [&] (const std::string& id, float value)
    {
        if (b.ownAmp && id == paramInfo (ParamId::AmpModel).id) return; // "own amp" says it
        s += id + " = " + tkt::text::plain (value);
        if (const auto place = placeName (id, static_cast<int> (value)); ! place.empty()) s += "   # " + std::string (place);
        s += "\n";
    };
    if (whole || ! b.values.empty()) s += "\n";
    if (! whole) { for (const auto& [id, value] : b.values) line (id, value); return s; }

    const auto valueOf = [&] (std::string_view id, float def)
    {
        const auto at = std::find_if (b.values.begin(), b.values.end(), [&] (const auto& v) { return v.first == id; });
        return at != b.values.end() ? at->second : def;
    };
    for (const auto& p : paramTable())
        if (! keptByBoards (p.id))
            if (const float v = valueOf (p.id, p.def); ! isQuick (p.id) || v != p.def) line (std::string (p.id), v); // a quick knob's rest is no default that can change
    for (const auto& p : pedalParams()) if (stands (b.order, p.pedal)) line (p.id, valueOf (p.id, p.def));
    for (const auto& [id, value] : b.strangeLines)
        if (const int k = findPedalParam (id); k < 0 || ! stands (b.order, pedalParams()[static_cast<std::size_t> (k)].pedal)) s += id + " = " + value + "\n";
    return s;
}

std::optional<BoardFile> parseBoardFile (std::string_view text, std::string& why, bool ofProject)
{
    if (text.starts_with ("\xEF\xBB\xBF")) text.remove_prefix (3); // Notepad's
    if (text.size() > 65536) { why = "the text is too long"; return {}; } // the longest that Poljin writes has 15000
    const auto lines = tkt::text::lines (text);
    std::size_t at = 0;
    const auto fail = [&] (const std::string& what) -> std::optional<BoardFile> { why = "line " + std::to_string (at + 1) + ": " + what; return {}; };

    const auto first = lines.empty() ? std::string_view {} : trim (lines[0]);
    const auto version = first.starts_with (kFirstLine) ? tkt::text::integer (first.substr (kFirstLine.size())) : std::nullopt;
    if (! version) return fail ("this isn't a board of Poljin's, which begins with 'poljin board 1'");
    if (*version != kVersion) return fail ("this board was made with a newer Poljin");

    BoardFile b;
    std::vector<std::string_view> seen;
    std::optional<std::string_view> usual;
    std::vector<std::pair<std::size_t, std::string_view>> pedalLines; // where they are, until the board is known
    for (at = 1; at < lines.size(); ++at)
    {
        const auto line = trim (lines[at]);
        if (line.empty() || line.front() == '#') continue;
        const auto eq = line.find ('=');
        if (eq == std::string_view::npos) return fail ("'" + std::string (line) + "' has no '='");
        const auto key = trim (line.substr (0, eq)), all = trim (line.substr (eq + 1));
        if (std::find (seen.begin(), seen.end(), key) != seen.end() && ofProject) continue;
        if (std::find (seen.begin(), seen.end(), key) != seen.end()) return fail ("'" + std::string (key) + "' stands there twice");
        seen.push_back (key);

        // Words of people may have a # in them.
        if (key == "name") { b.name = oneLine (all); continue; }
        if (key == "category") { b.category = oneLine (all); continue; }
        if (key == "for") { b.use = oneLine (all); continue; }
        if (key == "own amp") { b.ownAmp = oneLine (all); continue; }
        if (key == "own cabinet") { b.ownCabinet = oneLine (all); continue; }
        if (key == "tags")
        {
            for (auto rest = all; ! rest.empty();)
            {
                const auto comma = rest.find (',');
                const auto tag = oneLine (rest.substr (0, comma));
                if (tag.empty()) return fail ("an empty tag");
                b.tags.push_back (tag);
                rest = comma == std::string_view::npos ? std::string_view {} : rest.substr (comma + 1);
            }
            continue;
        }
        const auto value = trim (tkt::text::withoutComment (all));
        std::string wrong;
        if (key == "board")
        {
            const auto order = parseBoard (value, wrong, ofProject ? &b.strangers : nullptr);
            if (! order) return fail (wrong);
            b.order = tidy (*order);
            continue;
        }
        if (key == "quick")
        {
            b.quick = ofProject ? parseProjectQuick (value, wrong) : parseQuick (value, wrong);
            if (! b.quick && ! ofProject) return fail (wrong);
            continue;
        }
        if (key == "usual") { usual = value; continue; }

        auto info = settable (key);
        if (ofProject)
        {
            if (info && keptByBoards (key)) continue;
            if (! info) { b.strangeLines.emplace_back (key, value); continue; }
            const auto number = tkt::text::number (value);
            if (! number) continue; // its default
            if (info->ofPedal) pedalLines.emplace_back (at, key);
            // For a place that isn't built, the engine takes the last one. It is kept, since a newer Poljin may have it.
            const float most = info->menu ? static_cast<float> (kMenuPlaces - 1) : info->max;
            const auto v = std::clamp (info->whole ? std::round (static_cast<float> (*number)) : static_cast<float> (*number), info->min, most);
            if (v != info->def) b.values.emplace_back (std::string (key), v);
            continue;
        }
        if (info && key == "amp_model") info->max = static_cast<float> (kNumAmps - 1); // a file can't bring the capture along
        if (! info) return fail ("there is no parameter called '" + std::string (key) + "'");
        if (keptByBoards (key)) return fail ("'" + std::string (key) + "' belongs to the player, and no board sets it");
        if (isQuick (key)) return fail ("'" + std::string (key) + "' rests in the middle when a board is loaded");
        const auto number = tkt::text::number (value);
        if (! number) return fail ("'" + std::string (value) + "' is no number for '" + std::string (key) + "'");
        const auto v = static_cast<float> (*number);
        if (v < info->min || v > info->max || (info->whole && v != static_cast<float> (static_cast<int> (v))))
            return fail ("'" + std::string (key) + "' goes from " + tkt::text::plain (info->min) + " to " + tkt::text::plain (info->max) + (info->whole ? " in whole numbers" : "") + ", not " + std::string (value));
        if (info->ofPedal) pedalLines.emplace_back (at, key);
        if (v != info->def) b.values.emplace_back (std::string (key), v);
    }
    const auto has = [&] (std::string_view key) { return std::find (seen.begin(), seen.end(), key) != seen.end(); };
    for (const auto* key : { "name", "category", "board" })
        if (! has (key)) return fail (std::string ("there is no line '") + key + " = '");
    if (! ofProject && b.name.empty()) return fail ("the board has no name");
    if (! ofProject && b.category.empty()) return fail ("the board has no category");
    if (usual && ! b.quick)
    {
        // Where the usual map has become another one since, what it was counts as the board's own.
        std::string wrong;
        if (const auto was = ofProject ? parseProjectQuick (*usual, wrong) : parseQuick (*usual, wrong); was && *was != usualQuick (b.order)) b.quick = was;
        else if (! was && ! ofProject) return fail (wrong);
    }
    if (b.ownAmp)
    {
        std::erase_if (b.values, [] (const auto& v) { return v.first == paramInfo (ParamId::AmpModel).id; });
        b.values.emplace_back (std::string (paramInfo (ParamId::AmpModel).id), static_cast<float> (kOwnAmpPlace));
    }
    if (ofProject) // of a pedal that isn't there
        for (const auto& line : pedalLines)
            if (! stands (b.order, settable (line.second)->pedal)) std::erase_if (b.values, [&] (const auto& v) { return v.first == line.second; });
    for (const auto& [line, id] : pedalLines)
        if (! ofProject && ! stands (b.order, settable (id)->pedal)) { at = line; return fail ("'" + std::string (id) + "' is of a pedal that doesn't stand on the board"); }
    std::sort (b.values.begin(), b.values.end(), [] (const auto& x, const auto& y) { return placeOf (x.first) < placeOf (y.first); });
    return b;
}

} // namespace poljin
