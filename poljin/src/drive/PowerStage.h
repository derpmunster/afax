#pragma once
#include "Tubes.h"
#include <tone/Filters.h>

/** From the grid of the phase inverter to the speaker jack, for two tubes that push and pull. */
namespace poljin::drive {

struct PowerParts
{
    TubeKind inverter, tube;
    double inverterSupply, inverterTail;       ///< V, and kilohms from the cathodes' own resistor to ground
    double coupling;                           ///< nF to each power tube's grid
    double stopper;                            ///< kilohms
    double supply, idle;                       ///< V, and mA in each tube at rest
    double load;                               ///< kilohms from plate to plate with 8 ohms at the jack
    double speakerPeakHz, speakerPeak, speakerQ;
    double feedback;                           ///< kilohms from the jack to the presence network
    GridKind grid = kColdGrid;                 ///< of all three tubes
    double leaves = 3;                         ///< V at the plates: a step whose first guess is further off is taken again in parts
    double near = 0.02;                        ///< V at the plates. What is left after such a step is about its square, far less
    double inverterCathode = 0.47;             ///< kilohms that its two cathodes share above the tail
};

/** What is worked out once for each kind of amp. */
struct PowerCurves
{
    static constexpr double kPlate1 = 82, kPlate2 = 100, kLeak = 220;
    PowerParts parts;
    double bias = 0, toFoot = 0, footRest = 0;
    double draws = 0;                          ///< under this difference the inverter's grid draws nothing
    double share = 0.5;                        ///< of a step of the inverter's grid that its cathode doesn't follow, where grid current begins
    Curves<3> inverter;                        ///< its first plate, second plate and cathode, against the difference between its grids
    Curve drive, grid;                         ///< of a power tube, against its open grid voltage
    Curve plate;                               ///< the plate's own part, against its voltage

