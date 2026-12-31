#pragma once
#include <tkt/Processor.h>
#include <memory>

/** The pedals that no other pedalboard has. Knobs have the numbers of their row in engine/Pedals.cpp. */
namespace poljin {

/** Höyry (Steam), Eetu's idea. Parameter kSteamPlace is its switch: Kettle or Locomotive. */
std::unique_ptr<tkt::Processor> makeSteam();
inline constexpr int kSteamPlace = 6, kSteamModes = 2;

/** Kaamos (Polar Night). Parameter kKaamosPlace is its switch: Rise or Hold. */
std::unique_ptr<tkt::Processor> makeKaamos();
inline constexpr int kKaamosPlace = 6, kKaamosModes = 2;

/** TEMPORARY: a wire in the place of a pedal that is not built yet. */
std::unique_ptr<tkt::Processor> makeNothing();

} // namespace poljin
