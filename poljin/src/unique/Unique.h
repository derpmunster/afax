#pragma once
#include <tkt/Processor.h>
#include "dynamics/Dynamics.h"
#include <cmath>
#include <memory>

/** The pedals that no other pedalboard has. Knobs have the numbers of their row in engine/Pedals.cpp. */
namespace poljin {

/** Höyry (Steam), Eetu's idea. Parameter kSteamPlace is its switch: Kettle or Locomotive. */
std::unique_ptr<tkt::Processor> makeSteam();
inline constexpr int kSteamPlace = 6, kSteamModes = 2;

/** Kaamos (Polar Night). Parameter kKaamosPlace is its switch: Rise or Hold. */
std::unique_ptr<tkt::Processor> makeKaamos();
inline constexpr int kKaamosPlace = 6, kKaamosModes = 2;
/** What its knobs mean: how long a chord rises, how long it rings after that for 60 dB, and how long a held one stays before it takes kPadLeaves to go. */
inline double riseSeconds (double knob) noexcept { return 0.09 * std::pow (30.0, knob); }
inline double ringSeconds (double knob) noexcept { return 0.3 * std::pow (30.0, knob); }
inline double padSeconds (double knob) noexcept { return 3 * std::pow (40.0, knob); }
inline constexpr double kPadLeaves = 5;

/** Kantele (Ringing Strings). Parameter kKantelePlace has both menus in it: the key, as in Railo (dynamics/Dynamics.h), and kKeyPlaces more for Chord. */
std::unique_ptr<tkt::Processor> makeKantele();
inline constexpr int kKantelePlace = 6, kKantelePlaces = 2 * kKeyPlaces;
/** What its knob Ring means: how long a string rings for 60 dB. */
inline double stringSeconds (double ring) noexcept { return 0.8 * std::pow (20.0, ring); }
/** How many cents over A = 440 its strings are tuned now. For the tests; only for what makeKantele() makes. */
double harpTuned (const tkt::Processor& pedal) noexcept;

/** Järvenjää (Lake Ice). Parameter kIcePlace is its switch: Strokes or Always. */
std::unique_ptr<tkt::Processor> makeJarvenjaa();
inline constexpr int kIcePlace = 6, kIceModes = 2;
/** What the knob Ice means: how long 100 Hz takes through the sheet. */
double sweepSeconds (double ice) noexcept;
/** The gain that keeps the peaks of Järvenjää's chirps down right now, 1 when it does nothing. For the tests; only for what makeJarvenjaa() makes. */
double iceHeldDown (const Processor& pedal) noexcept;
/** What Distance means, and how much Repeats gives back. */
inline double awaySeconds (double distance) noexcept { return 0.95 * distance * distance; }
inline double iceGivesBack (double repeats) noexcept { return 0.88 * repeats; }

} // namespace poljin
