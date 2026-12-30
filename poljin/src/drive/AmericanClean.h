#pragma once
#include "PowerStage.h"
#include "Amps.h"

namespace poljin::drive {

/** An audio pot's share of its track: 12 % in the middle. Never quite 0. */
inline double audioTaper (double turn) noexcept { static const double k = 2 * std::log (1 / 0.12 - 1); return 0.0003 + 0.9997 * (std::exp (k * turn) - 1) / (std::exp (k) - 1); }

enum class American { Clean, Bass };
struct AmericanCurves;

/** American Clean. The blackface circuit of the sixties: a triode, the tone stack straight behind it with its deep
    scoop, the volume, a second triode, and two 6L6GC with much feedback. Part values from the published AB763 drawings;
    the presence control and the bridge to it from the 5F6-A, and a master volume in front of the inverter.

    Bass: the same row of stages with two 6550 on 600 V, and a stack whose scoop lies at the low mids of a bass, 300 to 400 Hz, with a
    middle control of 50 k that fills it up. The big bass amps have a coil there; this is the tone stack that reaches the same place. */
template <typename V, American kKind>
class AmericanAmp
{
public:
    static constexpr std::array<double, kNumAmpKnobs> kDefaults { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
    static constexpr double kIn = 1.5, kOut = 0.111;
    static constexpr bool kBass = kKind == American::Bass;

    AmericanAmp();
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
    V step (V in) noexcept { return power_ (before (in), hurry_); }
    /** For the tests: see PowerStage. */
    void search (double near) noexcept { power_.search (near); }
    /** For the tests: the inverter's grid, in volts. */
    V atInverter() const noexcept { return master_.x (2); }
    /** One sound becomes two, from here on. The knobs come along. */
    template <typename W> void widenFrom (const AmericanAmp<W, kKind>& o) noexcept
    {
        gridFeed_ = o.gridFeed_;
        lastFeed_ = o.lastFeed_;
        widen (o.inGrid_, inGrid_);
        one_.widenFrom (o.one_);
        two_.widenFrom (o.two_);
        miller_.widenFrom (o.miller_);
        tone_.widenFrom (o.tone_);
        master_.widenFrom (o.master_);
        power_.widenFrom (o.power_);
    }

private:
    V before (V in) noexcept; ///< from the input jack to the inverter's grid
    enum { P, A, T, O, T2, M, G };
    enum { P2, X, W, Y, I };
    void tone (double gain, double bass, double middle, double treble, int samples) noexcept;
    void master (double turn, int samples) noexcept;

    template <typename, American> friend class AmericanAmp;
    const AmericanCurves* c_;
    double h_ = 5.2, hurry_ = 1, inK_ = 1;
    GridCurrent::Feed inFeed_, gridFeed_, lastFeed_;
    V inGrid_;
    Stage<V, false> one_;
    Stage<V, true> two_;
    Miller<V> miller_;
    Network<V, 5, 2> tone_;
    Network<V, 3, 2> master_;
    PowerStage<V> power_;
};

template <typename V> using AmericanClean = AmericanAmp<V, American::Clean>;
template <typename V> using Bass = AmericanAmp<V, American::Bass>;

} // namespace poljin::drive
