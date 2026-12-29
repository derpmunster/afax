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
    peikko,          // Pitch and formant, shown as Peikko
    takakontti,      // Bass booster
    viritys,         // Pitch correction
    tuiske,          // Vocal air
    portsari,        // Gate
    hanuri,          // Detune and pitch echo
    majakka,         // Tremolo
    hella,           // Vintage EQ
    count
};

inline constexpr int numEffects = static_cast<int> (EffectId::count);

/** An effect's faceplate, as ARGB colours. Everything on screen is mixed from these. */
struct Palette
{
    std::uint32_t plate;     // the faceplate itself
    std::uint32_t header;    // the band along the top
    std::uint32_t headerInk; // text and icon on that band
    std::uint32_t ink;       // text on the plate
    std::uint32_t signal;    // values, and anything that is on
    std::uint32_t second;    // two more colours for the instrument's drawing
    std::uint32_t third;
    std::uint32_t knob;      // the caps of the knobs
};

struct EffectInfo
{
    EffectId id;
    std::string_view key;         // stable parameter-ID prefix, ASCII only
    std::string_view displayName; // UTF-8 Finglish name
    std::string_view category;    // plain-English description
    std::string_view theme;       // what the faceplate is made of
    Palette palette;
};

const std::array<EffectInfo, numEffects>& getAllEffects();
const EffectInfo& getEffectInfo (EffectId id);

/** "Name (Type)", e.g. "Iikuu (Parametric EQ)". UTF-8. Used everywhere the
    user or the host sees an effect name. */
std::string getFullDisplayName (EffectId id);

} // namespace afax
