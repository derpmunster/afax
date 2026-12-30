// Copied from github.com/derpmunster/takatalvi, core/src/tone/Filters.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "D2.h"
#include <array>
#include <cstdint>
#include <numbers>
#include <vector>

/** Building blocks of the tone models. Everything takes left and right together. */
namespace tkt::tone {

inline constexpr double kPi = std::numbers::pi;
inline double fromDb (double db) noexcept { return std::pow (10.0, db / 20.0); }
/** Share of the way to go in each sample, to be 63 % there after `seconds`. */
inline double perSample (double seconds, double rate) noexcept { return 1.0 - std::exp (-1.0 / (seconds * rate)); }

/** A parameter that slides to its target over about 20 ms, sample by sample. */
class Slide
{
public:
    void prepare (double rate) noexcept { k_ = perSample (0.008, rate); }
    void aim (double x) noexcept { target_ = x; }
    void snap() noexcept { now_ = target_; }
    double next() noexcept
    {
        now_ += (target_ - now_) * k_;
        if (std::abs (target_ - now_) < 1.0e-5) now_ = target_;
        return now_;
    }
    double now() const noexcept { return now_; }

private:
    double now_ = 0, target_ = 0, k_ = 1;
};

/** Reads a parameter from the host: NaN is ignored, the rest is held to 0 to 1. */
inline bool readParam (float in, double& out) noexcept
{
    if (! std::isfinite (in)) return false;
    out = std::clamp (static_cast<double> (in), 0.0, 1.0);
    return true;
}

/** A gain that goes to a new value in a straight line. */
struct Ramp
{
    double now = 1, to = 1, step = 0;
    int left = 0;
    void go (double target, int samples) noexcept
    {
        to = target;
        left = samples;
        step = samples > 0 ? (to - now) / samples : 0;
        if (samples <= 0) now = to;
    }
    double next() noexcept
    {
        if (left > 0) { now += step; if (--left == 0) now = to; }
        return now;
    }
};

struct Coefs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

struct Biquad
{
    Coefs c, to, step;
    D2 z1, z2;
    int left = 0;
    void clear() noexcept { z1 = z2 = D2 (0.0); if (left > 0) c = to; left = 0; }
    /** To new coefficients in a straight line, or at once for 0 samples. Every point on the way is
        stable, because the stable coefficients form a triangle. */
    void go (const Coefs& target, int samples) noexcept
    {
        to = target;
        left = samples;
        if (samples <= 0) { c = to; return; }
        const double k = 1.0 / samples;
        step = { (to.b0 - c.b0) * k, (to.b1 - c.b1) * k, (to.b2 - c.b2) * k, (to.a1 - c.a1) * k, (to.a2 - c.a2) * k };
    }
    D2 operator() (D2 x) noexcept
    {
        if (left > 0)
        {
            c = { c.b0 + step.b0, c.b1 + step.b1, c.b2 + step.b2, c.a1 + step.a1, c.a2 + step.a2 };
            if (--left == 0) c = to;
        }
        const D2 y = D2 (c.b0) * x + z1;
        z1 = D2 (c.b1) * x - D2 (c.a1) * y + z2;
        z2 = D2 (c.b2) * x - D2 (c.a2) * y;
        return y;
    }
};

/** First order. low() keeps what is under the corner, high() what is over it. */
struct Pole
{
    double k = 1;
    D2 z;
    void set (double hz, double rate) noexcept { k = 1.0 - std::exp (-2.0 * kPi * hz / rate); }
    void clear() noexcept { z = D2 (0.0); }
    D2 low (D2 x) noexcept { z = z + (x - z) * D2 (k); return z; }
    D2 high (D2 x) noexcept { return x - low (x); }
};

// Bilinear designs, for filters far under half the sample rate.
inline Coefs bilinear (double b0, double b1, double b2, double a0, double a1, double a2, double hz, double rate) noexcept
{
    // (b0 s² + b1 s + b2) / (a0 s² + a1 s + a2) with s in units of the corner
    const double k = 1.0 / std::tan (kPi * std::min (hz, 0.45 * rate) / rate), kk = k * k;
    const double n = 1.0 / (a0 * kk + a1 * k + a2);
    return { (b0 * kk + b1 * k + b2) * n, 2 * (b2 - b0 * kk) * n, (b0 * kk - b1 * k + b2) * n,
             2 * (a2 - a0 * kk) * n, (a0 * kk - a1 * k + a2) * n };
}
inline Coefs lowPass (double hz, double q, double rate) noexcept { return bilinear (0, 0, 1, 1, 1 / q, 1, hz, rate); }
inline Coefs highPass (double hz, double q, double rate) noexcept { return bilinear (1, 0, 0, 1, 1 / q, 1, hz, rate); }
inline Coefs bell (double hz, double db, double q, double rate) noexcept
{
    const double a = fromDb (db / 2);
    return bilinear (1, a / q, 1, 1, 1 / (a * q), 1, hz, rate);
}
inline Coefs lowShelf (double hz, double db, double rate) noexcept
{
    const double a = fromDb (db / 2), w = std::sqrt (2 * a); // a² at 0 Hz, 1 at the top
    return bilinear (1, w, a, 1, w / a, 1 / a, hz, rate);
}
inline Coefs highShelf (double hz, double db, double rate) noexcept
{
    const double a = fromDb (db / 2), w = std::sqrt (2 * a);
    return bilinear (a, w, 1, 1 / a, w / a, 1, hz, rate);
}

// Matched designs (M. Vicanek, "Matched Second Order Digital Filters", 2016), for filters near the top of
// the range at 44.1 kHz: they follow the analogue curve, so the tone is the same at every sample rate.
struct Matched
{
    double a1, a2, A0, A1, A2, p0, p1, p2;
    Matched (double hz, double q, double rate) noexcept
    {
        const double w = 2 * kPi * std::min (hz, 0.49 * rate) / rate, d = 0.5 / q, e = std::exp (-d * w);
        a1 = -2 * e * (d <= 1 ? std::cos (std::sqrt (1 - d * d) * w) : std::cosh (std::sqrt (d * d - 1) * w));
        a2 = e * e;
        A0 = (1 + a1 + a2) * (1 + a1 + a2);
        A1 = (1 - a1 + a2) * (1 - a1 + a2);
        A2 = -4 * a2;
        p1 = std::sin (w / 2) * std::sin (w / 2);
        p0 = 1 - p1;
        p2 = 4 * p0 * p1;
    }
    double at() const noexcept { return A0 * p0 + A1 * p1 + A2 * p2; }
};
inline Coefs matchedLowPass (double hz, double q, double rate) noexcept
{
    const Matched m (hz, q, rate);
    const double B1 = std::max (0.0, (m.at() * q * q - m.A0 * m.p0) / m.p1), r = std::sqrt (m.A0);
    const double b0 = 0.5 * (r + std::sqrt (B1));
    return { b0, r - b0, 0, m.a1, m.a2 };
}
inline Coefs matchedBell (double hz, double db, double q, double rate) noexcept
{
    const double g = fromDb (db);
    const Matched m (hz, q * std::sqrt (g), rate);
    const double R1 = m.at() * g * g, R2 = (-m.A0 + m.A1 + 4 * (m.p0 - m.p1) * m.A2) * g * g;
    const double B2 = (R1 - R2 * m.p1 - m.A0) / (4 * m.p1 * m.p1), B1 = std::max (0.0, R2 + m.A0 + 4 * (m.p1 - m.p0) * B2);
    const double w = 0.5 * (std::sqrt (m.A0) + std::sqrt (B1)), b0 = 0.5 * (w + std::sqrt (std::max (0.0, w * w + B2)));
    return { b0, 0.5 * (std::sqrt (m.A0) - std::sqrt (B1)), -B2 / (4 * b0), m.a1, m.a2 };
}

/** One half of a Linkwitz-Riley crossing, 24 dB an octave. The two halves are in phase everywhere,
    so low + high is flat. */
struct Crossing
{
    Biquad a, b;
    void low (double hz, double rate) noexcept { a.c = b.c = lowPass (hz, std::numbers::sqrt2 / 2, rate); }
    void high (double hz, double rate) noexcept { a.c = b.c = highPass (hz, std::numbers::sqrt2 / 2, rate); }
    void clear() noexcept { a.clear(); b.clear(); }
    D2 operator() (D2 x) noexcept { return b (a (x)); }
};

/** Follows a level: quick up, slow down. */
struct Follower
{
    double up = 1, down = 1, own = 1, quick = 1;
    D2 z;
    void set (double upSeconds, double downSeconds, double rate) noexcept
    {
        up = own = perSample (upSeconds, rate);
        quick = perSample (std::min (upSeconds, 0.0015), rate);
        down = perSample (downSeconds, rate);
    }
    /** Finds in a few milliseconds where it would be if it had listened for long. */
    void hurry (bool on) noexcept { up = on ? quick : own; }
    void clear() noexcept { z = D2 (0.0); }
    D2 operator() (D2 level) noexcept { z = z + (level - z) * pick (level, z, D2 (up), D2 (down)); return z; }
};

/** Doubles and halves the rate with a linear-phase half-band filter of 4 * Pairs - 1 taps.
    Up and down together delay by exactly 2 * Pairs - 1 samples of the lower rate. */
template <int Pairs>
class Twice
{
public:
    static constexpr int kDelay = 2 * Pairs - 1;

