#pragma once
#include "Tubes.h"
#include <pedals/DriveTools.h>
#include <array>
#include <vector>

/** What the pedals' circuits are put together from. Units as in Network.h: V, mA, kilohm, nF, microseconds. Left and right
    beside each other. Every value stands for the middle of a step, so capacitors go by the implicit midpoint rule, which
    can't grow. None of these searches: each answer is a formula, so there is nothing that could fail to converge. */
namespace poljin::drive {

using tkt::tone::Ramp;
/** See PedalRig: for each knob but Level, dB at nine places, the squares of 0, 1/8, ... 1. Most happens near 0. */
template <std::size_t Knobs> using Loud = std::array<std::array<double, 9>, Knobs>;

inline const GridCurrent& omegaTable() { static const GridCurrent c; return c; }

/** A voltage that would stand at `open` if its rails let it, and stands at `at`. */
template <typename V> struct RailedOf { V open, at; };
using Railed = RailedOf<D2>;

/** What a curve gives when its input runs in straight lines from point to point, seen through a triangle two steps wide.
    That takes out what would fold down as false tones, and it needs only the curve's area and the area under that
    (antiderivative anti-aliasing of the second order). It comes one step later.
    The input may have come to a rail on the way. Then it waits there for a part of the step, and that is worked out too:
    smoothing first the rail and then the curve would sharpen the edges again in between. */
struct Smooth
{
    D2 over, x, y, area, deep, later;
    void start (D2 atY, D2 atArea, D2 atDeep) noexcept { over = x = D2 (0.0); y = atY; area = atArea; deep = atDeep; later = atY * D2 (0.5); }
    D2 operator() (D2 nowOver, D2 nowX, D2 nowY, D2 nowArea, D2 nowDeep) noexcept
    {
        const D2 zero (0.0), one (1.0), half (0.5), third (1.0 / 3), sixth (1.0 / 6);
        const D2 by = nowX - x;
        // Far out the curves are straight, and the areas large.
        const D2 small = pick (D2 (5e-3) + abs (nowX) * D2 (0.05), abs (by), one, zero), per = one / (by + small);
        const D2 mean = (nowDeep - deep) * per;
        // over the part inside: the integral, and that times the share of the part that has gone by
        const D2 all = pick (small, half, (y + nowY) * half, (nowArea - area) * per);
        const D2 late = pick (small, half, y * sixth + nowY * third, (nowArea - mean) * per);
        D2 total = all, second = late;
        if (const D2 off = abs (over) + abs (nowOver); biggest (off) > 0)
        {
            const D2 far = one / max (abs (by + nowOver - over), D2 (1e-9)); // inside the rails, and all of the way
            const D2 waits = min (abs (over) * far, one), inside = min (abs (by) * far, one - waits), left = waits + inside;
            total = y * waits + all * inside + nowY * (one - left);
            second = (y * waits * waits + nowY * (one - left * left)) * half + inside * (waits * all + inside * late);
        }
        const D2 out = later + total - second;
        later = second;
        over = nowOver; x = nowX; y = nowY; area = nowArea; deep = nowDeep;
        return out;
    }
};

/** The same for a curve that lies flat outside two rails and goes about straight between them, given by the points on it. */
template <typename V>
struct SmoothRamp
{
    V over, x, y, later;
    void start (RailedOf<V> at, V height) noexcept { over = at.open - at.at; x = at.at; y = height; later = height * V (0.5); }
    V operator() (RailedOf<V> now, V height) noexcept
    {
        const V one (1.0), half (0.5), nowOver = now.open - now.at, by = now.at - x, way = abs (by + nowOver - over);
        const V moves = pick (way, V (1e-12), one, V (0.0)), far = one / max (way, V (1e-12));
        const V waits = min (abs (over) * far, one) * moves, inside = min (abs (by) * far, one - waits) * moves + (one - moves), left = waits + inside;
        const V all = (y + height) * half, late = y * V (1.0 / 6) + height * V (1.0 / 3);
        const V total = y * waits + all * inside + height * (one - left);
        const V second = (y * waits * waits + height * (one - left * left)) * half + inside * (waits * all + inside * late);
        const V out = later + total - second;
        later = second;
        over = nowOver; x = now.at; y = height;
        return out;
    }
};

/** Any curve with the area under it and the area under that, for a Smooth: what a formula can't give is looked up. The cells
    lie from 0 to `to`; an even curve needs only that half, and an odd one too. */
class DeepCurve
{
public:
    DeepCurve() = default;
    template <typename F> DeepCurve (double to, int cells, F&& f) : to_ (to * (1 - 1e-9)), width_ (to / cells), per_ (cells / to), cells_ (static_cast<std::size_t> (cells))
    {
        double area = 0, deep = 0;
        for (int i = 0; i < cells; ++i)
        {
            // Four points of a cubic give it back.
            const double p = f (width_ * i), q = f (width_ * (i + 1)), a = f (width_ * (i + 1.0 / 3)), b = f (width_ * (i + 2.0 / 3));
            Cell& now = cells_[static_cast<std::size_t> (i)];
            now = { p, (-11 * p + 18 * a - 9 * b + 2 * q) / 2, (18 * p - 45 * a + 36 * b - 9 * q) / 2, (-9 * p + 27 * a - 27 * b + 9 * q) / 2, area, deep };
            deep += width_ * (area + width_ * (now[0] / 2 + now[1] / 6 + now[2] / 12 + now[3] / 20));
            area += width_ * (now[0] + now[1] / 2 + now[2] / 3 + now[3] / 4);
        }
    }
    struct Point { D2 y, area, deep; };
    /** Of the positive half; `size` isn't below 0. */
    Point operator() (D2 size) const noexcept
    {
        const D2 u = min (size, D2 (to_)) * D2 (per_);
        const auto i = whole (u);
        const D2 t = u - i.back, w (width_);
        const Cell &a = cells_[static_cast<std::size_t> (i.l)], &b = cells_[static_cast<std::size_t> (i.r)];
        const auto c = [&] (std::size_t k) { return D2 (a[k], b[k]); };
        const D2 c0 = c (0), c1 = c (1), c2 = c (2), c3 = c (3), area = c (4);
        return { c0 + t * (c1 + t * (c2 + t * c3)),
                 area + w * t * (c0 + t * (c1 * D2 (0.5) + t * (c2 * D2 (1.0 / 3) + t * c3 * D2 (0.25)))),
                 c (5) + w * t * (area + w * t * (c0 * D2 (0.5) + t * (c1 * D2 (1.0 / 6) + t * (c2 * D2 (1.0 / 12) + t * c3 * D2 (0.05))))) };
    }
private:
    using Cell = std::array<double, 6>;
    double to_ = 1, width_ = 1, per_ = 1;
    std::vector<Cell> cells_;
};

/** A coupling capacitor into a resistance, both ends' resistances in one. */
struct Couple
{
    double into = 0, all = 1;
    D2 held;
    void set (double nanofarad, double kiloohm, double h) noexcept { into = h / (2 * nanofarad * kiloohm); all = 1 / (1 + into); }
    void clear() noexcept { held = D2 (0.0); }
    D2 operator() (D2 x) noexcept
    {
        const D2 y = (x - held) * D2 (all);
        held = held + y * D2 (2 * into);
        return y;
    }
};
/** What a resistance and a capacitor to ground leave. The resistance may slide. */
struct Dull
{
    Ramp k;
    D2 held, draws;     ///< the capacitor's voltage, and the current that it took
    double store = 0;
    void clear() noexcept { held = draws = D2 (0.0); }
    void go (double nanofarad, double kiloohm, double h, int samples) noexcept { store = 2 * nanofarad / h; const double x = h / (2 * nanofarad * kiloohm); k.go (x / (1 + x), samples); }
    D2 operator() (D2 x) noexcept
    {
        const D2 by = (x - held) * D2 (k.next()), y = held + by;
        draws = by * D2 (store);
        held = y + by;
        return y;
    }
};

/** (n0 + n1 s + n2 s²) / (d0 + d1 s + d2 s²), s in 1 / microseconds. */
inline tkt::tone::Coefs fromS (double n0, double n1, double n2, double d0, double d1, double d2, double h) noexcept
{
    const double k = 2 / h, kk = k * k, per = 1 / (d0 + d1 * k + d2 * kk);
    return { (n0 + n1 * k + n2 * kk) * per, 2 * (n0 - n2 * kk) * per, (n0 - n1 * k + n2 * kk) * per, 2 * (d0 - d2 * kk) * per, (d0 - d1 * k + d2 * kk) * per };
}

/** An op-amp, or a discrete one, whose output can't leave its rails. The signal comes to its upper input. From the lower
    one a resistance and, beside it, a resistance with a capacitor lead to ground; feedback through a resistance beside a
    capacitor. While the output is at a rail the lower input goes its own way, as in the circuit.
    The feedback's capacitor goes by the end of the step alone: at a rail it is far quicker than a step, and the midpoint
    rule would leave it ringing. It is made a little smaller, so that off the rails it still falls as fast as the real one. */
class OpAmp
{
public:
    struct Parts { double feedback = 100, feedbackC = 0.1, leg = 1e6, leg2 = 1e6, leg2C = 100; };
    void prepare (double h, double low, double high) noexcept { h_ = h; low_ = low; high_ = high; }
    void clear() noexcept { feedbackV_ = legV_ = D2 (0.0); mean_ = {}; if (left_ > 0) now_ = to_; left_ = 0; settle(); }
    void go (const Parts& p, int samples) noexcept
    {
        const double into = h_ / (2 * p.leg2C);
        to_ = { 1 / p.feedback, 1 / (p.feedback * std::expm1 (h_ / (p.feedback * p.feedbackC))), 1 / p.leg, 1 / (p.leg2 + into), into };
        left_ = samples;
        if (samples <= 0) { now_ = to_; settle(); return; }
        for (std::size_t i = 0; i < now_.size(); ++i) step_[i] = (to_[i] - now_[i]) / samples;
    }
    D2 operator() (D2 in) noexcept
    {
        const Railed r = point (in);
        const D2 half = r.at * r.at * D2 (0.5);
        return mean_ (r.open - r.at, r.at, r.at, half, r.at * half * D2 (1.0 / 3));
    }
    /** Only this moment's voltage, for a Shunt behind it, which does the smoothing for both. */
    Railed point (D2 in) noexcept
    {
        if (left_ > 0)
        {
            if (--left_ == 0) now_ = to_; else for (std::size_t i = 0; i < now_.size(); ++i) now_[i] += step_[i];
            settle();
        }
        const D2 low (low_), high (high_), store = D2 (now_[1]) * feedbackV_, pull = D2 (now_[3]) * legV_;
        const D2 open = in + (in * D2 (now_[2] + now_[3]) - pull + store) * D2 (perFeedback_);
        const D2 out = max (min (open, high), low);
        const D2 over = open - out; // not 0 at a rail
        const D2 lower = pick (abs (over), D2 (0.0), (out * D2 (feedback_) - store + pull) * D2 (perAll_), in);
        legV_ = legV_ + (lower - legV_) * D2 (2 * now_[4] * now_[3]);
        feedbackV_ = out - lower;
        return { open, out };
    }

private:
    void settle() noexcept { feedback_ = now_[0] + now_[1]; perFeedback_ = 1 / feedback_; perAll_ = 1 / (feedback_ + now_[2] + now_[3]); }
    double h_ = 5.2, low_ = -4, high_ = 4, feedback_ = 1, perFeedback_ = 1, perAll_ = 1;
    std::array<double, 5> now_ {}, to_ {}, step_ {}; ///< conductances: feedback, its capacitor, leg, second leg; and the second leg's half step
    int left_ = 0;
    D2 feedbackV_, legV_;
    Smooth mean_;
};

struct DiodeKind { double leak, thermal, series; }; ///< mA; V, with its ideality; kilohm
inline constexpr DiodeKind kSilicon { 2.52e-6, 1.752 * 0.025852, 0.000568 };
inline constexpr DiodeKind kGermanium { 2.6e-3, 1.6 * 0.025852, 0.0065 };
inline DiodeKind twoOf (DiodeKind d) noexcept { return { d.leak, 2 * d.thermal, 2 * d.series }; }

/** Diodes both ways to ground behind a capacitor and a resistance, with a load beside them. */
class Shunt
{
public:
    void prepare (double nanofarad, double kiloohm, double load, DiodeKind up, DiodeKind down, double h) noexcept
    {
        into_ = h / (2 * nanofarad);
        const double r = kiloohm + into_;
        per_ = 1 / r;
        lost_ = r;
        share_ = load / (load + r);
        const double source = r * share_;
        const auto side = [source] (DiodeKind d) { const double all = source + d.series, leak = d.leak * all; 
            Side s { d.thermal, 1 / d.thermal, leak / d.thermal + std::log (leak / d.thermal), source / all, 0, 0, 0 };
            const double w = omegaTable().omega (D1 (s.shift)).v;
            s.begin0 = d.thermal * w; // the leak, to the last digit of the table
            s.begin1 = d.thermal * d.thermal * w * (w * 0.5 + 1);
            s.begin2 = d.thermal * d.thermal * d.thermal * w * (1 + w * (0.75 + w / 6));
            return s;
        };
        up_ = side (up); down_ = side (down);
        alike_ = up.leak == down.leak && up.thermal == down.thermal && up.series == down.series;
        curve_ = &omegaTable();
        clear();
    }
    void clear() noexcept { held_ = D2 (0.0); D2 y, area, deep; look (D2 (0.0), y, area, deep); mean_.start (y, area, deep); }
    D2 operator() (D2 in) noexcept { return (*this) ({ in, in }); }
    /** `drawn`: a current that something else takes from the diodes' end, as good as known a step ago. */
    D2 operator() (Railed in, D2 drawn = D2 (0.0)) noexcept
    {
        const D2 free = in.at - held_, open = (free - drawn * D2 (lost_)) * D2 (share_);
        D2 y, area, deep;
        look (open, y, area, deep);
        held_ = held_ + (free - y) * D2 (2 * per_ * into_);
        return mean_ ((in.open - in.at) * D2 (share_), open, y, area, deep);
    }

private:
    struct Side { double thermal, per, shift, share, begin0, begin1, begin2; };
    void look (D2 open, D2& y, D2& area, D2& deep) const noexcept { if (alike_) look<true> (open, y, area, deep); else look<false> (open, y, area, deep); }
    template <bool kAlike> void look (D2 open, D2& y, D2& area, D2& deep) const noexcept
    {
        const D2 zero (0.0);
        [[maybe_unused]] const D2 up = pick (open, zero, D2 (1.0), zero);
        const auto of = [&] (double a, double b) { if constexpr (kAlike) return D2 (a); else return D2 (b) + up * D2 (a - b); };
        const D2 vt = of (up_.thermal, down_.thermal), share = of (up_.share, down_.share);
        const D2 size = abs (open), z = size * of (up_.per, down_.per) + of (up_.shift, down_.shift);
        const D2 w = z.left() == z.right() ? D2 (curve_->omega (D1 (z.left())).v) : curve_->omega (z);
        // through both flows vt w / all - leak; the whole of it falls in front, except for the diode's own resistance
        const D2 begin0 = of (up_.begin0, down_.begin0), v = size - share * (vt * w - begin0);
        y = pick (open, zero, v, zero - v);
        // The area under w is w + w² / 2, and the area under that w + 3 w² / 4 + w³ / 6. Each side begins with 0 of them.
        const D2 begin1 = of (up_.begin1, down_.begin1), begin2 = of (up_.begin2, down_.begin2), half = size * D2 (0.5);
        area = size * half - share * (vt * vt * w * (w * D2 (0.5) + D2 (1.0)) - begin0 * size - begin1);
        const D2 under = size * size * half * D2 (1.0 / 3)
            - share * (vt * vt * vt * w * (D2 (1.0) + w * (D2 (0.75) + w * D2 (1.0 / 6))) - (begin0 * half + begin1) * size - begin2);
        deep = pick (open, zero, under, zero - under);
    }

    const GridCurrent* curve_ = nullptr;
    double into_ = 0, per_ = 1, lost_ = 1, share_ = 1;
    Side up_ {}, down_ {};
    bool alike_ = false;
    D2 held_;
    Smooth mean_;
};

} // namespace poljin::drive
