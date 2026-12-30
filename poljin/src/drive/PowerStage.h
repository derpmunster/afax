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
        const auto cathode = [&] (double x) { return inverter.height (inverter.find (D2 (x)), 2).left(); }; // against the second grid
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
inline D2 atanOf (D2 x) noexcept
{
    const D2 a = abs (x), over = pick (a, D2 (1.0), D2 (1.0), D2 (0.0));
    const D2 t = pick (over, D2 (0.5), D2 (1.0) / max (a, D2 (1e-9)), a), u = t * t;
    const D2 p = t * (D2 (0.9998660) + u * (D2 (-0.3302995) + u * (D2 (0.1801410) + u * (D2 (-0.0851330) + u * D2 (0.0208351)))));
    const D2 y = pick (over, D2 (0.5), D2 (1.5707963267949) - p, p);
    return pick (D2 (0.0), x, D2 (0.0) - y, y);
}

/** The speaker as the plates see it: the voice coil's resistance, its half-hearted inductance and the cone's resonance in
    one row, and across it all the transformer's own inductance and capacitance. Stepped by the implicit midpoint rule. */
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
    void clear() noexcept { e_ = i_ = i1_ = i2_ = v2_ = j2_ = held_ = D2 (0.0); }
    /** Its voltage after this step if no current came. */
    D2 open() noexcept
    {
        j2_ = D2 (gc2_) * v2_ - i2_;
        held_ = D2 (z2_) * j2_ - D2 (z1_) * i1_;
        return D2 (2 * z_) * (D2 (gc_) * e_ - i_ + held_ * D2 (row_)) - e_;
    }
    /** What each mA adds to that. */
    double reach() const noexcept { return 2 * z_; }
    void finish (D2 e) noexcept
    {
        const D2 middle = (e + e_) * D2 (0.5), current = (middle - held_) * D2 (row_), v2 = (current + j2_) * D2 (z2_);
        i1_ = i1_ + D2 (l1_ * z1_) * (current - i1_);
        i2_ = i2_ + D2 (l2_) * v2;
        v2_ = v2 + v2 - v2_;
        i_ = i_ + D2 (l_) * middle;
        e_ = e;
    }

private:
    double gc_ = 0, gc2_ = 0, z1_ = 1, z2_ = 1, row_ = 1, z_ = 1, l_ = 0, l1_ = 0, l2_ = 0;
    D2 e_, i_, i1_, i2_, v2_, j2_, held_;
};

