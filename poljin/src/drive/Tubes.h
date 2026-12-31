#pragma once
#include "Network.h"
#include <cstddef>
#include <vector>

/** Tubes by Norman Koren's equations ("Improved vacuum tube models for SPICE simulations", 1996) with his published
    numbers. The curves are worked out once and kept as tables of cubics. */
namespace poljin::drive {

struct TubeKind { double mu, ex, kg1, kp, kvb, kg2 = 1; };
// 12AX7, 6L6GC and 6550: compared with table 1 of that article. 12AT7 and EL34: from his library, not compared.
inline constexpr TubeKind k12AX7 { 100, 1.4, 1060, 600, 300 };
inline constexpr TubeKind k12AT7 { 60, 1.35, 460, 300, 300 };
inline constexpr TubeKind k6L6GC { 8.7, 1.35, 1460, 48, 12, 4500 };
inline constexpr TubeKind kEL34 { 11, 1.35, 650, 60, 24, 4200 };
inline constexpr TubeKind k6550 { 7.9, 1.35, 890, 60, 24, 4800 };
inline constexpr TubeKind kEL84 { 21.29, 1.24, 401.7, 111.04, 17.9, 1155 }; ///< fitted by others to his equations. Against a maker's data sheet at 250 V, 250 V, -7.3 V: 51 mA (48), 11.8 mA/V (11.3); kg2 is set by its 5.5 mA of the screen

inline double softPlus (double x) noexcept { return x > 40 ? x : std::log1p (std::exp (x)); }
/** Plate current in mA. */
inline double triode (const TubeKind& t, double vgk, double vpk) noexcept
{
    if (vpk <= 0) return 0;
    const double e = vpk / t.kp * softPlus (t.kp * (1 / t.mu + vgk / std::sqrt (t.kvb + vpk * vpk)));
    return 2000 * std::pow (e, t.ex) / t.kg1;
}
/** Plate current of a pentode in mA before the plate's own part, which is atan (vpk / kvb). */
inline double pentode (const TubeKind& t, double vgk, double vg2) noexcept
{
    return 2000 * std::pow (vg2 / t.kp * softPlus (t.kp * (1 / t.mu + vgk / vg2)), t.ex) / t.kg1;
}
inline double screen (const TubeKind& t, double vgk, double vg2) noexcept { return 1000 * std::pow (std::max (0.0, vg2 / t.mu + vgk), t.ex) / t.kg2; }

/** Where a falling f crosses zero between lo and hi. */
template <typename F>
double root (double lo, double hi, F&& f)
{
    double a = f (lo), b = f (hi);
    if (a <= 0) return lo;
    if (b >= 0) return hi;
    for (int i = 0; i < 100 && hi - lo > 1e-12 * (1 + std::abs (lo)); ++i)
    {
        // False position, Illinois; every third step halves, so that it always ends.
        double x = i % 3 == 2 ? 0.5 * (lo + hi) : lo + (hi - lo) * a / (a - b);
        if (! (x > lo && x < hi)) x = 0.5 * (lo + hi);
        const double y = f (x);
        if (y == 0) return x;
        if (y > 0) { lo = x; a = y; b *= 0.5; } else { hi = x; b = y; a *= 0.5; }
        if (i % 3 == 2) { a = f (lo); b = f (hi); }
    }
    return 0.5 * (lo + hi);
}

//==============================================================================
/** A smooth curve in equal cells, with its slope and the area under it. Flat outside. */
class Curve
{
public:
    Curve() = default;
    template <typename F>
    Curve (double from, double to, int cells, F&& f) : from_ (from), to_ (to - 1e-9 * (to - from)), width_ ((to - from) / cells), perWidth_ (cells / (to - from))
    {
        std::vector<double> y (static_cast<std::size_t> (cells) + 5);
        for (int i = -2; i <= cells + 2; ++i) y[static_cast<std::size_t> (i + 2)] = f (from + width_ * std::clamp (i, 0, cells));
        cells_.resize (static_cast<std::size_t> (cells));
        const auto slope = [&] (std::size_t i) { return (8 * (y[i + 1] - y[i - 1]) - (y[i + 2] - y[i - 2])) / 12; };
        double area = 0;
        for (std::size_t i = 0; i < cells_.size(); ++i)
        {
            const double p = y[i + 2], q = y[i + 3], s = slope (i + 2), t = slope (std::min (i + 3, y.size() - 3));
            cells_[i] = { area, p, s, 3 * (q - p) - 2 * s - t, 2 * (p - q) + s + t };
            area += width_ * (p + cells_[i].c1 / 2 + cells_[i].c2 / 3 + cells_[i].c3 / 4);
        }
    }

