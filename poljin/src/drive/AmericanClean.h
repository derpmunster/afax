#pragma once
#include "PowerStage.h"
#include "Amps.h"

namespace poljin::drive {

/** An audio pot's share of its track: 12 % in the middle. Never quite 0. */
inline double audioTaper (double turn) noexcept { static const double k = 2 * std::log (1 / 0.12 - 1); return 0.0003 + 0.9997 * (std::exp (k * turn) - 1) / (std::exp (k) - 1); }

/** American Clean. The blackface circuit of the sixties: a triode, the tone stack straight behind it with its deep
    scoop, the volume, a second triode, and two 6L6GC with much feedback. Part values from the published AB763 drawings;
    the presence control and the bridge to it from the 5F6-A, and a master volume in front of the inverter. */
class AmericanClean
{
public:
    static constexpr std::array<double, kNumAmpKnobs> kDefaults { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
    static constexpr double kIn = 1.5, kOut = 0.05;

    AmericanClean();
    void prepare (double fineRate) noexcept;
    void clear() noexcept;
    void hurry (bool on) noexcept { hurry_ = on ? 12 : 1; }
    template <typename K> void tune (K& k, int samples) noexcept
    {
        const bool gain = k.turned (AmpGain), bass = k.turned (AmpBass), middle = k.turned (AmpMiddle), treble = k.turned (AmpTreble);
        if (gain || bass || middle || treble) tone (k.now (AmpGain), k.now (AmpBass), k.now (AmpMiddle), k.now (AmpTreble), samples);
        if (k.turned (AmpMaster)) master (k.now (AmpMaster), samples);
        if (k.turned (AmpPresence)) power_.presence (k.now (AmpPresence), samples);
        if (k.turned (AmpSag)) power_.sag (k.now (AmpSag), samples);
    }
    /** The whole amp, volts to volts. */
    D2 step (D2 in) noexcept { return power_ (before (in), hurry_); }
    /** For the tests: the inverter's grid, in volts. */
    D2 atInverter() const noexcept { return master_.x[2]; }

private:
    D2 before (D2 in) noexcept; ///< from the input jack to the inverter's grid
    enum { P, A, T, O, T2, M, G };
    enum { P2, X, W, Y, I };
    void tone (double gain, double bass, double middle, double treble, int samples) noexcept;
    void master (double turn, int samples) noexcept;

    struct Curves;
    static const Curves& curves();
    const Curves* c_;
    double h_ = 5.2, hurry_ = 1, inK_ = 1;
    GridCurrent::Feed inFeed_, gridFeed_, lastFeed_;
    D2 inGrid_;
    Stage one_, two_;
    Miller miller_;
    Network<5, 2, 1> tone_;
    Network<3, 2, 1> master_;
    PowerStage power_;
};

} // namespace poljin::drive
