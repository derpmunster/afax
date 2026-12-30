#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace tkt {

/** Writes indented JSON. A missing optional or a number that is not finite becomes null. */
class Json
{
public:
    Json& object (std::string_view key = {}) { return open (key, '{'); }
    Json& array (std::string_view key = {}) { return open (key, '['); }
    Json& end();
    Json& value (std::string_view key, double v, int decimals = 3);
    Json& value (std::string_view key, std::optional<double> v, int decimals = 3);
    Json& value (std::string_view key, std::string_view v);
    Json& value (std::string_view key, const char* v) { return value (key, std::string_view (v)); }
    Json& integer (std::string_view key, long long v);
    const std::string& text() const { return out_; }

private:
    Json& open (std::string_view key, char bracket);
    void item (std::string_view key);
    std::string out_;
    std::string closers_;   ///< one bracket per open level
    bool fresh_ = true;     ///< nothing written since the last opening bracket
};

} // namespace tkt