    explicit PowerCurves (const PowerParts& p) : parts (p)
    {
        // The inverter: two triodes that share a cathode, each with its plate resistor and the next grid's 220 k.
        const auto one = [&] (double vg, double vc, double open, double load) { return root (0, std::max (1e-9, (open - vc) / load), [&] (double i) { return triode (p.inverter, vg - vc, open - vc - i * load) - i; }); };
        struct At { double vc, i1, i2; };
        const double kCathode = p.inverterCathode;
        double rest1 = 0, rest2 = 0, base = 0;
        const auto solve = [&] (double x, bool loaded)
        {
            const double l1 = loaded ? kPlate1 * kLeak / (kPlate1 + kLeak) : kPlate1, l2 = loaded ? kPlate2 * kLeak / (kPlate2 + kLeak) : kPlate2;
            const double o1 = loaded ? l1 * (p.inverterSupply / kPlate1 + rest1 / kLeak) : p.inverterSupply;
            const double o2 = loaded ? l2 * (p.inverterSupply / kPlate2 + rest2 / kLeak) : p.inverterSupply;
            At a {};
            a.vc = root (0, p.inverterSupply, [&] (double vc)
            {
                const double tail = vc * p.inverterTail / (p.inverterTail + kCathode);
                const double g1 = loaded ? base + x : tail, g2 = loaded ? base : tail;
                a.i1 = one (g1, vc, o1, l1);
                a.i2 = one (g2, vc, o2, l2);
                return (a.i1 + a.i2) * (p.inverterTail + kCathode) - vc;
            });
            return std::array<double, 3> { o1 - l1 * a.i1, o2 - l2 * a.i2, a.vc };
        };
        const auto rest = solve (0, false);
        rest1 = rest[0]; rest2 = rest[1];
        base = rest[2] * p.inverterTail / (p.inverterTail + kCathode);
        std::vector<std::array<double, 3>> all;
        static constexpr int kCells = 480;
        static constexpr double kReach = 60;
        for (int i = 0; i <= kCells; ++i) all.push_back (solve (-kReach + 2 * kReach * i / kCells, true));
        const auto middle = all[kCells / 2];
        inverter = Curves<3> (-kReach, kReach, kCells, [&] (std::size_t which, double x) { return all[static_cast<std::size_t> (std::lround ((x + kReach) * kCells / (2 * kReach)))][which] - (which < 2 ? middle[which] : base); });
        toFoot = p.inverterTail / (p.inverterTail + kCathode);
        footRest = base * (1 - toFoot);
        const auto cathode = [&] (double x) { return inverter.height (inverter.find (D1 (x)), 2).v; }; // against the second grid
        const double begins = root (0, kReach, [&] (double x) { return 0.25 + cathode (x) - x; });
        share = std::clamp (1 - (cathode (begins + 0.1) - cathode (begins - 0.1)) / 0.2, 0.05, 1.0);
        draws = root (-kReach / 4, kReach, [&] (double x) { return cathode (x) - x - p.grid.silent; });

        // A power tube. A grid that is pushed over its cathode loads the inverter.
        const double g = std::atan (p.supply / p.tube.kvb);
        bias = root (-p.supply / 2, 0, [&] (double v) { return p.idle - pentode (p.tube, v, p.supply) * g; });
        const auto current = [&] (double open)
        {
            const double r = kPlate1 + p.stopper;
            return root (0, std::max (0.0, open / r) + p.grid.leak, [&] (double i) { return p.grid.leak * (std::exp (std::min (200.0, (open - i * (r + 1)) / p.grid.thermal)) ) - i; });
        };
        plate = Curve (-8, 1000, 504, [&] (double v) { return std::atan (v / p.tube.kvb); });
        grid = Curve (-140, 60, 1000, current);
        drive = Curve (-140, 60, 1000, [&] (double open) { return pentode (p.tube, open - current (open) * (kPlate1 + p.stopper), p.supply); });
    }
};

/** The speaker as the plates see it: the voice coil's resistance, its half-hearted inductance and the cone's resonance in
    one row, and across it all the transformer's own inductance and capacitance. Stepped by the implicit midpoint rule. */
template <typename V>
class SpeakerLoad
{
public:
    /** What depends on the length of a step. */
    struct Pace
    {
        Pace() = default;
        Pace (double h, double c, double l, double coilR, double edgeR, double edgeL, double coneR, double coneL, double coneC) noexcept
            : gc (2 * c / h), gc2 (2 * coneC / h), z1 (1 / (1 / edgeR + h / (2 * edgeL))), z2 (1 / (1 / coneR + h / (2 * coneL) + gc2)),
              row (1 / (coilR + z1 + z2)), z (1 / (gc + h / (2 * l) + row)), i (h / l), i1 (h / edgeL), i2 (h / coneL) {}
        double gc = 0, gc2 = 0, z1 = 1, z2 = 1, row = 1, z = 1, i = 0, i1 = 0, i2 = 0;
    };
    void clear() noexcept { e_ = i_ = i1_ = i2_ = v2_ = j2_ = held_ = V (0.0); }
    /** Its voltage after this step if no current came. Each mA adds 2 z to that. */
    V open (const Pace& p) noexcept
    {
        j2_ = V (p.gc2) * v2_ - i2_;
        held_ = V (p.z2) * j2_ - V (p.z1) * i1_;
        return V (2 * p.z) * (V (p.gc) * e_ - i_ + held_ * V (p.row)) - e_;
    }
    void finish (const Pace& p, V e) noexcept
    {
        const V middle = (e + e_) * V (0.5), current = (middle - held_) * V (p.row), v2 = (current + j2_) * V (p.z2);
        i1_ = i1_ + V (p.i1 * p.z1) * (current - i1_);
        i2_ = i2_ + V (p.i2) * v2;
        v2_ = v2 + v2 - v2_;
        i_ = i_ + V (p.i) * middle;
        e_ = e;
    }
    /** Calls f with each voltage and current of one and the same of another. */
    template <typename O, typename F> void each (const O& o, F&& f) noexcept
    {
        f (e_, o.e_); f (i_, o.i_); f (i1_, o.i1_); f (i2_, o.i2_); f (v2_, o.v2_); f (j2_, o.j2_); f (held_, o.held_);
    }

private:
    template <typename> friend class SpeakerLoad;
    V e_, i_, i1_, i2_, v2_, j2_, held_;
};

template <typename V>
class PowerStage
{
    using Pair = PairOf<V>;
    using P = typename Pair::Type;      ///< something of both power tubes
    /** What depends on the length of a step. */
    struct Pace { double h = 5.2, stays = 0, was = 0, is = 1; typename SpeakerLoad<V>::Pace load; Network<V, 1, 1> back; };

