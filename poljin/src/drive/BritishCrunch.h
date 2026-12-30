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
    double rises = 0.04, slope = 0.027, draws = 0, gridRest = 0;        ///< near where the grid begins to draw: its voltage against the cathode, and the current, for each volt in front
    /** `feed`: kilohms in front of its grid. `load`: about what its cathode sees. */
    FollowerCurves (const TubeKind&, const GridKind&, double supply, double rk, double openGrid, double feed, double load);
};

template <typename V>
struct Follower
{
    const FollowerCurves* curves = nullptr;
    double perMu = 0.01;
    V now, grid;
    Mean<V> mean;
    void prepare (const FollowerCurves& c, const TubeKind& t) noexcept { curves = &c; perMu = 1 / t.mu; clear(); }
    void clear() noexcept { now = V (curves->idle); grid = V (0.0); mean.start (curves->current, 0); }
    /** `load` is what the cathode sees now, `held` what the capacitors behind it add. Gives the mean change of its current. */
    V operator() (V in, V held, V load) noexcept
    {
        const V over = load - V (curves->load), more = V (1 + perMu) * over, rest (curves->idle);
        V at = in - held * V (1 + perMu) - more * (now - rest);
        // The plate's pull is in the curve, but the grid only feels the cathode. With another voltage held behind it,
        // it begins to draw a little earlier or later. Below that the curve is straight, so it may be moved along itself.
        const V sooner = (held + over * (now - rest)) * V (perMu / curves->rises);
        const V share = max (min (at * V (1.0 / 30) + V (0.5), V (1.0)), V (0.0)); // comes in without a corner, where the curve is still straight
        const V moved = max (min (sooner, V (12.0)), V (-12.0)) * share * share * (V (3.0) - V (2.0) * share);
        const V less = moved * V (curves->slope);
        const auto s = curves->current.find (at + moved);
        grid = (biggest (s.x) > curves->draws ? curves->grid (s.x) : V (0.0)) - V (curves->gridRest); // against rest, where Chime's draws already
        const V h = Curve::height (s), d = max (curves->current.slope (s), V (0.0));
        V m = mean (curves->current, s, h, d) - less;
        // The current of this moment also decides where it stands.
        const V by = (h - less - now) / (V (1.0) + d * more), last = now;
        now = last + by;
        const V dx = V (0.0) - more * by;
        m = m + mean.lean * dx;
        mean.nudge (dx, h, d);
        return m - rest;
    }
    template <typename W> void widenFrom (const Follower<W>& o) noexcept { widen (o.now, now); widen (o.grid, grid); mean.widenFrom (o.mean); }
};

enum class British { Crunch, Chime, Lead };
struct BritishCurves;

/** The three British amps: a first triode, the gain control, a second triode tied to a cathode follower, the tone stack, a
    master volume and the power stage. The parts are in BritishCrunch.cpp.

    Crunch: the late sixties' 50 W circuit with a bright first triode and two EL34 with little feedback. Part values from the
    published 1987 drawings; the master volume between stack and inverter as in the 2204.
    Lead: the same with the 2204's cold clipper between the gain control and the second triode, a triode on 10 k that hardly
    conducts at rest and cuts one half of the wave off early. Smaller coupling capacitors keep the lows out of it.
    Chime: the sixties' 15 W circuit with two EL84 that never rest and no feedback at all. Its stack has no middle control in
    the drawings; here Middle is the 10 k to ground made a pot. Without feedback there is nothing for a presence control to take away,
    so Presence is that amp's cut control turned round: 0.47 nF and a pot across the inverter's grid. */
template <typename V, British kKind>
class BritishAmp
{
public:
    static constexpr std::array<double, kNumAmpKnobs> kDefaults { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
    static constexpr double kIn = 1.5, kOut = kKind == British::Chime ? 0.012 : 0.0091;
    static constexpr bool kChime = kKind == British::Chime, kLead = kKind == British::Lead;

    BritishAmp();
    void prepare (double fineRate) noexcept;
    void clear() noexcept;
    void hurry (bool on) noexcept { hurry_ = on ? 12 : 1; }
    template <typename K> void tune (K& k, int samples) noexcept
    {
        if (k.turned (AmpGain)) gain (k.now (AmpGain), samples);
        const bool bass = k.turned (AmpBass), middle = k.turned (AmpMiddle), treble = k.turned (AmpTreble), master = k.turned (AmpMaster);
        if (bass || middle || treble || master || (kChime && k.turned (AmpPresence))) tone (k.now (AmpBass), k.now (AmpMiddle), k.now (AmpTreble), k.now (AmpMaster), k.now (AmpPresence), samples);
        if (! kChime && k.turned (AmpPresence)) power_.presence (k.now (AmpPresence), samples);
        if (k.turned (AmpSag)) power_.sag (k.now (AmpSag), samples);
    }
    V step (V in) noexcept { return power_ (before (in), hurry_); }
    /** For the tests: see PowerStage. */
    void search (double near) noexcept { power_.search (near); }
    /** For the tests: the inverter's grid, in volts. */
    V atInverter() const noexcept { return tone_.x (4); }
    /** One sound becomes two, from here on. The knobs come along. */
    template <typename W> void widenFrom (const BritishAmp<W, kKind>& o) noexcept
    {
        gridFeed_ = o.gridFeed_;
        lastFeed_ = o.lastFeed_;
        widen (o.inGrid_, inGrid_);
        widen (o.plate_, plate_);
        one_.widenFrom (o.one_);
        two_.widenFrom (o.two_);
        if constexpr (kLead) { cold_.widenFrom (o.cold_); between_.widenFrom (o.between_); coldFeed_ = o.coldFeed_; }
        miller_.widenFrom (o.miller_);
        follower_.widenFrom (o.follower_);
        gain_.widenFrom (o.gain_);
        tone_.widenFrom (o.tone_);
        power_.widenFrom (o.power_);
    }

private:
    V before (V in) noexcept; ///< from the input jack to the inverter's grid
    enum { P, X, W, G };
    enum { K, A, T, O, T2, M, MW, Q, I, N };
    void between() noexcept;
    void gain (double turn, int samples) noexcept;
    void tone (double bass, double middle, double treble, double master, double presence, int samples) noexcept;

    template <typename, British> friend class BritishAmp;
    const BritishCurves* c_;
    double h_ = 5.2, hurry_ = 1, inK_ = 1;
    GridCurrent::Feed inFeed_, gridFeed_, lastFeed_, coldFeed_;
    V inGrid_, plate_;                        ///< plate_: the second one's, as if the follower's grid drew nothing
    Stage<V, false> one_;
    Stage<V, true, true> two_;
    Miller<V> miller_;
    Follower<V> follower_;
    Network<V, 4, 2> gain_;
    Network<V, kChime ? 6 : 5, 2> tone_;
    Stage<V, kLead> cold_;                   ///< only in Lead, and the network behind it
    Network<V, 3, 2> between_;
    PowerStage<V> power_;
};

template <typename V> using BritishCrunch = BritishAmp<V, British::Crunch>;
template <typename V> using BritishChime = BritishAmp<V, British::Chime>;
template <typename V> using BritishLead = BritishAmp<V, British::Lead>;

} // namespace poljin::drive
