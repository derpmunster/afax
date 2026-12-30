#pragma once
#include "Network.h"
#include <cstddef>
#include <vector>

/** Tubes by Norman Koren's equations ("Improved vacuum tube models for SPICE simulations", 1996) with his published
    numbers. The curves are worked out once and kept as tables of cubics. */
namespace poljin::drive {

struct TubeKind { double mu, ex, kg1, kp, kvb, kg2 = 1; };
inline constexpr TubeKind k12AX7 { 100, 1.4, 1060, 600, 300 };
inline constexpr TubeKind k12AT7 { 60, 1.35, 460, 300, 300 };
inline constexpr TubeKind k6L6GC { 8.7, 1.35, 1460, 48, 12, 4500 };
inline constexpr TubeKind kEL34 { 11, 1.35, 650, 60, 24, 4200 };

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
    Curve (double from, double to, int cells, F&& f) : from_ (from), width_ ((to - from) / cells), perWidth_ (cells / (to - from)), last_ (cells)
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
    struct Spot { D2 x, t, area, c0, c1, c2, c3; };
    Spot find (D2 at) const noexcept
    {
        Spot s;
        s.x = max (min (at, D2 (from_ + width_ * last_)), D2 (from_));
        const D2 u = (s.x - D2 (from_)) * D2 (perWidth_);
        const int i = std::min (static_cast<int> (u.left()), last_ - 1), j = std::min (static_cast<int> (u.right()), last_ - 1);
        const Cell &a = cells_[static_cast<std::size_t> (i)], &b = cells_[static_cast<std::size_t> (j)];
        s.t = u - D2 (i, j);
        s.area = D2 (a.area, b.area);
        s.c0 = D2 (a.c0, b.c0);
        s.c1 = D2 (a.c1, b.c1);
        s.c2 = D2 (a.c2, b.c2);
        s.c3 = D2 (a.c3, b.c3);
        return s;
    }
    static D2 height (const Spot& s) noexcept { return s.c0 + s.t * (s.c1 + s.t * (s.c2 + s.t * s.c3)); }
    D2 slope (const Spot& s) const noexcept { return (s.c1 + s.t * (D2 (2.0) * s.c2 + s.t * D2 (3.0) * s.c3)) * D2 (perWidth_); }
    D2 area (const Spot& s) const noexcept
    {
        return s.area + D2 (width_) * s.t * (s.c0 + s.t * (s.c1 * D2 (0.5) + s.t * (s.c2 * D2 (1.0 / 3) + s.t * s.c3 * D2 (0.25))));
    }
    D2 operator() (D2 x) const noexcept { return height (find (x)); }
    double operator() (double x) const noexcept { return (*this) (D2 (x)).left(); }
    double slopeAt (double x) const noexcept { return slope (find (D2 (x))).left(); }

private:
    struct Cell { double area, c0, c1, c2, c3; };
    double from_ = 0, width_ = 1, perWidth_ = 1;
    int last_ = 1;
    std::vector<Cell> cells_;
};

/** Several curves over the same cells, for one look-up. */
template <std::size_t K>
class Curves
{
public:
    Curves() = default;
    template <typename F>
    Curves (double from, double to, int cells, F&& f) : from_ (from), to_ (to), perWidth_ (cells / (to - from)), last_ (cells), cells_ (static_cast<std::size_t> (cells))
    {
        const double width = 1 / perWidth_;
        for (std::size_t k = 0; k < K; ++k)
        {
            const auto y = [&] (int i) { return f (k, from + width * std::clamp (i, 0, cells)); };
            const auto slope = [&] (int i) { return (8 * (y (i + 1) - y (i - 1)) - (y (i + 2) - y (i - 2))) / 12; };
            for (int i = 0; i < cells; ++i)
            {
                const double p = y (i), q = y (i + 1), s = slope (i), t = slope (i + 1);
                cells_[static_cast<std::size_t> (i)][k] = { p, s, 3 * (q - p) - 2 * s - t, 2 * (p - q) + s + t };
            }
        }
    }
    struct Spot { D2 t; const std::array<std::array<double, 4>, K> *l, *r; };
    Spot find (D2 at) const noexcept
    {
        const D2 u = (max (min (at, D2 (to_)), D2 (from_)) - D2 (from_)) * D2 (perWidth_);
        const int i = std::min (static_cast<int> (u.left()), last_ - 1), j = std::min (static_cast<int> (u.right()), last_ - 1);
        return { u - D2 (i, j), &cells_[static_cast<std::size_t> (i)], &cells_[static_cast<std::size_t> (j)] };
    }
    static D2 height (const Spot& s, std::size_t k) noexcept { return part (s, k, 0) + s.t * (part (s, k, 1) + s.t * (part (s, k, 2) + s.t * part (s, k, 3))); }
    D2 slope (const Spot& s, std::size_t k) const noexcept { return (part (s, k, 1) + s.t * (D2 (2.0) * part (s, k, 2) + s.t * D2 (3.0) * part (s, k, 3))) * D2 (perWidth_); }

private:
    static D2 part (const Spot& s, std::size_t k, std::size_t c) noexcept { return D2 ((*s.l)[k][c], (*s.r)[k][c]); }
    double from_ = 0, to_ = 1, perWidth_ = 1;
    int last_ = 1;
    std::vector<std::array<std::array<double, 4>, K>> cells_;
};

