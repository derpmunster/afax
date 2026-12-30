// Copied from github.com/derpmunster/takatalvi, core/src/TextUtil.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include <tkt/TextUtil.h>
#include <locale>
#include <sstream>

namespace tkt::text {

static bool isSpace (char c) noexcept { return c == ' ' || c == '\t' || c == '\r'; }
static bool isDigit (char c) noexcept { return c >= '0' && c <= '9'; }

std::string_view trim (std::string_view s) noexcept
{
    while (! s.empty() && isSpace (s.front())) s.remove_prefix (1);
    while (! s.empty() && isSpace (s.back())) s.remove_suffix (1);
    return s;
}

std::string_view withoutComment (std::string_view s) noexcept
{
    for (std::size_t i = 0; i < s.size(); ++i)
        if (s[i] == '#' && (i == 0 || isSpace (s[i - 1])))
            return s.substr (0, i);
    return s;
}

std::vector<std::string_view> words (std::string_view s)
{
    std::vector<std::string_view> out;
    for (std::size_t i = 0; i < s.size();)
    {
        while (i < s.size() && isSpace (s[i])) ++i;
        const auto start = i;
        while (i < s.size() && ! isSpace (s[i])) ++i;
        if (i > start) out.push_back (s.substr (start, i - start));
    }
    return out;
}

std::vector<std::string_view> lines (std::string_view s)
{
    std::vector<std::string_view> out;
    while (! s.empty())
    {
        const auto end = s.find ('\n');
        out.push_back (s.substr (0, end));
        s = end == std::string_view::npos ? std::string_view {} : s.substr (end + 1);
    }
    return out;
}

std::optional<double> number (std::string_view s) noexcept
{
    bool negative = false;
    if (! s.empty() && (s.front() == '-' || s.front() == '+'))
    {
        negative = s.front() == '-';
        s.remove_prefix (1);
    }

    double digits = 0, scale = 1;
    int count = 0;
    bool point = false;
    for (const char c : s)
    {
        if (c == '.' && ! point) { point = true; continue; }
        if (! isDigit (c) || ++count > 15) return {};
        digits = digits * 10 + (c - '0');
        if (point) scale *= 10;
    }
    if (count == 0) return {};
    return (negative ? -digits : digits) / scale;
}

std::optional<int> integer (std::string_view s) noexcept
{
    if (s.empty() || s.size() > 9) return {};
    int v = 0;
    for (const char c : s)
    {
        if (! isDigit (c)) return {};
        v = v * 10 + (c - '0');
    }
    return v;
}

std::optional<int> note (std::string_view s) noexcept
{
    constexpr int steps[] = { 9, 11, 0, 2, 4, 5, 7 }; // A to G
    if (s.size() < 2 || s[0] < 'A' || s[0] > 'G') return {};
    int n = steps[s[0] - 'A'];
    s.remove_prefix (1);
    if (s[0] == '#') { ++n; s.remove_prefix (1); }
    else if (s[0] == 'b') { --n; s.remove_prefix (1); }
    const auto octave = integer (s);
    if (! octave || *octave > 8) return {};
    return n + 12 * (*octave + 1);
}

std::string plain (float v)
{
    std::string s;
    for (int places = 0; places <= 12; ++places)
    {
        std::ostringstream out;
        out.imbue (std::locale::classic()); // with a point, whatever the computer's language
        out.setf (std::ios::fixed);
        out.precision (places);
        out << v;
        s = out.str();
        if (static_cast<float> (number (s).value_or (1e9)) == v) break;
    }
    return s == "-0" ? "0" : s;
}

} // namespace tkt::text
