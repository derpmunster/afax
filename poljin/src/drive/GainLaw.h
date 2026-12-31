#pragma once
#include "Amps.h"
#include <algorithm>
#include <cmath>

namespace poljin::drive {

/** What Gain means on an amp, so that it means the same on all of them: more of it is dirtier first of all, and only a little louder.
    Two curves around the amp, both in dB against the middle, where they change nothing, to the last bit. Nine places each, from
    Gain 0 to 1 in eighths, and straight lines in dB between them. The numbers stand in Amps.cpp. */
struct GainLaw
{
    using Curve = std::array<double, 9>;
    Curve into {};       ///< of a circuit of Poljin's: how far its own gain control is turned. Before one of Takatalvi's: how loud the guitar goes in
    Curve behind {};     ///< evens out the loudness

    static double at (const Curve& c, double knob) noexcept
    {
        const double x = std::clamp (knob, 0.0, 1.0) * 8;
        const auto i = std::min<std::size_t> (7, static_cast<std::size_t> (x));
        const double db = c[i] + (c[i + 1] - c[i]) * (x - static_cast<double> (i));
        return db == 0 ? 1 : std::pow (10, db / 20);
    }
    /** Where a circuit's own control stands. */
    double turn (double knob) const noexcept { return std::min (1.0, 0.5 * at (into, knob)); }
};

/** The knobs of an amp as its circuit sees them. */
template <typename Knobs>
struct Lawful
{
    Knobs& knobs;
    const GainLaw& law;
    bool turned (std::size_t i) noexcept { return knobs.turned (i); }
    double now (std::size_t i) const noexcept { return i == AmpGain ? law.turn (knobs.now (i)) : knobs.now (i); }
};

} // namespace poljin::drive