/** The mean of a curve on the way from the last sample's point to this one's, which keeps false tones out (antiderivative
    anti-aliasing of the first order). It is just what a capacitor behind the tube wants to know about its current. */
struct Mean
{
    D2 x, area;
    D2 lean;               ///< how much the mean gives way when this sample's point is moved
    void start (const Curve& c, double at) noexcept { const auto s = c.find (D2 (at)); x = s.x; area = c.area (s); }
    D2 operator() (const Curve& c, const Curve::Spot& s, D2 height, D2 slope) noexcept
    {
        const D2 now = c.area (s), step = s.x - x;
        const D2 near = height - step * slope * D2 (0.5);
        const D2 small = pick (D2 (2e-3), abs (step), D2 (1.0), D2 (0.0));
        const D2 mean = pick (small, D2 (0.5), near, (now - area) / (step + small));
        lean = pick (small, D2 (0.5), slope * D2 (0.5), (height - mean) / (step + small));
        x = s.x;
        area = now;
        return mean;
    }
    /** For the next sample: the point turned out to lie a little further. */
    void nudge (D2 by, D2 height, D2 slope) noexcept { x = x + by; area = area + by * (height + by * slope * D2 (0.5)); }
};

//==============================================================================
/** Grid current: a diode of 1 nA behind 2 kilohms, as in Koren's circuits, fed through a resistance. With one
    resistance in the row it has an exact answer, y + ln y = z (Wright's omega), and the resistance only moves z. */
class GridCurrent
{
public:
    static constexpr double kThermal = 0.025852, kOwn = 2.0, kLeak = 1e-6;
    /** What depends on the resistance outside, in kilohms. */
    struct Feed { double r = 1, shift = 0, scale = 0; };
    /** `share`: how much of the grid's fall is a fall against its cathode. */
    static Feed feed (double kiloohm, double share = 1) noexcept
    {
        const double all = kiloohm * share + kOwn;
        return { kiloohm, std::log (all * kLeak / kThermal), kThermal / all };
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
    D2 operator() (D2 open, const Feed& f) const noexcept
    {
        const D2 z = open * D2 (1 / kThermal) + D2 (f.shift);
        const double l = z.left(), r = z.right();
        if (l < kFrom && r < kFrom) return D2 (0.0);
        return D2 (one (l), one (r)) * D2 (f.scale);
    }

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
    StageCurves (const TubeKind& t, double supply, double rp, double rkIn, double loadIn) : rk (rkIn), load (loadIn)
    {
        idle = root (0, supply / rp, [&] (double i) { return triode (t, -i * rk, supply - i * (rp + rk)) - i; });
        cathode = idle * rk;
        const double open = supply - idle * rp + idle * load - cathode;
        current = Curve (-12, 6, 720, [&] (double vgk) { return root (0, open / load, [&] (double i) { return triode (t, vgk, open - i * load) - i; }); });
    }
};

struct Stage
{
    const StageCurves* curves = nullptr;
    double perMu = 0.01, gain = 0, ease = 0; ///< of the cathode: volts for each mA, and how much runs off, in one step
    D2 cathode, now;
    Mean mean;

    void prepare (const StageCurves& c, const TubeKind& t, double ck, double h) noexcept
    {
        curves = &c;
        perMu = 1 / t.mu;
        gain = h / ck;
        ease = h / (ck * c.rk);
        clear();
    }
    void clear() noexcept { cathode = D2 (curves->cathode); now = D2 (curves->idle); mean.start (curves->current, -curves->cathode); }
    /** Grid against ground, its current, and the plate's voltage as the capacitors hold it, which this current then
        pulls down by `load` for each mA. Gives the mean change of the plate current. */
    D2 operator() (D2 grid, D2 gridCurrent, D2 held, D2 load, double hurry) noexcept
    {
        const D2 rest (curves->idle), more = (load - D2 (curves->load)) * D2 (perMu);
        const auto s = curves->current.find (grid - cathode + (held - cathode + D2 (curves->cathode)) * D2 (perMu) - more * (now - rest));
        const D2 h = Curve::height (s), d = curves->current.slope (s);
        const D2 by = (h - now) / (D2 (1.0) + d * more), dx = D2 (0.0) - more * by;
        now = now + by;
        const D2 m = mean (curves->current, s, h, d) + mean.lean * dx;
        mean.nudge (dx, h, d);
        cathode = cathode + (D2 (gain) * (m + gridCurrent) - D2 (ease) * cathode) * D2 (hurry);
        return m - rest;
    }
};

/** The plate pulls at its own grid through the capacitance between them. The network has that as one capacitor to ground,
    right for the usual gain. This is the current that is missing when the plate moved otherwise, in the last step. */
struct Miller
{
    static constexpr double kPlateToGrid = 0.0024, kOther = 0.0023, kGain = 55;
    static constexpr double kWhole = kPlateToGrid * (1 + kGain) + kOther; ///< nF
    double k = 0;
    D2 grid, plate, missing;
    void prepare (double h) noexcept { k = kPlateToGrid / h; clear(); }
    void clear() noexcept { grid = plate = missing = D2 (0.0); }
    void operator() (D2 g, D2 p) noexcept
    {
        missing = D2 (k) * ((p - plate) + D2 (kGain) * (g - grid));
        grid = g;
        plate = p;
    }
};

} // namespace poljin::drive