    /** A point on the curve, ready for its height, slope and area. */
    template <typename V> struct Spot { V x, t, area, c0, c1, c2, c3; };
    template <typename V> V inside (V at) const noexcept { return max (min (at, V (to_)), V (from_)); }
    Spot<D1> find (D1 at) const noexcept
    {
        const double x = inside (at).v, u = (x - from_) * perWidth_;
        const int i = static_cast<int> (u);
        const Cell& a = cells_[static_cast<std::size_t> (i)];
        return { x, u - i, a.area, a.c0, a.c1, a.c2, a.c3 };
    }
    Spot<D2> find (D2 at) const noexcept
    {
        const D2 x = inside (at), u = (x - D2 (from_)) * D2 (perWidth_);
        const auto i = whole (u);
        const Cell &a = cells_[static_cast<std::size_t> (i.l)], &b = cells_[static_cast<std::size_t> (i.r)];
        return { x, u - i.back, D2 (a.area, b.area), D2 (a.c0, b.c0), D2 (a.c1, b.c1), D2 (a.c2, b.c2), D2 (a.c3, b.c3) };
    }
    Spot<D4> find (const D4& at) const noexcept
    {
        const auto p = find (at.a), q = find (at.b);
        return { { p.x, q.x }, { p.t, q.t }, { p.area, q.area }, { p.c0, q.c0 }, { p.c1, q.c1 }, { p.c2, q.c2 }, { p.c3, q.c3 } };
    }
    template <typename V> static V height (const Spot<V>& s) noexcept { return (s.c0 + s.t * s.c1) + s.t * s.t * (s.c2 + s.t * s.c3); }
    template <typename V> V slope (const Spot<V>& s) const noexcept { return ((s.c1 + (s.t + s.t) * s.c2) + s.t * s.t * (V (3.0) * s.c3)) * V (perWidth_); }
    template <typename V> V area (const Spot<V>& s) const noexcept
    {
        return s.area + (V (width_) * s.t) * ((s.c0 + (s.t * V (0.5)) * s.c1) + (s.t * s.t) * (s.c2 * V (1.0 / 3) + (s.t * V (0.25)) * s.c3));
    }
    template <typename V> V operator() (V x) const noexcept { return height (find (x)); }

private:
    struct Cell { double area, c0, c1, c2, c3; };
    double from_ = 0, to_ = 1, width_ = 1, perWidth_ = 1;
    std::vector<Cell> cells_;
};

/** Several curves over the same cells, for one look-up. */
template <std::size_t K>
class Curves
{
public:
    Curves() = default;
    template <typename F>
    Curves (double from, double to, int cells, F&& f) : from_ (from), to_ (to - 1e-9 * (to - from)), perWidth_ (cells / (to - from)), cells_ (static_cast<std::size_t> (cells))
    {
        const double width = 1 / perWidth_;
        for (std::size_t k = 0; k < K; ++k)
        {
            const auto y = [&] (int i) { return f (k, from + width * std::clamp (i, 0, cells)); };
            const auto slope = [&] (int i) { return (8 * (y (i + 1) - y (i - 1)) - (y (i + 2) - y (i - 2))) / 12; };
            for (int i = 0; i < cells; ++i)
            {
                const double p = y (i), q = y (i + 1), s = slope (i), t = slope (i + 1);
                auto& cell = cells_[static_cast<std::size_t> (i)];
                cell[0][k] = p; cell[1][k] = s; cell[2][k] = 3 * (q - p) - 2 * s - t; cell[3][k] = 2 * (p - q) + s + t;
            }
        }
    }
    using Cell = std::array<std::array<double, K>, 4>;
    /** Which cells: one for each sound. */
    template <typename V> struct Spot { V t; const Cell *l, *r; };
    Spot<D1> find (D1 at) const noexcept
    {
        const double u = (max (min (at, D1 (to_)), D1 (from_)).v - from_) * perWidth_;
        const int i = static_cast<int> (u);
        return { u - i, &cells_[static_cast<std::size_t> (i)], nullptr };
    }
    Spot<D2> find (D2 at) const noexcept
    {
        const D2 u = (max (min (at, D2 (to_)), D2 (from_)) - D2 (from_)) * D2 (perWidth_);
        const auto i = whole (u);
        return { u - i.back, &cells_[static_cast<std::size_t> (i.l)], &cells_[static_cast<std::size_t> (i.r)] };
    }
    template <typename V> static V height (const Spot<V>& s, std::size_t k) noexcept { return (part (s, k, 0) + s.t * part (s, k, 1)) + s.t * s.t * (part (s, k, 2) + s.t * part (s, k, 3)); }
    template <typename V> V slope (const Spot<V>& s, std::size_t k) const noexcept { return (part (s, k, 1) + s.t * (V (2.0) * part (s, k, 2) + s.t * V (3.0) * part (s, k, 3))) * V (perWidth_); }
    /** The first two curves beside each other. */
    template <typename V> static auto heights (const Spot<V>& s) noexcept
    {
        const auto t = PairOf<V>::both (s.t);
        return (parts (s, 0) + t * parts (s, 1)) + t * t * (parts (s, 2) + t * parts (s, 3));
    }
    template <typename V> auto slopes (const Spot<V>& s) const noexcept
    {
        using P = typename PairOf<V>::Type;
        const auto t = PairOf<V>::both (s.t);
        return ((parts (s, 1) + (t + t) * parts (s, 2)) + t * t * (P (3.0) * parts (s, 3))) * P (perWidth_);
    }

private:
    static D2 parts (const Spot<D1>& s, std::size_t c) noexcept { return D2 ((*s.l)[c][0], (*s.l)[c][1]); }
    static D4 parts (const Spot<D2>& s, std::size_t c) noexcept { return { part (s, 0, c), part (s, 1, c) }; }
    static D1 part (const Spot<D1>& s, std::size_t k, std::size_t c) noexcept { return (*s.l)[c][k]; }
    static D2 part (const Spot<D2>& s, std::size_t k, std::size_t c) noexcept { return D2 ((*s.l)[c][k], (*s.r)[c][k]); }
    double from_ = 0, to_ = 1, perWidth_ = 1;
    std::vector<Cell> cells_;
};

/** The mean of a curve on the way from the last sample's point to this one's, which keeps false tones out (antiderivative
    anti-aliasing of the first order). It is just what a capacitor behind the tube wants to know about its current. */
template <typename V>
struct Mean
{
    V x, area, y;          ///< the last point, the curve's area up to there and its height
    V lean;                ///< how much the mean gives way when this sample's point is moved
    void start (const Curve& c, double at) noexcept { const auto s = c.find (V (at)); x = s.x; area = c.area (s); y = Curve::height (s); lean = V (0.0); }
    /** `nudged`: the last point may have been moved. */
    template <bool nudged = true> V go (const Curve& c, const Curve::Spot<V>& s, V height, V slope) noexcept
    {
        const V now = c.area (s), step = s.x - x, half = slope * V (0.5);
        const V small = pick (V (2e-3), abs (step), V (1.0), V (0.0)), over = V (1.0) / (step + small);
        // All these curves only rise, so the mean lies between both ends. Without that, what is a hair wrong in the area
        // of a point that was nudged becomes a spike when the next point falls close to it.
        V mean = pick (small, V (0.5), height - step * half, (now - area) * over);
        if constexpr (nudged) mean = max (min (mean, max (y, height)), min (y, height));
        lean = pick (small, V (0.5), half, (height - mean) * over);
        x = s.x;
        area = now;
        y = height;
        return mean;
    }
    V operator() (const Curve& c, const Curve::Spot<V>& s, V height, V slope) noexcept { return go (c, s, height, slope); }
    /** For the next sample: the point turned out to lie a little further. */
    void nudge (V by, V height, V slope) noexcept { x = x + by; area = area + by * (height + by * slope * V (0.5)); y = height + by * slope; }
    template <typename W> void widenFrom (const Mean<W>& o) noexcept { widen (o.x, x); widen (o.area, area); widen (o.y, y); widen (o.lean, lean); }
};

//==============================================================================
/** How a grid begins to draw: V for each factor e, kilohms of its own, mA at 0 V, how far under its cathode nothing is left of it
    and the logarithm under which it isn't worked out. What is left there is taken off everywhere, or it would be a step. */
struct GridKind { double thermal, own, leak, silent, from; };
/** A diode of 1 nA behind 2 kilohms, as in Koren's circuits: at room temperature, so it begins within a tenth of a volt. */
inline constexpr GridKind kColdGrid { 0.025852, 2, 1e-6, 0.4, -14 };
/** As measured. The electrons come from a cathode of about 1100 K, so the current grows by e for each 0.1 V and not for each
    0.026 V. Slope and size are about those of a measured 12AX7 in Dempwolf and Zoelzer, "A physically-motivated triode model for circuit
    simulations", DAFx 2011 (the RSD-1: 9.9 for each volt, 6.2e-4, 1.314: 19 uA at 0 V and 250 uA at 0.5 V). Those numbers are from memory, only the paper's abstract was at hand. */
inline constexpr GridKind kWarmGrid { 0.101, 1, 0.019, 1.8, -8 };

/** Grid current: a diode behind its own resistance, fed through a resistance. With one
    resistance in the row it has an exact answer, y + ln y = z (Wright's omega), and the resistance only moves z. */
class GridCurrent
{
public:
    static constexpr double kThermal = 0.025852, kOwn = 2.0, kLeak = 1e-6;
    /** What depends on the resistance outside, in kilohms. */
    struct Feed { double r = 1, shift = 0, scale = 0, per = 1 / kThermal, rest = 0, from = kFrom, all = 0; }; ///< all: `rest` and what is left at `from`
    /** `share`: how much of the grid's fall is a fall against its cathode. */
    static Feed feed (double kiloohm, double share = 1, const GridKind& k = kColdGrid) noexcept
    {
        const double all = kiloohm * share + k.own, scale = k.thermal / all;
        return { kiloohm, std::log (all * k.leak / k.thermal), scale, 1 / k.thermal, 0, k.from, k.from > kFrom ? std::exp (k.from) * scale : 0 };
    }
    /** The same for a grid that already draws a little `at` rest, in V against its cathode. That part belongs to the bias. */
    Feed feed (double kiloohm, const GridKind& k, double at) const noexcept
    {
        Feed f = feed (kiloohm, 1, k);
        return resting (f, at);
    }

