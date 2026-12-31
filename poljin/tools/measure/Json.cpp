#include "Json.h"
#include <cmath>
#include <cstdio>

namespace tkt {

static std::string quote (std::string_view s)
{
    std::string out = "\"";
    for (const char c : s)
    {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (static_cast<unsigned char> (c) < 0x20)
        {
            char buffer[8];
            std::snprintf (buffer, sizeof buffer, "\\u%04x", static_cast<unsigned> (c));
            out += buffer;
        }
        else out += c;
    }
    return out + "\"";
}

void Json::item (std::string_view key)
{
    if (! closers_.empty())
    {
        out_ += fresh_ ? "\n" : ",\n";
        out_.append (closers_.size() * 2, ' ');
    }
    fresh_ = false;
    if (! key.empty()) out_ += quote (key) + ": ";
}

Json& Json::open (std::string_view key, char bracket)
{
    item (key);
    out_ += bracket;
    closers_ += bracket == '{' ? '}' : ']';
    fresh_ = true;
    return *this;
}

Json& Json::end()
{
    const char close = closers_.back();
    closers_.pop_back();
    if (! fresh_)
    {
        out_ += '\n';
        out_.append (closers_.size() * 2, ' ');
    }
    out_ += close;
    fresh_ = false;
    if (closers_.empty()) out_ += '\n';
    return *this;
}

Json& Json::value (std::string_view key, double v, int decimals)
{
    item (key);
    if (! std::isfinite (v)) { out_ += "null"; return *this; }
    char buffer[64];
    std::snprintf (buffer, sizeof buffer, "%.*f", decimals, v);
    out_ += buffer;
    return *this;
}

Json& Json::value (std::string_view key, std::optional<double> v, int decimals)
{
    return value (key, v.value_or (std::nan ("")), decimals);
}

Json& Json::value (std::string_view key, std::string_view v) { item (key); out_ += quote (v); return *this; }
Json& Json::integer (std::string_view key, long long v) { item (key); out_ += std::to_string (v); return *this; }

} // namespace tkt
