#pragma once
#include "engine/Pedals.h"
#include <memory>

/** What stands beside Takatalvi's own modes in Paine and Railo. Knobs have the pedal's own numbers. */
namespace poljin {

/** Paine's three classics. They grip at a fixed level, so they expect a guitar near -18 dBFS rms (InputStep.h). */
std::unique_ptr<tkt::Processor> makeCountrySquash();
std::unique_ptr<tkt::Processor> makeStudioOpto();
std::unique_ptr<tkt::Processor> makeStudioFet();

} // namespace poljin
