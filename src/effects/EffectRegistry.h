#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace afax
{

/** Stable index of every effect. The order is part of the saved-state
    contract (it backs the "effect" choice parameter): append only, never
    reorder or remove. */
enum class EffectId : int
{
    iikuu = 0,       // Parametric EQ
    moltibandi,      // Multiband compressor, shown as MultiKompro
    masteri,         // Mastering suite, shown as Maisteri
    presoori,        // Single-band compressor, shown as PaineKompura
    diilei,          // Delay, shown as Kaikuu
    riiverbi,        // Reverb, shown as Kaivo
    flainsari,       // Retro flanger, shown as Väpättäjä
    feisseri,        // Phaser, shown as Piu-Pau
    dissari,         // Distortion, shown as Räyhääjä
    bittikrassari,   // Bitcrusher, shown as Murskaaja
    nakkimuki,       // Fattener
    limitteri,       // Hard limiter, shown as Kuri-Kalle
    diiassari,       // De-esser, shown as Shhh!
    chorus,          // Chorus, shown as Monistaja
    loyly,           // Analog warmth and grain, shown as Löyly
    suodatin,        // Filter, shown as Suodatin
    count
};

inline constexpr int numEffects = static_cast<int> (EffectId::count);

/** ARGB colours. Starting palettes only: verify against each club's official
    colours before final release (see docs/themes.md). */
struct Palette
{
    std::uint32_t background;
    std::uint32_t panel;
    std::uint32_t primary;
    std::uint32_t secondary;
    std::uint32_t accent;
    std::uint32_t text;
};

struct EffectInfo
{
    EffectId id;
    std::string_view key;         // stable parameter-ID prefix, ASCII only
    std::string_view displayName; // UTF-8 Finglish name
    std::string_view category;    // plain-English description
    std::string_view inspiration; // what the look is inspired by (a hockey club, or the sauna for Löyly)
    Palette palette;
};

const std::array<EffectInfo, numEffects>& getAllEffects();
const EffectInfo& getEffectInfo (EffectId id);

/** "Name (Type)", e.g. "Iikuu (Parametric EQ)". UTF-8. Used everywhere the
    user or the host sees an effect name. */
std::string getFullDisplayName (EffectId id);

} // namespace afax
