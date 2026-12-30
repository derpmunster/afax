#pragma once
#include <tkt/Processor.h>
#include <memory>

namespace poljin {

/** The modes of Pakkanen, Ahjo and Halla that are modelled part by part, but for Green, which has a file of its own. Each has
    its pedal's knobs in the order of its row. */
std::unique_ptr<tkt::Processor> makeGoldDrive();
std::unique_ptr<tkt::Processor> makeBluesDrive();
std::unique_ptr<tkt::Processor> makeBoost();
std::unique_ptr<tkt::Processor> makeRodent();
std::unique_ptr<tkt::Processor> makeRound();
std::unique_ptr<tkt::Processor> makeWall();
std::unique_ptr<tkt::Processor> makeOctave();
std::unique_ptr<tkt::Processor> makeBox();

} // namespace poljin
