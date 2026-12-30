#pragma once
#include <tkt/Models.h>
#include <array>
#include <memory>
#include <string_view>

namespace poljin {

/** PERMANENT order from the first release: saved as a number. New ones at the end, after Own. */
enum class CabinetKind { OneOpen, TwoOpen, TwoClosed, FourVintage, FourModern, FourTensOpen, EightTensBass, SmallBox, Own, Count };
inline constexpr int kNumCabinets = static_cast<int> (CabinetKind::Count);
inline constexpr int kNumModelledCabinets = static_cast<int> (CabinetKind::Own);

struct CabinetInfo
{
    std::string_view name;
    bool ready;            ///< false: another cabinet stands in for it, and the window doesn't offer it
};
const std::array<CabinetInfo, kNumCabinets>& cabinetTable() noexcept;

/** PERMANENT order. */
enum class MicKind { Dynamic, Ribbon, Condenser, Count };
inline constexpr int kNumMics = static_cast<int> (MicKind::Count);
const std::array<std::string_view, kNumMics>& micNames() noexcept;

/** The numbers are for Processor::setParam. Microphone kinds are given as kind / 15, like the menus of a pedal.
    Position goes from the center of the cone to its edge, Distance from close to far. Blend is how much of the second
    microphone there is; at 0 it costs nothing. */
enum CabinetKnob { CabMic, CabPosition, CabDistance, CabMic2, CabPosition2, CabDistance2, CabBlend, kNumCabinetKnobs };

/** Latency 0. */
std::unique_ptr<tkt::Processor> makeCabinet (CabinetKind);
/** The user's own recording. Not for the audio thread. */
std::unique_ptr<tkt::Processor> makeOwnCabinet (const tkt::Impulse&);

} // namespace poljin
