#pragma once
#include "engine/Pedals.h"
#include <memory>

/** What stands beside Takatalvi's own modes in Paine and Railo. Knobs have the pedal's own numbers. */
namespace poljin {

/** Paine's three classics. They grip at a fixed level, so they expect a guitar near -18 dBFS rms (InputStep.h). */
std::unique_ptr<tkt::Processor> makeCountrySquash();
std::unique_ptr<tkt::Processor> makeStudioOpto();
std::unique_ptr<tkt::Processor> makeStudioFet();

/** Railo's second voice in the song's key. Down and Up choose how far, in steps of the scale: off, a third, a fourth, a fifth, a sixth,
    a seventh, an octave. Parameter kKeyParam is the switch: 0 follows the key by the notes that are played, 1 keeps
    the one it has, and 2 to 13 are the keys themselves from C major and A minor up. For Hold, a key that was learned
    lives through reset() and prepare(), but it isn't saved with the project: to be sure of the key, choose it. */
std::unique_ptr<tkt::Processor> makeHarmony();
inline constexpr int kKeyParam = 4, kKeyPlaces = 14;
/** Railo's pitch pedal. Up and Down glide everything that is played by up to an octave. */
std::unique_ptr<tkt::Processor> makePitchBend();

/** For tests: the major key whose notes the harmony goes by, 0 for C to 11 for B. */
int keyOf (const tkt::Processor& harmony) noexcept;

} // namespace poljin