class PowerStage
{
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
        back_.go (plan.solve (h_), { 0 }, samples);
    }
    /** The supply's own resistance. At rest its voltage is the same wherever the knob stands. */
    void sag (double amount, int samples) noexcept { source_.go (1 / (0.02 * std::pow (20.0, amount)), samples); }
    void clear() noexcept
    {
        load_.clear();
        back_.clear();
        e_ = before_ = out1_ = out2_ = held1_ = held2_ = D2 (0.0);
        foot_ = D2 (0.0);
        plate_ = second_ = D2 (c_->parts.supply);
        stretch_ = D2 (1.0);
        meanA_.start (c_->drive, c_->bias);
        meanB_.start (c_->drive, c_->bias);
    }
    /** The current that the inverter's grid draws when it would stand at `open` without it. `feed` is made with
        gridShare(), because the cathode follows the grid and takes a part of every step away. */
    D2 inverterGrid (const GridCurrent& diode, D2 open, const GridCurrent::Feed& feed) const noexcept
    {
        const D2 x = open - back_.at (0) - back_.d (0, 0) * D2 (toJack_ / c_->parts.feedback) * e_;
        if (std::max (x.left(), x.right()) < c_->draws) return D2 (0.0);
        return diode (x - c_->inverter.height (c_->inverter.find (x), 2), feed);
    }
    double gridShare() const noexcept { return c_->share; }
    /** The foot of the cathode resistor, where the grid's 1 M ends, against its rest. It follows the grid, so the grid
        hardly loads what stands in front of it. */
    D2 foot() const noexcept { return foot_; }

    /** One step from the voltage at the inverter's grid to the voltage at the jack. */
    D2 operator() (D2 in, double hurry) noexcept
    {
        const auto& c = *c_;
        const D2 one (1.0), none (0.0), slow (hurry), quick (quick_);
        back_.slide();
        back_.step();
        back_.add (0, D2 (toJack_ / c.parts.feedback) * e_); // the last one, as good as the middle at these speeds
        const D2 beta = back_.d (0, 0) * D2 (toJack_ / c.parts.feedback), guess = back_.at (0) + beta * e_;

        // The inverter, and 47 pF between its plates with what the next grids add
        const auto s = c.inverter.find (in - guess);
        const D2 d1 = quick * c.inverter.slope (s, 0), d2 = quick * c.inverter.slope (s, 1);
        out1_ = out1_ + quick * (c.inverter.height (s, 0) - out1_);
        out2_ = out2_ + quick * (c.inverter.height (s, 1) - out2_);
        foot_ = guess + c.inverter.height (s, 2) * D2 (c.toFoot) - D2 (c.footRest);

        // The power tubes' grids. The curve is for one screen voltage, and another one only stretches it.
        stretch_ = stretch_ * (D2 (2.0) - stretch_ * second_ * D2 (1 / c.parts.supply)); // the reciprocal, one step nearer
        const D2 openA = out1_ - held1_, openB = out2_ - held2_, bias (c.bias), ex (c.parts.tube.ex);
        const auto sA = c.drive.find ((bias + openA) * stretch_), sB = c.drive.find ((bias + openB) * stretch_);
        const D2 hA = Curve::height (sA), hB = Curve::height (sB), dA = c.drive.slope (sA), dB = c.drive.slope (sB);
        const D2 off = second_ * D2 (1 / c.parts.supply) - one;
        const D2 strength = one + off * ex * (one + off * (ex - one) * D2 (0.5));
        const D2 a = meanA_ (c.drive, sA, hA, dA) * strength, b = meanB_ (c.drive, sB, hB, dB) * strength;
        const D2 toHeld (h_ / c.parts.coupling * hurry), leak (1 / PowerCurves::kLeak);
        held1_ = held1_ + toHeld * openA * leak;
        held2_ = held2_ + toHeld * openB * leak;
        if (const D2 most = max (openA, openB); std::max (most.left(), most.right()) > -c.bias - 0.5)
        {
            held1_ = held1_ + toHeld * c.grid (bias + openA);
            held2_ = held2_ + toHeld * c.grid (bias + openB);
        }

        // The plates pull at the load from both ends, and what they reach decides how much they can pull. Up to where
        // a plate meets its cathode the curve only gets steeper, so from there Newton's steps can't jump about.
        const D2 open = load_.open(), r (load_.reach()), k (c.parts.tube.kvb), kk = k * k, perK (1 / c.parts.tube.kvb);
        const D2 floor = none - plate_, last = e_;
        D2 e = max (min (e_ + e_ - before_, plate_), floor), gA, gB, stiff;
        for (int i = 0; i < 4; ++i)
        {
            const D2 pA = plate_ + e, pB = plate_ - e;
            gA = atanOf (pA * perK);
            gB = atanOf (pB * perK);
            stiff = one + r * k * (b / (kk + pB * pB) + a / (kk + pA * pA));
            const D2 next = max (min (e - (e - open - r * (b * gB - a * gA)) / stiff, plate_), floor), moved = abs (next - e);
            e = next;
            if (std::max (moved.left(), moved.right()) < 0.5) break;
        }

        // The feedback was a guess. How the whole chain gives way is known, so one step puts it right.
        const D2 way = r / stiff * strength * stretch_;
        const D2 loop = max (way * (gB * meanB_.lean * d2 - gA * meanA_.lean * d1) * beta, none);
        e = (e + loop * last) / (one + loop);
        const D2 dx = beta * (last - e), by1 = d1 * dx, by2 = d2 * dx;
        out1_ = out1_ + by1;
        out2_ = out2_ + by2;
        meanA_.nudge (by1 * stretch_, hA, dA);
        meanB_.nudge (by2 * stretch_, hB, dB);
        load_.finish (e);
        before_ = last;
        e_ = e;

        // The supply
        const D2 perSource (source_.next()), toScreens = (plate_ - second_) * D2 (1 / kChoke);
        plate_ = max (plate_ + D2 (h_ / kReservoir) * slow * ((D2 (c.parts.supply) - plate_) * perSource + D2 (2 * c.parts.idle) - a * gA - b * gB - toScreens), D2 (50.0));
        second_ = max (second_ + D2 (h_ / kSecond) * slow * (toScreens - (a + b) * D2 (screens_) + D2 (rest_)), D2 (50.0));
        return e_ * D2 (toJack_);
    }

private:
    static constexpr double kReservoir = 47000, kSecond = 20000, kChoke = 1; ///< nF and kilohms
    static constexpr double kPlates = 5.5; ///< microseconds

    const PowerCurves* c_ = nullptr;
    double h_ = 5.2, toJack_ = 0.1, screens_ = 0.1, quick_ = 1, rest_ = 0;
    SpeakerLoad load_;
    Network<1, 1, 1> back_;
    tkt::tone::Ramp source_;
    Mean meanA_, meanB_;
    D2 e_, before_, stretch_, out1_, out2_, held1_, held2_, foot_, plate_, second_;
};

} // namespace poljin::drive
