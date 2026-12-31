#include "Modes.h"
#include "Blues.h"
#include "Boost.h"
#include "Box.h"
#include "Gold.h"
#include "Octave.h"
#include "PedalRig.h"
#include "Rodent.h"
#include "Round.h"
#include "Wall.h"

namespace poljin {

using tkt::PedalType;

std::unique_ptr<tkt::Processor> makeGoldDrive() { return std::make_unique<drive::PedalRig<drive::GoldCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeBluesDrive() { return std::make_unique<drive::PedalRig<drive::BluesCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeBoost() { return std::make_unique<drive::PedalRig<drive::BoostCircuit>> (PedalType::Pakkanen, 15); }
std::unique_ptr<tkt::Processor> makeRodent() { return std::make_unique<drive::PedalRig<drive::RodentCircuit>> (PedalType::Ahjo, 12); }
std::unique_ptr<tkt::Processor> makeRound() { return std::make_unique<drive::PedalRig<drive::RoundCircuit>> (PedalType::Halla, 12); }
std::unique_ptr<tkt::Processor> makeWall() { return std::make_unique<drive::PedalRig<drive::WallCircuit>> (PedalType::Halla, 12); }
std::unique_ptr<tkt::Processor> makeOctave() { return std::make_unique<drive::PedalRig<drive::OctaveCircuit>> (PedalType::Halla, 12); }
std::unique_ptr<tkt::Processor> makeBox() { return std::make_unique<drive::PedalRig<drive::BoxCircuit>> (PedalType::Ahjo, 12); }

} // namespace poljin
