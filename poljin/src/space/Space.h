#pragma once
#include "engine/Pedals.h"
#include <algorithm>
#include <cmath>
#include <memory>

/** What stands beside Takatalvi's in Tuisku, Revontuli, Kaiku and Usva. Knobs have the pedal's own numbers. */
namespace poljin {

/** Tuisku's Harmonic. */
std::unique_ptr<tkt::Processor> makeHarmonic();

/** Revontuli's Chorus, Lamp and Rotary. */
std::unique_ptr<tkt::Processor> makeChorus();
std::unique_ptr<tkt::Processor> makeLamp();
std::unique_ptr<tkt::Processor> makeRotary();

/** Kaiku's first voice: Takatalvi's own to the last bit, but it can become a twin little by little (P13). Its switch is parameter kTapeMode as well. */
std::unique_ptr<tkt::Processor> makeCleanEcho();
/** Kaiku's voices Tape, Bucket and Drum. Parameter kTapeMode is their switch: 0 in time, 1 free. */
std::unique_ptr<tkt::Processor> makeTapeEcho();
std::unique_ptr<tkt::Processor> makeBucketEcho();
std::unique_ptr<tkt::Processor> makeDrumEcho();
inline constexpr int kTapeMode = 6;

/** Usva's Plate, Hall, Hall 1978 and Spring. */
std::unique_ptr<tkt::Processor> makePlate();
std::unique_ptr<tkt::Processor> makeHall();
std::unique_ptr<tkt::Processor> makeOldHall();
std::unique_ptr<tkt::Processor> makeSpring();

/** How much of an echo goes round again. Over 1 the loop sings. */
inline double tapeGivesBack (double repeats) noexcept
{
    const double past = std::max (0.0, (repeats - 0.75) / 0.25);
    return 0.98 * repeats + 0.32 * past * past;
}
/** The times for 60 dB. */
inline double plateSeconds (double decay) noexcept { return 0.4 * std::exp2 (6.3 * decay); }
inline double hallSeconds (double decay) noexcept { return 0.8 * std::exp2 (5.2 * decay); }
inline double oldHallSeconds (double decay) noexcept { return 0.6 * std::exp2 (4.7 * decay); }
inline double springSeconds (double decay) noexcept { return 0.7 * std::exp2 (3.2 * decay); }

/** How long Kaiku, Usva, Kaamos, Kantele or Järvenjää goes on after the last sound until it is 60 dB softer, from what it is set to: the values
    that Processor::setParam gets, knobs from 0 and menus from kMaxKnobs. Infinite for one that never ends. 0 for every other
    pedal. An echo in time with the song is counted as at 60 bpm, so at most tempos this is too long rather than too short. */
double tailSeconds (PedalType, const std::array<float, static_cast<std::size_t> (kPedalSlots)>&) noexcept;

} // namespace poljin