    Twice() noexcept
    {
        const auto bessel = [] (double x) { double sum = 1, term = 1; for (int k = 1; k < 30; ++k) { term *= x / (2 * k) * x / (2 * k); sum += term; } return sum; };
        const double beta = 7.9; // about 80 dB
        double total = 0;
        for (int i = 0; i < Pairs; ++i)
        {
            const double t = 2 * i + 1, u = t / (2 * Pairs);
            taps_[static_cast<std::size_t> (i)] = std::sin (kPi * t / 2) / (kPi * t) * bessel (beta * std::sqrt (1 - u * u)) / bessel (beta);
            total += 2 * taps_[static_cast<std::size_t> (i)];
        }
        for (auto& t : taps_) t *= 0.5 / total; // exactly 1 at 0 Hz
    }
    void clear() noexcept { up_.fill (D2 (0.0)); even_.fill (D2 (0.0)); odd_.fill (D2 (0.0)); next_ = D2 (0.0); at_ = 0; }

    void up (D2 x, D2& first, D2& second) noexcept
    {
        push (up_, x);
        first = D2 (2.0) * sum (up_);
        second = up_[static_cast<std::size_t> (at_ + Pairs - 1)];
    }
    /** Call after up() for the same sample. */
    D2 down (D2 first, D2 second) noexcept
    {
        push (even_, first);
        const D2 y = sum (even_) + D2 (0.5) * odd_[static_cast<std::size_t> (at_ + Pairs - 1)];
        next_ = second;
        step();
        return y;
    }

private:
    static constexpr int kSize = 2 * Pairs;
    using Line = std::array<D2, static_cast<std::size_t> (2 * kSize)>; // each sample twice, so a stretch is in one piece
    void push (Line& l, D2 x) noexcept { l[static_cast<std::size_t> (at_)] = l[static_cast<std::size_t> (at_ + kSize)] = x; }
    void step() noexcept
    {
        at_ = at_ == 0 ? kSize - 1 : at_ - 1;
        push (odd_, next_); // the odd sample is one half step younger than the next even one
    }
    D2 sum (const Line& l) const noexcept
    {
        const D2* p = l.data() + at_;
        D2 y (0.0);
        for (int i = 0; i < Pairs; ++i)
            y = y + D2 (taps_[static_cast<std::size_t> (i)]) * (p[Pairs - 1 - i] + p[Pairs + i]);
        return y;
    }

