#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Pakkanen's Boost: one op-amp on 9 V, after the usual one-knob booster of the seventies (56 k and 47 pF around it, 2.7 k and
    a 500 k pot to ground), with a second way to ground, 4.7 nF behind a pot, that lifts the treble a little. It stays clean
    until the output meets the rails. Tone is that pot, Tight the capacitor at the input. */
class BoostCircuit
{
public:
    static constexpr int kKnobs = 4;
    static constexpr bool kMatched = false;
    static constexpr Loud<3> kLoud { {
        { 2.1, 2.1, 2.3, 2.8, 3.7, 5.7, 9.7, 16.4, 23.0 },
        { 2.5, 2.5, 2.6, 2.8, 3.0, 3.2, 3.2, 3.2, 3.1 },
        { 3.9, 3.9, 3.9, 3.8, 3.8, 3.7, 3.3, 2.5, 0.6 },
    } };
    using Knobs = std::array<double, 3>;    ///< Drive, Tone, Tight

    void prepare (double, double fine) noexcept { h_ = 1e6 / fine; amp_.prepare (h_, -4.2, 4.2); out_.set (15000, 10.47, h_); clear(); }
    void clear() noexcept { in_.clear(); amp_.clear(); out_.clear(); }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        in_.go (1e6 / (2 * tkt::tone::kPi * 1000 * inputHz (k[2])), 1000, h_, samples * fine); // the high-pass is what this leaves over
        amp_.go ({ 56, 0.047, leg (k[0]), treble (k[1]), 4.7 }, samples * fine);
    }
    D2 step (D2 in) noexcept { return out_ (amp_ (in - in_ (in))); }
    static D2 after (D2 y) noexcept { return y; }

    static double leg (double drive) noexcept { return 2.7 * std::pow (502.7 / 2.7, 1 - drive); }
    static double treble (double tone) noexcept { return 330 * std::pow (12.0 / 330, tone); }
    static double inputHz (double tight) noexcept { return 15 * std::pow (20.0, tight); }

private:
    double h_ = 5.2;
    Dull in_;
    OpAmp amp_;
    Couple out_;
};

} // namespace poljin::drive
