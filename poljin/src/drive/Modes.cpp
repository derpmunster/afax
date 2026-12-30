#include "Modes.h"
#include "Blues.h"
#include "Boost.h"
#include "Gold.h"
#include "PedalRig.h"
#include "Rodent.h"

namespace poljin {

using tkt::PedalType;

std::unique_ptr<tkt::Processor> makeGoldDrive() { return std::make_unique<drive::PedalRig<drive::GoldCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeBluesDrive() { return std::make_unique<drive::PedalRig<drive::BluesCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeBoost() { return std::make_unique<drive::PedalRig<drive::BoostCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeRodent() { return std::make_unique<drive::PedalRig<drive::RodentCircuit>> (PedalType::Ahjo, 12); }

} // namespace poljin