    std::array<double, static_cast<std::size_t> (Pairs)> taps_ {};
    Line up_ {}, even_ {}, odd_ {};
    D2 next_;
    int at_ = 0;
};

/** Runs a function at 176.4 kHz or more, whatever the host's rate, so that clipping sounds the same and
    makes no false tones: 4 times at 44.1 and 48 kHz, 2 times at 88.2 and 96, as it is above. */
class Fine
{
public:
    void prepare (double rate) noexcept { times_ = rate < 70000 ? 4 : rate < 140000 ? 2 : 1; rate_ = rate * times_; clear(); }
    void clear() noexcept { outer_.clear(); inner_.clear(); held_ = D2 (0.0); }
    double rate() const noexcept { return rate_; }
    int times() const noexcept { return times_; }
    int latency() const noexcept
    {
        // the held sample turns the inner filter's half sample into a whole one
        return times_ == 4 ? decltype (outer_)::kDelay + (decltype (inner_)::kDelay + 1) / 2 : times_ == 2 ? decltype (inner_)::kDelay : 0;
    }
    template <typename Step>
    D2 operator() (D2 x, Step&& step) noexcept
    {
        if (times_ == 1) return step (x);
        if (times_ == 2) return through (x, step);
        D2 p, q;
        outer_.up (x, p, q);
        p = through (p, step);
        q = through (q, step);
        const D2 y = outer_.down (held_, p);
        held_ = q;
        return y;
    }

private:
    template <typename Step>
    D2 through (D2 x, Step& step) noexcept
    {
        D2 p, q;
        inner_.up (x, p, q);
        p = step (p);
        q = step (q);
        return inner_.down (p, q);
    }
    Twice<8> outer_;
    Twice<5> inner_;
    D2 held_;
    double rate_ = 192000;
    int times_ = 4;
};

/** The curve x / sqrt (1 + x²), averaged from one sample to the next, which keeps false tones out. The
    curve's integral is sqrt (1 + x²), and the average comes down to this short form without a division
    of two small differences. It delays by half a sample of the fine rate. */
struct Clip
{
    D2 was, wasRoot { 1.0 };
    void clear() noexcept { was = D2 (0.0); wasRoot = D2 (1.0); }
    D2 operator() (D2 x) noexcept
    {
        const D2 r = root (D2 (1.0) + x * x), y = (x + was) / (r + wasRoot);
        was = x;
        wasRoot = r;
        return y;
    }
};
/** Where the same curve settles for a value that hardly moves. */
inline D2 settled (D2 x) noexcept { return x / root (D2 (1.0) + x * x); }
/** Gives a clipped wave (-1 to 1) one ceiling higher than the other. */
inline D2 lopsided (D2 y, double by) noexcept { return y + y * y * D2 (by); }

/** Full level at the front of a stroke, then the string's own swing: the fourth root of how far the
    quick level stands over the slow one. */
struct Front
{
    Follower quick, slow;
    void prepare (double rate) noexcept { quick.set (0.0005, 0.050, rate); slow.set (0.012, 0.120, rate); }
    void clear() noexcept { quick.clear(); slow.clear(); }
    void hurry (bool on) noexcept { quick.hurry (on); slow.hurry (on); }
    D2 operator() (D2 level, double most) noexcept
    {
        const D2 q = quick (level), s = slow (level);
        return min (root (root ((q + D2 (1.0e-6)) / (s + D2 (1.0e-6)))), D2 (most));
    }
};

/** Counts samples from reset(), so that slow work happens at the same samples at any block size. */
struct Grid
{
    static constexpr int kStep = 16;
    int at = 0;
    bool operator()() noexcept { const bool due = at == 0; at = (at + 1) % kStep; return due; }
};

} // namespace tkt::tone
