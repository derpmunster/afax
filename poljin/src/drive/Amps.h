#pragma once
#include <tkt/Processor.h>
#include <array>
#include <memory>
#include <string_view>

namespace poljin {

/** PERMANENT order from the first release: saved as a number. New ones at the end. */
enum class AmpKind { AmericanClean, BritishChime, BritishCrunch, BritishLead, Modern, Industrial, Bass, Count };
inline constexpr int kNumAmps = static_cast<int> (AmpKind::Count);

struct AmpInfo
{
    std::string_view name;
    bool ready;            ///< false: another amp stands in for it, and the window doesn't offer it
};
const std::array<AmpInfo, kNumAmps>& ampTable() noexcept;

/** The knobs of every amp, 0 to 1, neutral at their defaults. The numbers are for Processor::setParam. */
enum AmpKnob { AmpGain, AmpBass, AmpMiddle, AmpTreble, AmpPresence, AmpMaster, AmpSag, kNumAmpKnobs };

/** All of them are equally late, so that another amp never changes the latency. */
std::unique_ptr<tkt::Processor> makeAmp (AmpKind);

} // namespace poljin
