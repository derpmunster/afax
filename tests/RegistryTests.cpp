#include "effects/EffectRegistry.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

using namespace afax;

TEST_CASE ("Registry lists all 24 effects in EffectId order", "[registry]")
{
    const auto& all = getAllEffects();
    REQUIRE (all.size() == 24);
    for (size_t i = 0; i < all.size(); ++i)
        CHECK (static_cast<size_t> (all[i].id) == i);
}

TEST_CASE ("Effect keys are unique, lowercase ASCII", "[registry]")
{
    std::set<std::string> seen;
    for (const auto& info : getAllEffects())
    {
        const std::string key (info.key);
        CHECK (seen.insert (key).second);
        for (char c : key)
            CHECK (((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')));
    }
}

TEST_CASE ("Parameter-ID contract is frozen", "[registry][contract]")
{
    // Changing this list breaks saved projects. Append only.
    const char* expected[] = { "iikuu", "moltibandi", "masteri", "presoori", "diilei", "riiverbi", "flainsari",
                               "feisseri", "dissari", "bittikrassari", "nakkimuki", "limitteri", "diiassari", "chorus", "loyly",
                               "suodatin", "peikko", "takakontti", "viritys", "tuiske", "portsari", "hanuri", "majakka", "hella" };
    const auto& all = getAllEffects();
    REQUIRE (all.size() == std::size (expected));
    for (size_t i = 0; i < all.size(); ++i)
        CHECK (std::string (all[i].key) == expected[i]);
}

TEST_CASE ("Every effect has its own theme, and no theme is a hockey club", "[registry][brand]")
{
    std::set<std::string> themes;
    for (const auto& info : getAllEffects())
    {
        const std::string theme (info.theme);
        CHECK_FALSE (theme.empty());
        CHECK (themes.insert (theme).second);
        for (const char* club : { "Tappara", "Ilves", "HIFK", "Jokerit", "Leijonat", "TPS", "Lukko", "Pelicans", "KalPa", "SaiPa" })
            CHECK (theme.find (club) == std::string::npos);
    }
}

TEST_CASE ("Every faceplate colour is opaque", "[registry][theme]")
{
    for (const auto& info : getAllEffects())
    {
        const auto& p = info.palette;
        for (auto c : { p.plate, p.header, p.headerInk, p.ink, p.signal, p.second, p.third, p.knob })
            CHECK ((c >> 24) == 0xff);
    }
}

TEST_CASE ("Full display name lists the English type in parentheses", "[registry]")
{
    CHECK (getFullDisplayName (EffectId::iikuu) == "Iikuu (Parametric EQ)");
    CHECK (getFullDisplayName (EffectId::limitteri) == "Kuri-Kalle (Hard Limiter)");
    for (const auto& info : getAllEffects())
    {
        const auto full = getFullDisplayName (info.id);
        CHECK (full.back() == ')');
        CHECK (full.find (" (") != std::string::npos);
    }
}