    struct State
    {
        V in, e, across;                ///< at its grid, at the load, and between the inverter's grids
        V foot, plate, second;          ///< the inverter's foot, and the supply for the plates and for the screens
        V back;                         ///< in the feedback's capacitor
        P out, plates, coupled;         ///< the inverter's plates, the same without their capacitance, and what the capacitors behind them hold
        P steep, height, slope, share, gives; ///< how steep all curves were there, for a guess at the next step. Without feedback: the plates' curve
        SpeakerLoad<V> load;
        Mean<P> mean;
        template <typename O, typename F> void each (const O& o, F&& f) noexcept
        {
            f (in, o.in); f (e, o.e); f (across, o.across); f (steep, o.steep); f (height, o.height); f (slope, o.slope); f (share, o.share); f (gives, o.gives); f (foot, o.foot); f (plate, o.plate); f (second, o.second);
            f (back, o.back); f (out, o.out); f (plates, o.plates); f (coupled, o.coupled); load.each (o.load, f);
        }
    };

public:
    void prepare (const PowerCurves& c, double h) noexcept
    {
        c_ = &c;
        whole_.h = h;
        part_.h = h / kParts;
        const auto& p = c.parts;
        near_ = p.near;
        leaves_ = p.leaves;
        loop_ = p.feedback < 1e5;
        screens_ = p.tube.kg1 / (2 * p.tube.kg2);
        toJack_ = 2 / std::sqrt (p.load * 1000 / 8);
        // Half of the winding stands for all of it.
        const double m = p.load / 4 / 0.008; // times larger than at the jack
        const double w = 2e-6 * tkt::tone::kPi * p.speakerPeakHz, peak = p.speakerPeak * 0.001 * m, coil = peak / (w * p.speakerQ);
        for (Pace* pace : { &whole_, &part_ })
        {
            // exactly right for a voltage that goes from one value to the next in a straight line
            const double x = pace->h / kPlates, stays = std::exp (-x);
            pace->stays = stays;
            pace->was = (1 - stays) / x - stays;
            pace->is = 1 - (1 - stays) / x;
            pace->load = { pace->h, 1.9, 6250, 0.0064 * m, 0.022 * m, 0.6 * m, peak, coil, 1 / (w * w * coil) };
        }
        rest_ = 2 * screens_ * p.idle / std::atan (p.supply / p.tube.kvb);
        presence (0.5, 0);
        sag (0.5, 0);
        clear();
    }
    /** 0 leaves all of the feedback, 1 takes its highs away, so that they come out louder. */
    void presence (double amount, int samples) noexcept
    {
        Plan plan;
        plan.r (0, -1, c_->parts.feedback); // the jack comes in as a current
        plan.r (0, 1, 5 * (1 - amount) + 0.001);
        plan.r (1, -1, 5 * amount + 0.001);
        plan.c (1, -1, 100);
        plan.in (0);
        whole_.back.go (plan.solve (whole_.h), 0, samples);
        part_.back.go (plan.solve (part_.h), 0, samples);
    }
    /** The supply's own resistance. At rest its voltage is the same wherever the knob stands. */
    void sag (double amount, int samples) noexcept { source_.go (1 / (0.015 * std::pow (50.0, amount)), samples); }
    void clear() noexcept
    {
        s_.load.clear();
        whole_.back.clear();
        part_.back.clear();
        s_.in = s_.e = s_.across = s_.foot = s_.back = V (0.0);
        s_.out = s_.plates = s_.coupled = P (0.0);
        s_.plate = s_.second = V (c_->parts.supply);
        stretch_ = V (1.0);
        s_.mean.start (c_->drive, c_->bias);
        s_.steep = s_.height = s_.slope = s_.share = s_.gives = P (0.0);
        if (! loop_) s_.height = P (std::atan (c_->parts.supply / c_->parts.tube.kvb));
    }
    /** The current that the inverter's grid draws when it would stand at `open` without it. `feed` is
        gridFeed()'s, because the cathode follows the grid and takes a part of every step away. */
    V inverterGrid (const GridCurrent& diode, V open, const GridCurrent::Feed& feed) const noexcept
    {
        const V x = open - whole_.back.held() - whole_.back.reach() * V (toJack_ / c_->parts.feedback) * s_.e;
        if (biggest (x) < c_->draws) return V (0.0 - feed.rest);
        // It can only pull the grid down to where it begins to draw.
        return min (diode (x - c_->inverter.height (c_->inverter.find (x), 2), feed), max (x - V (c_->draws), V (0.0)) * V (1 / feed.r));
    }
    /** For the tests: how near an answer must be, in V at the plates. */
    void search (double near) noexcept { near_ = near; }
    /** For inverterGrid(), with so many kilohms in front. What the grid draws at rest already is a part of the bias. */
    GridCurrent::Feed gridFeed (const GridCurrent& diode, double kiloohm) const noexcept
    {
        return diode.resting (GridCurrent::feed (kiloohm, c_->share, c_->parts.grid), -c_->inverter.height (c_->inverter.find (D1 (0.0)), 2).v);
    }
    /** The foot of the cathode resistor, where the grid's 1 M ends, against its rest. It follows the grid, so the grid
        hardly loads what stands in front of it. */
    V foot() const noexcept { return s_.foot; }

