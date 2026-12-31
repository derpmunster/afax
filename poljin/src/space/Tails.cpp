#include "Space.h"
#include "unique/Unique.h"
#include <limits>

namespace poljin {

double tailSeconds (PedalType type, const std::array<float, static_cast<std::size_t> (kPedalSlots)>& set) noexcept
{
    const auto knob = [&] (int k) { return std::clamp (static_cast<double> (set[static_cast<std::size_t> (k)]), 0.0, 1.0); };
    const auto place = [&] (int menu) { return menuPlace (pedalInfo (type).menus[static_cast<std::size_t> (menu)], set[static_cast<std::size_t> (menuIndex (menu))]); };
    constexpr double never = std::numeric_limits<double>::infinity();

    // Times, returns and losses as in takatalvi/src/pedals/Kaiku.cpp and Usva.cpp, Echo.h and Space.h
    if (type == PedalType::Kaiku)
    {
        if (knob (5) <= 0) return 0;
        static constexpr std::array<double, 13> beats { 0.125, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 4.0 / 3, 1.5, 2, 3, 4 };
        const double delay = place (0) == 1 ? 0.025 * std::pow (80.0, knob (0)) : std::min (2.7, beats[static_cast<std::size_t> (std::lround (knob (0) * 12))]);
        const double back = place (1) >= 1 ? tapeGivesBack (knob (1)) : 0.98 * knob (1);
        if (back >= 0.99) return never; // the drift of a motor and rounding count as well
        return delay * (1 + (back > 0.001 ? std::log (0.001) / std::log (back) : 0.0));
    }
    if (type == PedalType::Usva)
    {
        if (knob (4) <= 0) return 0;
        const int mode = place (0);
        if (mode == 1) return never;
        return 0.12 * std::pow (knob (3), 1.2) + (mode == 2 ? plateSeconds (knob (1)) : mode == 3 ? hallSeconds (knob (1)) : mode == 4 ? oldHallSeconds (knob (1)) : mode == 5 ? springSeconds (knob (1)) : 0.2 * std::exp2 (6.6 * knob (1)));
    }
    if (type == PedalType::Kaamos)
    {
        if (knob (4) <= 0) return 0;
        // Rise: the last chord still rises when the strings are silent, and then rings out. Hold: a chord is taken up while it rings, so the
        // end of the sound can be the moment when it begins to stay.
        if (place (0) == 0) return 0.1 + riseSeconds (knob (0)) + ringSeconds (knob (1));
        return padSeconds (knob (1)) + kPadLeaves;
    }
    if (type == PedalType::Kantele) return knob (4) <= 0 ? 0 : stringSeconds (knob (0));
    if (type == PedalType::Jarvenjaa)
    {
        if (knob (5) <= 0) return 0;
        // Low notes take longest: this is for 100 Hz, once and as often as it comes back
        const double back = iceGivesBack (knob (3));
        return (awaySeconds (knob (2)) + sweepSeconds (knob (1))) * (1 + (back > 0.001 ? std::log (0.001) / std::log (back) : 0.0));
    }
    return 0;
}

} // namespace poljin
