#pragma once
#include "Pedals.h"
#include <vector>

namespace poljin {

/** One control of one of the pedals. All of them exist all the time, wherever the pedal stands. */
struct PedalParam
{
    enum class Kind { On, Knob, Menu };

    PedalId pedal;
    Kind kind = Kind::Knob;
    int slot = 0;              ///< what Processor::setParam calls it; -1 for On
    std::string id;            ///< PERMANENT: ped_<type>_<copy>_<knob>, ..._mode, ..._on
    std::string name;          ///< shown to the user
    float def = 0;             ///< a knob goes from 0 to 1, a menu counts from 0, on is 1

    /** Of the plain value, 0 to 1, as Processor::setParam wants it. */
    float normalized (float plain) const noexcept { return kind == Kind::Menu ? plain / static_cast<float> (kMenuPlaces - 1) : plain; }
};

/** Copy 1 of every pedal, then copy 2; each with its switch, its knobs and its menus. The place in the list is
    internal. The first call allocates. */
const std::vector<PedalParam>& pedalParams();
/** The place in pedalParams(), or -1. */
int findPedalParam (std::string_view id);

} // namespace poljin