    GridCurrent() : cells_ (static_cast<std::size_t> (kFine + kCoarse))
    {
        const auto omega = [] (double z)
        {
            double y = z > 1 ? z - std::log (z) : std::exp (std::min (z, 0.0)) / (1 + std::exp (std::min (z, 0.0)));
            for (int i = 0; i < 30; ++i) { y = std::max (1e-300, y); y -= y * (y + std::log (y) - z) / (1 + y); }
            return y;
        };
        for (int i = 0; i < kFine + kCoarse; ++i)
        {
            const bool fine = i < kFine;
            const double width = fine ? 1 / kPer : kWide, z = fine ? kFrom + i * width : kKnee + (i - kFine) * width;
            const double p = i == 0 ? 0 : omega (z), q = omega (z + width), s = i == 0 ? 0 : width * p / (1 + p), t = width * q / (1 + q);
            cells_[static_cast<std::size_t> (i)] = { p, s, 3 * (q - p) - 2 * s - t, 2 * (p - q) + s + t };
        }
    }
    /** The current in mA when `open` is what the grid would have against the cathode without it. */
    Feed resting (Feed f, double at) const noexcept { f.rest = std::max (0.0, (*this) (D1 (at), f).v); f.all += f.rest; return f; }
    template <typename V> V operator() (V open, const Feed& f) const noexcept
    {
        const V z = open * V (f.per) + V (f.shift);
        if (biggest (z) < f.from) return V (0.0 - f.rest);
        return max (omega (z) * V (f.scale) - V (f.all), V (0.0 - f.rest)); // one of two sounds may lie under it
    }
    /** The y of y + ln y = z. */
    D1 omega (D1 z) const noexcept { return one (z.v); }
    D2 omega (D2 z) const noexcept { return { one (z.left()), one (z.right()) }; }

private:
    static constexpr double kFrom = -14, kPer = 4, kKnee = 34, kWide = 10;
    static constexpr int kFine = 192, kCoarse = 800;
    struct Cell { double c0, c1, c2, c3; };
    double one (double z) const noexcept
    {
        z = std::clamp (z, kFrom, kKnee + kWide * (kCoarse - 1));
        const double u = z < kKnee ? (z - kFrom) * kPer : kFine + (z - kKnee) / kWide;
        const int i = static_cast<int> (u);
        const auto& c = cells_[static_cast<std::size_t> (i)];
        const double t = u - i;
        return c.c0 + t * (c.c1 + t * (c.c2 + t * c.c3));
    }
    std::vector<Cell> cells_;
};

//==============================================================================
/** A triode with its cathode on a resistor and a capacitor, and its plate on a resistor to the supply.

    `load` is about what the plate sees; Stage puts the difference right.
    In Koren's tube the plate acts like the grid, only mu times weaker, unless the tube is nearly shut or wide open, so
    one curve does for all plate voltages. */
struct StageCurves
{
    double rk, idle = 0, cathode = 0, load;
    Curve current;
    /** `bare`: no capacitor beside the cathode's resistor. The curve then holds what that takes away, and `cathode` is the
        voltage at rest. */
    StageCurves (const TubeKind& t, double supply, double rp, double rkIn, double loadIn, bool bare = false) : rk (rkIn), load (loadIn)
    {
        idle = root (0, supply / rp, [&] (double i) { return triode (t, -i * rk, supply - i * (rp + rk)) - i; });
        cathode = idle * rk;
        const double open = supply - idle * rp + idle * load - cathode;
        if (bare) current = Curve (-30, 60, 1440, [&] (double x) { return root (0, open / (load + rk), [&] (double i) { return triode (t, x + cathode - i * rk, open + cathode - i * (load + rk)) - i; }); });
        else current = Curve (-12, 6, 720, [&] (double vgk) { return root (0, open / load, [&] (double i) { return triode (t, vgk, open - i * load) - i; }); });
    }
};

template <typename V, bool kFine, bool kFixed = false>
struct Stage
{
    const StageCurves* curves = nullptr;
    V cathode, now;

