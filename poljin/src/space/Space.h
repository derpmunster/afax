#pragma once
#include <tkt/Processor.h>
#include <memory>

/** Delays and reverbs that stand beside Takatalvi's in Kaiku and Usva. Knobs have the pedal's own numbers. */
namespace poljin {

/** Kaiku's Tape voice. Parameter kTapeMode is its switch: 0 in time, 1 free. */
std::unique_ptr<tkt::Processor> makeTapeEcho();
inline constexpr int kTapeMode = 6;

/** Usva's Plate. */
std::unique_ptr<tkt::Processor> makePlate();

} // namespace poljin
