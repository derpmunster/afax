#pragma once
#include "Tubes.h"
#include <tone/Filters.h>

/** From the grid of the phase inverter to the speaker jack, for two tubes that push and pull. */
namespace poljin::drive {

struct PowerParts
{
    TubeKind inverter, tube;
    double inverterSupply, inverterTail;       ///< V, and kilohms from the cathodes' own 470 ohms to ground
    double coupling;                           ///< nF to each power tube's grid
    double stopper;                            ///< kilohms
    double supply, idle;                       ///< V, and mA in each tube at rest
    double load;                               ///< kilohms from plate to plate with 8 ohms at the jack
    double speakerPeakHz, speakerPeak, speakerQ;
    double feedback;                           ///< kilohms from the jack to the presence network
};

/** What is worked out once for each kind of amp. */
struct PowerCurves
{
    static constexpr double kPlate1 = 82, kPlate2 = 100, kLeak = 220, kCathode = 0.47;
    PowerParts parts;
    double bias = 0, toFoot = 0, footRest = 0;
    double draws = 0;                          ///< under this difference the inverter's grid draws nothing
    double share = 0.5;                        ///< of a step of the inverter's grid that its cathode doesn't follow, where grid current begins
    Curves<3> inverter;                        ///< its first plate, second plate and cathode, against the difference between its grids
    Curve drive, grid;                         ///< of a power tube, against its open grid voltage; the plate's own part comes on top

    explicit PowerCurves (const PowerParts& p) : parts (p)
    {
        // The inverter: two triodes that share a cathode, each with its plate resistor and the next grid's 220 k.
        const auto one = [&] (double vg, double vc, double open, double load) { return root (0, std::max (1e-9, (open - vc) / load), [&] (double i) { return triode (p.inverter, vg - vc, open - vc - i * load) - i; }); };
        struct At { double vc, i1, i2; };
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
        draws = root (0, kReach, [&] (double x) { return cathode (x) - x - 0.4; });

        // A power tube. A grid that is pushed over its cathode loads the inverter.
        const double g = std::atan (p.supply / p.tube.kvb);
        bias = root (-p.supply / 2, 0, [&] (double v) { return p.idle - pentode (p.tube, v, p.supply) * g; });
        const auto current = [&] (double open)
        {
            const double r = kPlate1 + p.stopper;
            return root (0, std::max (1e-9, open / r), [&] (double i) { return 1e-6 * (std::exp (std::min (200.0, (open - i * (r + 1)) / GridCurrent::kThermal)) ) - i; });
        };
        grid = Curve (-140, 60, 1000, current);
        drive = Curve (-140, 60, 1000, [&] (double open) { return pentode (p.tube, open - current (open) * (kPlate1 + p.stopper), p.supply); });
    }
};

/** A fast arctangent, right to 0.00001. */
template <typename V> V atanOf (V x) noexcept
{
    const V a = abs (x), over = pick (a, V (1.0), V (1.0), V (0.0));
    const V t = pick (over, V (0.5), V (1.0) / max (a, V (1e-9)), a), u = t * t;
    const V p = t * (V (0.9998660) + u * (V (-0.3302995) + u * (V (0.1801410) + u * (V (-0.0851330) + u * V (0.0208351)))));
    const V y = pick (over, V (0.5), V (1.5707963267949) - p, p);
    return pick (V (0.0), x, V (0.0) - y, y);
}

/** The speaker as the plates see it: the voice coil's resistance, its half-hearted inductance and the cone's resonance in
    one row, and across it all the transformer's own inductance and capacitance. Stepped by the implicit midpoint rule. */
template <typename V>
class SpeakerLoad
{
public:
    void prepare (double h, double c, double l, double coilR, double edgeR, double edgeL, double coneR, double coneL, double coneC) noexcept
    {
        gc_ = 2 * c / h;
        gc2_ = 2 * coneC / h;
        z1_ = 1 / (1 / edgeR + h / (2 * edgeL));
        z2_ = 1 / (1 / coneR + h / (2 * coneL) + gc2_);
        row_ = 1 / (coilR + z1_ + z2_);
        z_ = 1 / (gc_ + h / (2 * l) + row_);
        l_ = h / l;
        l1_ = h / edgeL;
        l2_ = h / coneL;
        clear();
    }
    void clear() noexcept { e_ = i_ = i1_ = i2_ = v2_ = j2_ = held_ = V (0.0); }
    /** Its voltage after this step if no current came. */
    V open() noexcept
    {
        j2_ = V (gc2_) * v2_ - i2_;
        held_ = V (z2_) * j2_ - V (z1_) * i1_;
        return V (2 * z_) * (V (gc_) * e_ - i_ + held_ * V (row_)) - e_;
    }
    /** What each mA adds to that. */
    double reach() const noexcept { return 2 * z_; }
    void finish (V e) noexcept
    {
        const V middle = (e + e_) * V (0.5), current = (middle - held_) * V (row_), v2 = (current + j2_) * V (z2_);
        i1_ = i1_ + V (l1_ * z1_) * (current - i1_);
        i2_ = i2_ + V (l2_) * v2;
        v2_ = v2 + v2 - v2_;
        i_ = i_ + V (l_) * middle;
        e_ = e;
    }
    template <typename W> void widenFrom (const SpeakerLoad<W>& o) noexcept
    {
        widen (o.e_, e_); widen (o.i_, i_); widen (o.i1_, i1_); widen (o.i2_, i2_); widen (o.v2_, v2_); widen (o.j2_, j2_); widen (o.held_, held_);
    }

private:
    template <typename> friend class SpeakerLoad;
    double gc_ = 0, gc2_ = 0, z1_ = 1, z2_ = 1, row_ = 1, z_ = 1, l_ = 0, l1_ = 0, l2_ = 0;
    V e_, i_, i1_, i2_, v2_, j2_, held_;
};

template <typename V>
class PowerStage
{
    using Pair = PairOf<V>;
    using P = typename Pair::Type;      ///< something of both power tubes

public:
    void prepare (const PowerCurves& c, double h) noexcept
    {
        c_ = &c;
        h_ = h;
        quick_ = h / (h + kPlates);
        const auto& p = c.parts;
        screens_ = p.tube.kg1 / (2 * p.tube.kg2);
        toJack_ = 2 / std::sqrt (p.load * 1000 / 8);
        // Half of the winding stands for all of it.
        const double m = p.load / 4 / 0.008; // times larger than at the jack
        const double w = 2e-6 * tkt::tone::kPi * p.speakerPeakHz, peak = p.speakerPeak * 0.001 * m, coil = peak / (w * p.speakerQ);
        load_.prepare (h, 1.9, 6250, 0.0064 * m, 0.022 * m, 0.6 * m, peak, coil, 1 / (w * w * coil));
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
        back_.go (plan.solve (h_), 0, samples);
    }
    /** The supply's own resistance. At rest its voltage is the same wherever the knob stands. */
    void sag (double amount, int samples) noexcept { source_.go (1 / (0.015 * std::pow (50.0, amount)), samples); }
    void clear() noexcept
    {
        load_.clear();
        back_.clear();
        e_ = before_ = foot_ = V (0.0);
        out_ = coupled_ = P (0.0);
        plate_ = second_ = V (c_->parts.supply);
        stretch_ = V (1.0);
        mean_.start (c_->drive, c_->bias);
    }
    /** The current that the inverter's grid draws when it would stand at `open` without it. `feed` is made with
        gridShare(), because the cathode follows the grid and takes a part of every step away. */
    V inverterGrid (const GridCurrent& diode, V open, const GridCurrent::Feed& feed) const noexcept
    {
        const V x = open - back_.held() - back_.reach() * V (toJack_ / c_->parts.feedback) * e_;
        if (biggest (x) < c_->draws) return V (0.0);
        // It can only pull the grid down to where it begins to draw.
        return min (diode (x - c_->inverter.height (c_->inverter.find (x), 2), feed), max (x - V (c_->draws), V (0.0)) * V (1 / feed.r));
    }
    double gridShare() const noexcept { return c_->share; }
    /** The foot of the cathode resistor, where the grid's 1 M ends, against its rest. It follows the grid, so the grid
        hardly loads what stands in front of it. */
    V foot() const noexcept { return foot_; }

