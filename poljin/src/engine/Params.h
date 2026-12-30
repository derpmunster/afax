#pragma once
#include <array>
#include <string_view>

namespace poljin {

/** Everything but the pedals. Internal order; only the text IDs are saved. */
enum class ParamId
{
    Input, Output, Bypass, Tuner,
    AmpOn, AmpModel, AmpGain, AmpBass, AmpMiddle, AmpTreble, AmpPresence, AmpMaster, AmpSag,
    CabOn, CabModel, CabMic, CabPosition, CabDistance, CabMic2, CabPosition2, CabDistance2, CabBlend,
    QuickDrive, QuickBody, QuickBite, QuickMotion, QuickSpace,
    Count
};
inline constexpr int kNumParams = static_cast<int> (ParamId::Count);
inline constexpr int kNumQuick = 5;

struct ParamInfo
{
    enum class Kind { Knob, Decibels, Switch, Menu };
    ParamId param;
    std::string_view id;     ///< PERMANENT
    std::string_view name;   ///< shown to the user
    Kind kind;
    float min, max, def;     ///< a menu counts from 0 and always goes to kMenuPlaces - 1
};

const std::array<ParamInfo, kNumParams>& paramTable() noexcept;
const ParamInfo& paramInfo (ParamId) noexcept;
/** The names in a menu that are in use: amps, cabinets or microphones. */
int menuCount (ParamId) noexcept;
std::string_view menuName (ParamId, int place) noexcept;
/** False for a place that is only held for something that is not built yet. */
bool menuReady (ParamId, int place) noexcept;

} // namespace poljin
