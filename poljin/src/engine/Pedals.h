#pragma once
#include <tkt/Processor.h>
#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace poljin {

using tkt::Context;
using tkt::Processor;

/** The order is internal; only the text IDs are saved. New ones at the end. */
enum class PedalType { Routa, Paine, Isku, Pakkanen, Ahjo, Halla, Railo, Kide, Avanto, Tuisku, Revontuli, Napa, Kaiku, Usva, Hoyry,
                       Jarvenjaa, Kaamos, Kantele, Count };
inline constexpr int kNumPedalTypes = static_cast<int> (PedalType::Count);
inline constexpr int kPedalCopies = 2;
inline constexpr int kNumPedals = kNumPedalTypes * kPedalCopies;
inline constexpr int kMaxOnBoard = 12;
inline constexpr int kMaxKnobs = 6;
/** Every menu has this many places from the first release, used or not, so that one that is added later does not
    move the others in a host's automation. */
inline constexpr int kMenuPlaces = 16;
inline constexpr int kMaxModes = 8;

struct KnobInfo
{
    std::string_view id;     ///< PERMANENT. Part of `ped_<type>_<copy>_<knob>`
    std::string_view name;   ///< shown to the user, US English
    float def = 0.5f;        ///< every knob goes from 0 to 1
};

/** A switch of a pedal. PERMANENT: its places are saved as numbers. Only ever add at the end. */
struct Menu
{
    std::string_view id, name;
    std::array<std::string_view, kMenuPlaces> places {};
    int count = 0;
};

struct PedalInfo
{
    PedalType type;
    std::string_view id;       ///< PERMANENT, lower case ASCII
    std::string_view name;     ///< on the pedal
    std::string_view kind;     ///< in parentheses after the name
    std::string_view job;      ///< one line for the hint and the manual
    std::array<KnobInfo, kMaxKnobs> knobs;
    int numKnobs;
    std::array<Menu, 2> menus; ///< the first is `mode`
    int numMenus;
    bool tail;                 ///< goes on after the playing has ended, and must be left to ring out
};

const std::array<PedalInfo, kNumPedalTypes>& pedalTable() noexcept;
const PedalInfo& pedalInfo (PedalType) noexcept;

/** What Processor::setParam calls a menu: after all knobs a pedal may have. */
inline constexpr int menuIndex (int menu) noexcept { return kMaxKnobs + menu; }
inline constexpr int kPedalSlots = kMaxKnobs + 2;
inline constexpr float menuValue (int place) noexcept { return static_cast<float> (place) / static_cast<float> (kMenuPlaces - 1); }
/** Never past the last place that is in use. */
int menuPlace (const Menu&, float normalised) noexcept;

/** A pedal is a Processor with rules of its own:
    - setParam 0 to numKnobs-1 are the knobs, 0 to 1. menuIndex (i) is menu i, given as menuValue (place).
    - latencySamples() is 0, always.
    - With default knobs it is within 1 dB of the level going in, for a guitar near -18 dBFS rms.
    - Input may be mono (l and r the same) or stereo. The output may be wider than the input.
    - copyStateFrom() works.
    - On and off, crossfades and order belong to the board, not to the pedal. */
std::unique_ptr<Processor> makePedal (PedalType);

//==============================================================================
struct PedalId
{
    PedalType type = PedalType::Routa;
    int copy = 1;              ///< 1 or 2
    bool operator== (const PedalId&) const = default;
    int index() const noexcept { return static_cast<int> (type) * kPedalCopies + copy - 1; }
};

/** What stands where. Plain data, cheap to copy, and what undo keeps. The amp and the cabinet stand together. */
struct BoardOrder
{
    std::array<PedalId, kMaxOnBoard> pedals {};
    int count = 0;
    int beforeAmp = 0;         ///< pedals[0..beforeAmp) stand before the amp, the rest after the cabinet
    bool operator== (const BoardOrder&) const = default;
};

} // namespace poljin