    /** One step from the voltage at the inverter's grid to the voltage at the jack. */
    V operator() (V in, double hurry) noexcept
    {
        const auto& c = *c_;
        const V one (1.0), none (0.0), slow (hurry);
        const P quick (quick_), full (1.0);
        back_.slide();
        back_.step();
        back_.add (0, V (toJack_ / c.parts.feedback) * e_); // the last one, as good as the middle at these speeds
        const V beta = back_.reach() * V (toJack_ / c.parts.feedback), rest = in - back_.held();
        stretch_ = stretch_ * (V (2.0) - stretch_ * second_ * V (1 / c.parts.supply)); // the reciprocal, one step nearer
        const P stretch = Pair::both (stretch_), bias (c.bias);
        const V off = second_ * V (1 / c.parts.supply) - one, ex (c.parts.tube.ex);
        const P strength = Pair::both (one + off * ex * (one + off * (ex - one) * V (0.5)));
        const P toCoupled (h_ / c.parts.coupling * hurry);
        const V free = load_.open(), r (load_.reach()), k (c.parts.tube.kvb), floor = none - plate_, last = e_;
        const P kk = Pair::both (k * k), perK (1 / c.parts.tube.kvb), plate = Pair::both (plate_), sides = Pair::join (one, V (-1.0));
        const auto inside = [&] (V x) { return max (min (x, plate_), floor); }; // no plate goes under its cathode

        // What comes back from the jack depends on what goes there. It is guessed, and how the whole chain gives way is
        // known, so one step puts it right; after a large step it all goes round again.
        V back = last, e = inside (e_ + e_ - before_), low = floor, high = plate_;
        P out, h, dh, d, current, open, g, by;
        Mean<P> mean;
        for (int round = 0; ; ++round)
        {
            // The inverter, and 47 pF between its plates with what the next grids add
            const auto s = c.inverter.find (rest - beta * back);
            d = quick * c.inverter.slopes (s);
            out = out_ + quick * (c.inverter.heights (s) - out_);
            foot_ = in - rest + beta * back + c.inverter.height (s, 2) * V (c.toFoot) - V (c.footRest);

            // The power tubes' grids. The curve is for one screen voltage, and another one only stretches it.
            open = out - coupled_;
            const auto spot = c.drive.find ((bias + open) * stretch);
            h = Curve::height (spot);
            dh = c.drive.slope (spot);
            mean = mean_;
            current = mean (c.drive, spot, h, dh) * strength;

            // The plates pull at the load from both ends, and what they reach decides how much they can pull. Mostly one
            // of Newton's steps does. Near a corner the curve's bend goes into the step too (Halley), or it would creep.
            V stiff;
            for (int i = 0; i < 6; ++i)
            {
                const P v = plate + sides * Pair::both (e);
                g = atanOf (v * perK);
                const P over = full / (kk + v * v), gives = current * over, pulls = current * g;
                stiff = one + r * k * (Pair::second (gives) + Pair::first (gives));
                const V wrong = e - free - r * (Pair::second (pulls) - Pair::first (pulls));
                V step = wrong / stiff;
                const bool far = biggest (abs (step)) > 0.5;
                if (far)
                {
                    const P bends = gives * over * v;
                    const V bend = V (2.0) * r * k * (Pair::second (bends) - Pair::first (bends));
                    step = wrong / max (stiff - step * bend * V (0.5), stiff * V (0.3));
                }
                const V next = inside (e - step), moved = abs (next - e);
                e = next;
                if (! far || biggest (moved) < 3) break;
            }

            const P way = g * mean.lean * d;
            const V loop = max (r / stiff * Pair::first (strength) * stretch_ * (Pair::second (way) - Pair::first (way)) * beta, none);
            low = pick (e, back, back, low);    // the more comes back, the less goes out: so the answer lies between
            high = pick (e, back, high, back);
            V next = (e + loop * back) / (one + loop);
            const V miss = abs (next - back) * beta;
            if (round >= kRounds || biggest (miss) < 0.2)
            {
                e = next;
                by = d * Pair::both (beta * (back - e));
                break;
            }
            next = pick (next, low, next, (low + high) * V (0.5));
            back = pick (high, next, next, (low + high) * V (0.5));
        }
        const P coupled = toCoupled * open * P (1 / PowerCurves::kLeak);
        coupled_ = coupled_ + coupled;
        if (biggest (open) > -c.bias - 0.5) coupled_ = coupled_ + toCoupled * c.grid (bias + open);
        out_ = out + by;
        mean_ = mean;
        mean_.nudge (by * stretch, h, dh);
        load_.finish (e);
        before_ = last;
        e_ = e;

        // The supply
        const V perSource (source_.next()), toScreens = (plate_ - second_) * V (1 / kChoke);
        const P pulls = current * g;
        plate_ = max (plate_ + V (h_ / kReservoir) * slow * ((V (c.parts.supply) - plate_) * perSource + V (2 * c.parts.idle) - Pair::first (pulls) - Pair::second (pulls) - toScreens), V (50.0));
        second_ = max (second_ + V (h_ / kSecond) * slow * (toScreens - (Pair::first (current) + Pair::second (current)) * V (screens_) + V (rest_)), V (50.0));
        return e_ * V (toJack_);
    }

