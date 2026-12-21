#include "effects/EffectRegistry.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

using namespace afax;

TEST_CASE ("Registry lists all 16 effects in EffectId order", "[registry]")
{
    const auto& all = getAllEffects();
    REQUIRE (all.size() == 16);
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
                               "suodatin" };
    const auto& all = getAllEffects();
    for (size_t i = 0; i < all.size(); ++i)
        CHECK (std::string (all[i].key) == expected[i]);
}

TEST_CASE ("No effect is themed on Tappara or Ilves", "[registry][brand]")
{
    for (const auto& info : getAllEffects())
    {
        const std::string insp (info.inspiration);
        CHECK (insp.find ("Tappara") == std::string::npos);
        CHECK (insp.find ("Ilves") == std::string::npos);
    }
}

TEST_CASE ("Mastering suite is the Leijonat theme", "[registry][brand]")
{
    CHECK (std::string (getEffectInfo (EffectId::masteri).inspiration) == "Leijonat");
}

TEST_CASE ("Every palette is opaque and text contrasts with the background", "[registry][theme]")
{
    auto luminance = [] (std::uint32_t argb)
    {
        auto lin = [] (double c)
        {
            c /= 255.0;
            return c <= 0.03928 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * lin ((argb >> 16) & 0xff) + 0.7152 * lin ((argb >> 8) & 0xff) + 0.0722 * lin (argb & 0xff);
    };

    for (const auto& info : getAllEffects())
    {
        const auto& p = info.palette;
        for (auto c : { p.background, p.panel, p.primary, p.secondary, p.accent, p.text })
            CHECK ((c >> 24) == 0xff);

        const double l1 = luminance (p.text), l2 = luminance (p.background);
        const double contrast = (std::max (l1, l2) + 0.05) / (std::min (l1, l2) + 0.05);
        INFO (std::string (info.key));
        CHECK (contrast >= 7.0); // WCAG AAA for body text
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
