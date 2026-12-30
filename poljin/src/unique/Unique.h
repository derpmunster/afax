#pragma once
#include <tkt/Processor.h>
#include <memory>

/** The pedals that no other pedalboard has. Knobs have the numbers of their row in engine/Pedals.cpp. */
namespace poljin {

/** Höyry (Steam), Eetu's idea. Parameter kSteamPlace is both its switches in one: Kettle or Locomotive, plus 2 for each step
    of the version (A, B, C). The versions stand side by side only until Eetu has picked one by ear.
    All three share how the note is heard, the pressure, the whistle, the valve and the levels, so that only the way the
    steam is made differs between them. */
std::unique_ptr<tkt::Processor> makeSteam();
inline constexpr int kSteamPlace = 6, kSteamModes = 2, kSteamVersions = 3;

} // namespace poljin
