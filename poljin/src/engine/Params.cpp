#include "Params.h"
#include "Pedals.h"
#include "../cabinet/Cabinets.h"
#include "../ownamp/OwnAmp.h"
#include <algorithm>

namespace poljin {

using K = ParamInfo::Kind;
static constexpr float kLast = static_cast<float> (kMenuPlaces - 1);

// PERMANENT IDs and ranges from the first release on: hosts keep automation as 0 to 1. Names that begin with ped_
// belong to the pedals, see PedalParams.h.
static constexpr std::array<ParamInfo, kNumParams> table { {
    { ParamId::Input,        "input_gain",    "Input",          K::Decibels, -24, 24, 0 },
    { ParamId::Output,       "output_gain",   "Output",         K::Decibels, -60, 12, 0 },
    { ParamId::Bypass,       "bypass",        "Bypass",         K::Switch, 0, 1, 0 },
    { ParamId::Tuner,        "tuner",         "Tuner",          K::Switch, 0, 1, 0 },
    { ParamId::AmpOn,        "amp_on",        "Amp On",         K::Switch, 0, 1, 1 },
    { ParamId::AmpModel,     "amp_model",     "Amp",            K::Menu, 0, kLast, 0 },
    { ParamId::AmpGain,      "amp_gain",      "Amp Gain",       K::Knob, 0, 1, 0.5f },
    { ParamId::AmpBass,      "amp_bass",      "Amp Bass",       K::Knob, 0, 1, 0.5f },
    { ParamId::AmpMiddle,    "amp_middle",    "Amp Middle",     K::Knob, 0, 1, 0.5f },
    { ParamId::AmpTreble,    "amp_treble",    "Amp Treble",     K::Knob, 0, 1, 0.5f },
    { ParamId::AmpPresence,  "amp_presence",  "Amp Presence",   K::Knob, 0, 1, 0.5f },
    { ParamId::AmpMaster,    "amp_master",    "Amp Master",     K::Knob, 0, 1, 0.5f },
    { ParamId::AmpSag,       "amp_sag",       "Amp Sag",        K::Knob, 0, 1, 0.5f },
    { ParamId::CabOn,        "cab_on",        "Cabinet On",     K::Switch, 0, 1, 1 },
    { ParamId::CabModel,     "cab_model",     "Cabinet",        K::Menu, 0, kLast, 1 },
    { ParamId::CabMic,       "cab_mic",       "Mic",            K::Menu, 0, kLast, 0 },
    { ParamId::CabPosition,  "cab_position",  "Mic Position",   K::Knob, 0, 1, 0.3f },
    { ParamId::CabDistance,  "cab_distance",  "Mic Distance",   K::Knob, 0, 1, 0.25f },
    { ParamId::CabMic2,      "cab_mic2",      "Mic 2",          K::Menu, 0, kLast, 1 },
    { ParamId::CabPosition2, "cab_position2", "Mic 2 Position", K::Knob, 0, 1, 0.6f },
    { ParamId::CabDistance2, "cab_distance2", "Mic 2 Distance", K::Knob, 0, 1, 0.4f },
    { ParamId::CabBlend,     "cab_blend",     "Mic Blend",      K::Knob, 0, 1, 0 },
    // They add to what the board says they move, and at rest in the middle they change nothing.
    { ParamId::QuickDrive,   "quick_drive",   "Drive",          K::Knob, 0, 1, 0.5f },
    { ParamId::QuickBody,    "quick_body",    "Body",           K::Knob, 0, 1, 0.5f },
    { ParamId::QuickBite,    "quick_bite",    "Bite",           K::Knob, 0, 1, 0.5f },
    { ParamId::QuickMotion,  "quick_motion",  "Motion",         K::Knob, 0, 1, 0.5f },
    { ParamId::QuickSpace,   "quick_space",   "Space",          K::Knob, 0, 1, 0.5f },
} };

static constexpr bool inOrder()
{
    for (std::size_t i = 0; i < table.size(); ++i) if (static_cast<std::size_t> (table[i].param) != i) return false;
    return true;
}
static_assert (inOrder());

const std::array<ParamInfo, kNumParams>& paramTable() noexcept { return table; }
const ParamInfo& paramInfo (ParamId p) noexcept { return table[static_cast<std::size_t> (p)]; }

int menuCount (ParamId p) noexcept
{
    if (p == ParamId::AmpModel) return kNumAmpPlaces;
    if (p == ParamId::CabModel) return kNumCabinets;
    return p == ParamId::CabMic || p == ParamId::CabMic2 ? kNumMics : 0;
}

std::string_view menuName (ParamId p, int place) noexcept
{
    const auto i = static_cast<std::size_t> (std::clamp (place, 0, std::max (0, menuCount (p) - 1)));
    if (p == ParamId::AmpModel) return i < ampTable().size() ? ampTable()[i].name : kOwnAmpName;
    if (p == ParamId::CabModel) return cabinetTable()[i].name;
    return micNames()[i % kNumMics];
}

bool menuReady (ParamId p, int place) noexcept
{
    const auto i = static_cast<std::size_t> (place);
    if (p == ParamId::AmpModel) return place == kOwnAmpPlace || (place < kNumAmps && ampTable()[i].ready);
    if (p == ParamId::CabModel) return place < kNumCabinets && cabinetTable()[i].ready;
    return place < menuCount (p);
}

} // namespace poljin
