// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Pedals.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "Processor.h"
#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace tkt {

/** The 14 pedals. The order is internal; only the text IDs are saved. */
enum class PedalType { Routa, Paine, Isku, Pakkanen, Ahjo, Halla, Railo, Kide, Avanto, Tuisku, Revontuli, Napa, Kaiku, Usva, Count };
inline constexpr int kNumPedalTypes = static_cast<int> (PedalType::Count);
inline constexpr int kPedalCopies = 2;      ///< each type can be used twice
inline constexpr int kNumPedals = kNumPedalTypes * kPedalCopies;
inline constexpr int kMaxOnBoard = 12;
inline constexpr int kMaxKnobs = 6;
inline constexpr int kMaxModes = 3;

struct KnobInfo
{
    std::string_view id;     ///< PERMANENT. Part of `ped_<type>_<copy>_<knob>`
    std::string_view name;   ///< shown to the user
    float def = 0.5f;        ///< every knob goes from 0 to 1
};

struct PedalInfo
{
    PedalType type;
    std::string_view id;       ///< PERMANENT, lower case
    std::string_view name;     ///< on the pedal
    std::string_view job;      ///< one line for the hint and the manual
    std::array<KnobInfo, kMaxKnobs> knobs;
    int numKnobs;
    std::array<std::string_view, kMaxModes> modes; ///< a switch, beside the knobs
    int numModes;              ///< 0: no switch
};

const std::array<PedalInfo, kNumPedalTypes>& pedalTable() noexcept;
const PedalInfo& pedalInfo (PedalType) noexcept;

/** A pedal is a Processor with rules of its own:
    - setParam index 0 to numKnobs-1 are the knobs, and index numKnobs is the mode, given as
      mode / (numModes - 1). reset() leaves every parameter at its target.
    - latencySamples() is 0, always. Clip with antiderivatives or oversample with minimum-phase filters.
    - With default knobs it sounds good straight away and is within 1 dB of the level going in,
      for a guitar near -18 dBFS rms.
    - Input may be mono (l and r the same) or stereo. The output may be wider than the input.
    - On and off, crossfades and order belong to the board, not to the pedal. */
std::unique_ptr<Processor> makePedal (PedalType);

// One file each in core/src/pedals/.
std::unique_ptr<Processor> makeRouta();
std::unique_ptr<Processor> makePaine();
std::unique_ptr<Processor> makeIsku();
std::unique_ptr<Processor> makePakkanen();
std::unique_ptr<Processor> makeAhjo();
std::unique_ptr<Processor> makeHalla();
std::unique_ptr<Processor> makeRailo();
std::unique_ptr<Processor> makeKide();
std::unique_ptr<Processor> makeAvanto();
std::unique_ptr<Processor> makeTuisku();
std::unique_ptr<Processor> makeRevontuli();
std::unique_ptr<Processor> makeNapa();
std::unique_ptr<Processor> makeKaiku();
std::unique_ptr<Processor> makeUsva();

//==============================================================================
/** One of the 28 pedals: a type and which of its two copies. */
struct PedalId
{
    PedalType type = PedalType::Routa;
    int copy = 1;              ///< 1 or 2
    bool operator== (const PedalId&) const = default;
    int index() const noexcept { return static_cast<int> (type) * kPedalCopies + copy - 1; }
};

/** What stands where. Plain data, cheap to copy, and what undo keeps. */
struct BoardOrder
{
    std::array<PedalId, kMaxOnBoard> pedals {};
    int count = 0;
    int beforeAmp = 0;         ///< pedals[0..beforeAmp) stand before the amp, the rest after the cabinet
    bool operator== (const BoardOrder&) const = default;
};

enum class BoardKind { Guitar, Bass };

} // namespace tkt