    /** One step from the voltage at the inverter's grid to the voltage at the jack, given as its mean over the step.
        Where the tubes switch over, the voltage crosses all it has within a step or two, and points that far apart fold
        what lies above them down into the sound. So wherever it leaves its course, the step is taken again in parts. */
    V operator() (V in, double hurry) noexcept
    {
        whole_.back.slide();
        part_.back.slide();
        const V perSource (source_.next()), half (0.5), last = s_.e;
        stretch_ = stretch_ * (V (2.0) - stretch_ * s_.second * V (1 / c_->parts.supply)); // the reciprocal, one step nearer
        const double off = step (whole_, in, perSource, hurry, false);
        V sum = (last + s_.e) * half;
        if (off > leaves_)
        {
            // Between one and two times the limit both ways are mixed, so that a hair more or less never makes a break.
            const bool both = off < 2 * leaves_;
            const State whole = s_;
            if (both) s_ = spare_;
            const V by = (in - s_.in) * V (1.0 / kParts);
            V parts (0.0);
            for (int i = 0; i < kParts; ++i)
            {
                const V from = s_.e;
                step (part_, s_.in + by, perSource, hurry, true);
                parts = parts + (from + s_.e) * V (0.5 / kParts);
            }
            if (both)
            {
                const double share = off / leaves_ - 1;
                s_.each (whole, [share] (auto& to, const auto& from) { using T = std::remove_reference_t<decltype (to)>; to = from + (to - from) * T (share); });
                s_.mean.x = whole.mean.x + (s_.mean.x - whole.mean.x) * P (share);
                s_.mean.area = c_->drive.area (c_->drive.find (s_.mean.x));
                parts = sum + (parts - sum) * V (share);
            }
            sum = parts;
        }
        return sum * V (toJack_);
    }

private:
    /** Goes one step and says how far the voltage was from its course, in V. Unless it has to go `anyway` it stops when
        that is more than twice the limit, and keeps the old state in spare_ when it is more than the limit. */
    double step (Pace& pace, V in, V perSource, double hurry, bool anyway) noexcept { return loop_ ? step<true> (pace, in, perSource, hurry, anyway) : step<false> (pace, in, perSource, hurry, anyway); }
    /** `kLoop`: whether something comes back from the jack. */
    template <bool kLoop> double step (Pace& pace, V in, V perSource, double hurry, bool anyway) noexcept
    {
        const auto& c = *c_;
        const double h1 = pace.h;
        const V one (1.0), none (0.0), slow (hurry);
        const P is (pace.is), before = P (pace.stays) * s_.out + P (pace.was) * s_.plates;
        pace.back.set (0, s_.back);
        pace.back.step();
        pace.back.add (0, V (toJack_ / c.parts.feedback) * s_.e); // the last one, as good as the middle at these speeds
        const V beta = kLoop ? pace.back.reach() * V (toJack_ / c.parts.feedback) : none, rest = in - pace.back.held();
        const P stretch = Pair::both (stretch_), bias (c.bias);
        const V off = s_.second * V (1 / c.parts.supply) - one, ex (c.parts.tube.ex);
        const P strength = Pair::both (one + off * ex * (one + off * (ex - one) * V (0.5)));
        const P toCoupled (h1 / c.parts.coupling * hurry);
        const V free = s_.load.open (pace.load), r (2 * pace.load.z);
        const P plate = Pair::both (s_.plate), sides = Pair::join (one, V (-1.0)), zero (0.0), half (0.5), under (kUnder / c.parts.tube.kvb);
        const V bends = r * stretch_ * Pair::first (strength) * beta;

        // What voltage at the load fits with itself? It decides how much the plates can pull, and it comes back to the
        // inverter. The higher it is, the more it holds itself down on both ways, so there is one answer, and these are
        // Newton's steps to it. An answer always lies between two voltages that were tried or the ends; a step that
        // would leave them, or a search that takes long, halves the space instead, so it always ends.
        V high = s_.plate * V (8.0), low = none - high, next;
        P out, plates, steep, h, dh, d, current, open, g, lets, pulls, gives;
        Mean<P> mean;
        const auto grids = [&] (V back)
        {
            // The inverter, and 47 pF between its plates with what the next grids add
            const auto s = c.inverter.find (rest - back);
            steep = c.inverter.slopes (s);
            plates = c.inverter.heights (s);
            d = is * steep;
            out = before + is * plates;
            s_.foot = in - rest + back + c.inverter.height (s, 2) * V (c.toFoot) - V (c.footRest);

            // The power tubes' grids. The curve is for one screen voltage, and another one only stretches it.
            open = out - s_.coupled;
            const auto spot = c.drive.find ((bias + open) * stretch);
            h = Curve::height (spot);
            dh = c.drive.slope (spot);
            mean = s_.mean;
            // (nudged below, but by so little that its area stays right)
            current = mean.template go<false> (c.drive, spot, h, dh) * strength;
        };
        // The first guess: as if every curve went on as steep as it was at the last step. That is a plain equation.
        V e;
        if constexpr (kLoop)
        {
            const P grip = s_.share * s_.slope * strength * half, moved = is * s_.steep;
            const P ahead = (bias + before + is * s_.plates + moved * Pair::both (rest - s_.across) - s_.coupled) * stretch - s_.mean.x; // without what comes back
            const P guess = s_.height * strength * s_.share + grip * ahead - s_.gives * sides * Pair::both (s_.e), yields = grip * moved * stretch;
            e = (free + r * (Pair::second (guess) - Pair::first (guess)))
                / (one + r * (Pair::second (s_.gives) + Pair::first (s_.gives)) + r * beta * (Pair::second (yields) - Pair::first (yields)));
        }
        else
        {
            // Nothing comes back, so the grids know all they need, and only the plates still ask.
            grids (none);
            const P eases = current * s_.slope, stands = current * s_.height - eases * sides * Pair::both (s_.e);
            e = (free + r * (Pair::second (stands) - Pair::first (stands))) / (one + r * (Pair::second (eases) + Pair::first (eases)));
        }
        e = max (min (e, high), low);
        double first = 0;
        for (int round = 1; ; ++round)
        {
            if constexpr (kLoop) grids (beta * e);

            // The plates pull at the load from both ends. When the load swings one of them under its cathode it is held
            // as by a diode there. That doesn't depend on the grid, or there could be two answers.
            const P v = plate + sides * Pair::both (e);
            const auto reached = c.plate.find (v);
            g = Curve::height (reached);
            lets = c.plate.slope (reached);
            gives = pick (v, zero, current * lets, under);
            pulls = pick (v, zero, current * g, under * v);
            const P way = max (g, zero) * mean.lean * d;
            const V wrong = e - free - r * (Pair::second (pulls) - Pair::first (pulls));
            const V step = wrong / (one + r * (Pair::second (gives) + Pair::first (gives)) + bends * (Pair::second (way) - Pair::first (way)));
            next = e - step;
            const double size = biggest (abs (wrong));
            if (round == 1)
            {
                first = size;
                if (! anyway && size > leaves_) { if (size >= 2 * leaves_) return first; spare_ = s_; }
            }
            if (size < near_ || round == kRounds) break;
            low = pick (wrong, none, low, e);
            high = pick (wrong, none, e, high);
            const V middle = (low + high) * V (0.5);
            if (round % 4 == 0) next = middle;
            next = pick (next, low, next, middle);
            e = pick (high, next, next, middle);
        }
        const P way = Pair::both (beta * (e - next)), by = d * way; // the last step is so small that everything goes along in a straight line
        e = next;
        const P coupled = toCoupled * open * P (1 / PowerCurves::kLeak);
        s_.coupled = s_.coupled + coupled;
        if (biggest (open) > -c.bias - 0.1 - c.parts.grid.silent) s_.coupled = s_.coupled + toCoupled * c.grid (bias + open);
        s_.out = out + by;
        s_.plates = plates + steep * way;
        s_.mean = mean;
        s_.mean.nudge (by * stretch, h, dh);
        s_.across = rest - beta * e;
        s_.steep = steep;
        s_.height = kLoop ? h + dh * by * stretch : g;
        s_.slope = kLoop ? dh : lets;
        s_.share = max (g, zero);
        s_.gives = gives;
        s_.load.finish (pace.load, e);
        s_.e = e;

        // The supply
        const V toScreens = (s_.plate - s_.second) * V (1 / kChoke);
        s_.plate = max (s_.plate + V (h1 / kReservoir) * slow * ((V (c.parts.supply) - s_.plate) * perSource + V (2 * c.parts.idle) - Pair::first (pulls) - Pair::second (pulls) - toScreens), V (50.0));
        s_.second = max (s_.second + V (h1 / kSecond) * slow * (toScreens - (Pair::first (current) + Pair::second (current)) * V (screens_) + V (rest_)), V (50.0));
        s_.back = pace.back.x (0);
        s_.in = in;
        return first;
    }

public:
    /** One sound becomes two, from here on. */
    template <typename W> void widenFrom (const PowerStage<W>& o) noexcept
    {
        whole_.back.widenFrom (o.whole_.back);
        part_.back.widenFrom (o.part_.back);
        source_ = o.source_;
        widen (o.stretch_, stretch_);
        s_.mean.widenFrom (o.s_.mean);
        s_.each (o.s_, [] (auto& to, const auto& from) { widen (from, to); });
    }

private:
    template <typename> friend class PowerStage;
    static constexpr double kReservoir = 47000, kSecond = 20000, kChoke = 1; ///< nF and kilohms
    static constexpr double kUnder = 200;   ///< mA for each kvb under the cathode
    static constexpr double kPlates = 5.5; ///< microseconds
    static constexpr int kRounds = 200, kParts = 4;

    const PowerCurves* c_ = nullptr;
    double near_ = 0.02, leaves_ = 3;
    bool loop_ = true;                  ///< whether there is feedback
    double toJack_ = 0.1, screens_ = 0.1, rest_ = 0;
    Pace whole_, part_;
    tkt::tone::Ramp source_;
    V stretch_;                         ///< the supply over what the screens have now
    State s_, spare_;
};

} // namespace poljin::drive
