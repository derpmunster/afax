#pragma once
#include "AmericanClean.h"

namespace poljin::drive {

/** Two triodes tied plate to grid, the second one a cathode follower that feeds the tone stack. Its grid draws current
    from the first one's plate, and it lets go when the stack pulls harder than its own resistor: that is the
    squash of this circuit. One curve holds the whole follower, against the plate's voltage without it. */
struct FollowerCurves
{
    double idle = 0, load;
    Curve current, grid;                       ///< all that leaves the cathode, and the grid's part of it
    double rises = 0.04, slope = 0.027, draws = 0;        ///< near where the grid begins to draw: its voltage against the cathode, and the current, for each volt in front
    /** `feed`: kilohms in front of its grid. `load`: about what its cathode sees. */
    FollowerCurves (const TubeKind&, double supply, double rk, double openGrid, double feed, double load);
};

struct Follower
{
    const FollowerCurves* curves = nullptr;
    double perMu = 0.01;
    D2 now, grid;
    Mean mean;
    void prepare (const FollowerCurves& c, const TubeKind& t) noexcept { curves = &c; perMu = 1 / t.mu; clear(); }
    void clear() noexcept { now = D2 (curves->idle); grid = D2 (0.0); mean.start (curves->current, 0); }
    /** `load` is what the cathode sees now, `held` what the capacitors behind it add. Gives the mean change of its current. */
    D2 operator() (D2 in, D2 held, D2 load) noexcept
    {
        const D2 over = load - D2 (curves->load), more = D2 (1 + perMu) * over, rest (curves->idle);
        D2 at = in - held * D2 (1 + perMu) - more * (now - rest);
        // The plate's pull is in the curve, but the grid only feels the cathode. With another voltage held behind it,
        // it begins to draw a little earlier or later. Below that the curve is straight, so it may be moved along itself.
        const D2 sooner = (held + over * (now - rest)) * D2 (perMu / curves->rises);
        const D2 moved = max (min (sooner, D2 (12.0)), D2 (-12.0)) * max (min (at * D2 (0.1), D2 (1.0)), D2 (0.0));
        const D2 less = moved * D2 (curves->slope);
        const auto s = curves->current.find (at + moved);
        grid = std::max (s.x.left(), s.x.right()) > curves->draws ? curves->grid (s.x) : D2 (0.0);
        const D2 h = Curve::height (s), d = max (curves->current.slope (s), D2 (0.0));
        D2 m = mean (curves->current, s, h, d) - less;
        // The current of this moment also decides where it stands.
        const D2 by = (h - less - now) / (D2 (1.0) + d * more), last = now;
        now = last + by;
        const D2 dx = D2 (0.0) - more * by;
        m = m + mean.lean * dx;
        mean.nudge (dx, h, d);
        return m - rest;
    }
};

/** British Crunch. The late sixties' 50 W circuit: a bright first triode, the gain control, a second triode tied to a
    cathode follower, the tone stack, and two EL34 with little feedback. Part values from the published 1987 drawings;
    the master volume between stack and inverter as in the 2204. */
class BritishCrunch
{
public:
    static constexpr std::array<double, kNumAmpKnobs> kDefaults { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
    static constexpr double kIn = 1.5, kOut = 0.05;

    BritishCrunch();
    void prepare (double fineRate) noexcept;
    void clear() noexcept;
    void hurry (bool on) noexcept { hurry_ = on ? 12 : 1; }
    template <typename K> void tune (K& k, int samples) noexcept
    {
        if (k.turned (AmpGain)) gain (k.now (AmpGain), samples);
        const bool bass = k.turned (AmpBass), middle = k.turned (AmpMiddle), treble = k.turned (AmpTreble), master = k.turned (AmpMaster);
        if (bass || middle || treble || master) tone (k.now (AmpBass), k.now (AmpMiddle), k.now (AmpTreble), k.now (AmpMaster), samples);
        if (k.turned (AmpPresence)) power_.presence (k.now (AmpPresence), samples);
        if (k.turned (AmpSag)) power_.sag (k.now (AmpSag), samples);
    }
    D2 step (D2 in) noexcept { return power_ (before (in), hurry_); }
    /** For the tests: the inverter's grid, in volts. */
    D2 atInverter() const noexcept { return tone_.x[4]; }

private:
    D2 before (D2 in) noexcept; ///< from the input jack to the inverter's grid
    enum { P, X, W, G };
    enum { K, A, T, O, T2, M, MW, V, I };
    void gain (double turn, int samples) noexcept;
    void tone (double bass, double middle, double treble, double master, int samples) noexcept;

    struct Curves;
    static const Curves& curves();
    const Curves* c_;
    double h_ = 5.2, hurry_ = 1, inK_ = 1;
    GridCurrent::Feed inFeed_, gridFeed_, lastFeed_;
    D2 inGrid_;
    Stage one_, two_;
    Miller miller_;
    Follower follower_;
    Network<4, 2, 1> gain_;
    Network<5, 2, 1> tone_;
    PowerStage power_;
};

} // namespace poljin::drive