    /** One sound becomes two, from here on. */
    template <typename W> void widenFrom (const PowerStage<W>& o) noexcept
    {
        load_.widenFrom (o.load_);
        back_.widenFrom (o.back_);
        source_ = o.source_;
        mean_.widenFrom (o.mean_);
        widen (o.e_, e_); widen (o.before_, before_); widen (o.stretch_, stretch_); widen (o.foot_, foot_);
        widen (o.plate_, plate_); widen (o.second_, second_); widen (o.out_, out_); widen (o.coupled_, coupled_);
    }

private:
    template <typename> friend class PowerStage;
    static constexpr double kReservoir = 47000, kSecond = 20000, kChoke = 1; ///< nF and kilohms
    static constexpr double kPlates = 5.5; ///< microseconds
    static constexpr int kRounds = 6;

    const PowerCurves* c_ = nullptr;
    double h_ = 5.2, toJack_ = 0.1, screens_ = 0.1, quick_ = 1, rest_ = 0;
    SpeakerLoad<V> load_;
    Network<V, 1, 1> back_;
    tkt::tone::Ramp source_;
    Mean<P> mean_;
    V e_, before_, stretch_, foot_, plate_, second_;
    P out_, coupled_;                   ///< the inverter's plates, and what the capacitors behind them hold
};

} // namespace poljin::drive