    void prepare (const StageCurves& c, const TubeKind& t, double ck, double h) noexcept
    {
        curves = &c;
        perMu_ = 1 / t.mu;
        gain_ = h / ck;
        ease_ = h / (ck * c.rk);
        clear();
    }
    void clear() noexcept { cathode = V (curves->cathode); now = V (curves->idle); mean_.start (curves->current, -curves->cathode); }
    /** Grid against ground, its current, and the plate's voltage as the capacitors hold it, which this current then
        pulls down by `load` for each mA. Gives the mean change of the plate current. A tube that is seldom driven hard
        does without the exact mean, and one whose load is always that of its curve (`kFixed`) needs no correction. */
    V operator() (V grid, V gridCurrent, V held, V load, double hurry) noexcept
    {
        const V rest (curves->idle);
        if constexpr (kFixed)
        {
            const auto s = curves->current.find (grid - cathode + (held - cathode + V (curves->cathode)) * V (perMu_));
            const V h = Curve::height (s), m = kFine ? mean_.template go<false> (curves->current, s, h, curves->current.slope (s)) : (now + h) * V (0.5);
            now = h;
            cathode = cathode + (V (gain_) * (m + gridCurrent) - V (ease_) * cathode) * V (hurry);
            return m - rest;
        }
        const V more = (load - V (curves->load)) * V (perMu_);
        const auto s = curves->current.find (grid - cathode + (held - cathode + V (curves->cathode)) * V (perMu_) - more * (now - rest));
        const V h = Curve::height (s), d = curves->current.slope (s), last = now;
        const V by = (h - now) / (V (1.0) + d * more);
        now = now + by;
        V m;
        if constexpr (kFine)
        {
            const V dx = V (0.0) - more * by;
            m = mean_ (curves->current, s, h, d); // gives the lean too, so it stands in a line of its own
            m = m + mean_.lean * dx;
            mean_.nudge (dx, h, d);
        }
        else m = (now + last) * V (0.5);
        cathode = cathode + (V (gain_) * (m + gridCurrent) - V (ease_) * cathode) * V (hurry);
        return m - rest;
    }
    template <typename W> void widenFrom (const Stage<W, kFine, kFixed>& o) noexcept { widen (o.cathode, cathode); widen (o.now, now); mean_.widenFrom (o.mean_); }

private:
    template <typename, bool, bool> friend struct Stage;
    double perMu_ = 0.01, gain_ = 0, ease_ = 0; ///< of the cathode: volts for each mA, and how much runs off, in one step
    Mean<V> mean_;
};

inline constexpr double kPlateToGrid = 0.0024, kUsualGain = 55; ///< nF, of a 12AX7
inline constexpr double kGridCapacitance = kPlateToGrid * (1 + kUsualGain) + 0.0023;

/** The plate pulls at its own grid through the capacitance between them. The network has that as one capacitor to ground,
    right for the usual gain. This is the current that is missing when the plate moved otherwise, in the last step. */
template <typename V>
struct Miller
{
    V missing;
    void prepare (double h) noexcept { k_ = kPlateToGrid / h; clear(); }
    void clear() noexcept { grid_ = plate_ = missing = V (0.0); }
    void operator() (V grid, V plate) noexcept
    {
        missing = V (k_) * ((plate - plate_) + V (kUsualGain) * (grid - grid_));
        grid_ = grid;
        plate_ = plate;
    }
    template <typename W> void widenFrom (const Miller<W>& o) noexcept { widen (o.missing, missing); widen (o.grid_, grid_); widen (o.plate_, plate_); }

private:
    template <typename> friend struct Miller;
    double k_ = 0;
    V grid_, plate_;
};

} // namespace poljin::drive
