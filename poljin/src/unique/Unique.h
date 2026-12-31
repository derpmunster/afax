#pragma once
#include <tkt/Processor.h>
#include "dynamics/Dynamics.h"
#include <memory>

/** The pedals that no other pedalboard has. Knobs have the numbers of their row in engine/Pedals.cpp. */
namespace poljin {

/** Höyry (Steam), Eetu's idea. Parameter kSteamPlace is its switch: Kettle or Locomotive. */
std::unique_ptr<tkt::Processor> makeSteam();
inline constexpr int kSteamPlace = 6, kSteamModes = 2;

/** Kaamos (Polar Night). Parameter kKaamosPlace is its switch: Rise or Hold. */
std::unique_ptr<tkt::Processor> makeKaamos();
inline constexpr int kKaamosPlace = 6, kKaamosModes = 2;

/** Kantele (Ringing Strings). Parameter kKantelePlace has both menus in it: the key, as in Railo (dynamics/Dynamics.h), and kKeyPlaces more for Chord. */
std::unique_ptr<tkt::Processor> makeKantele();
inline constexpr int kKantelePlace = 6, kKantelePlaces = 2 * kKeyPlaces;

/** Järvenjää (Lake Ice). Parameter kIcePlace is its switch: Strokes or Always. */
std::unique_ptr<tkt::Processor> makeJarvenjaa();
inline constexpr int kIcePlace = 6, kIceModes = 2;
/** What the knob Ice means: how long 100 Hz takes through the sheet. */
double sweepSeconds (double ice) noexcept;

} // namespace poljin
