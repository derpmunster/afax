#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Two transistors beside each other, each with its emitter on a resistor and with feedback
    from its collector to its base: a resistor, a small capacitor, and a pair of diodes behind another capacitor. All
    voltages but the idle ones are against rest.

    What is unknown is the base. The transistor is taken as straight around the last guess; then the diodes have a formula
    (Wright's omega) and the base follows. A few rounds of that end at the answer, which lies between any two guesses of which
    one was too low and one too high. */
class Inverters
{
public:
    struct Parts
    {
        double source, inputC, toGround, feedback, feedbackC, diodes, load, emitter; ///< kilohm and nF. `diodes`: their capacitor, 0 without
        double idle, collector;                                                     ///< mA and V at rest
    };
    void prepare (double h) noexcept { h_ = h; omega_ = &omegaTable(); }
    void go (const std::array<Parts, 2>& p, int samples) noexcept
    {
        const std::array n { numbers (p[0], h_), numbers (p[1], h_) };
        for (std::size_t i = 0; i < to_.size(); ++i) to_[i] = D2 (n[0][i], n[1][i]);
        left_ = samples;
        if (samples <= 0) now_ = to_;
        else for (std::size_t i = 0; i < to_.size(); ++i) step_[i] = (to_[i] - now_[i]) * D2 (1.0 / samples);
    }
    void clear() noexcept
    {
        if (left_ > 0) { now_ = to_; left_ = 0; }
        input_ = across_ = diodeC_ = base_ = before_ = D2 (0.0);
        smooth_ = {};
    }
    void search (double near) noexcept { near_ = near; }
    /** So many microseconds without a sound. The capacitors in front of the diodes empty through the diodes' leakage alone, which
        takes some ten seconds: C dv/dt = -leak (e^((v - u) / thermal) - 1), where u is what that current leaves across the feedback.
        Gives how much of the current is left, and all else that isn't at rest yet hangs on that. */
    D2 slept (double t) noexcept
    {
        static constexpr double kEach = 5e5;
        double by[4];
        for (const int side : { 0, 1 })
        {
            const auto of = [side] (D2 x) { return side == 0 ? x.left() : x.right(); };
            const double v = std::abs (of (diodeC_)), u = std::abs (of (across_)), perC = of (now_[5]) / h_;
            const auto current = [] (double x) { return kSilicon.leak * std::expm1 (x / kSilicon.thermal); };
            double x = std::max (0.0, v - u);
            const double first = current (x), behind = first > 0 ? u / first : 0; // kilohm
            double left = t;
            for (int i = 0; i < 100 && left > 0 && x > 1e-9; ++i)
            {
                const double step = i < 99 ? std::min (left, kEach) : left;
                const auto falls = [&] (double y) { return current (y) * perC / (1 + behind * (kSilicon.leak + current (y)) / kSilicon.thermal) / y; };
                x *= std::exp (-step * falls (x * std::exp (-0.5 * step * falls (x))));
                left -= step;
            }
            by[side] = first > 0 ? current (x) / first : 1;
            const double now = std::copysign (x + behind * current (x), of (diodeC_));
            diodeC_ = side == 0 ? D2 (now, diodeC_.right()) : D2 (diodeC_.left(), now);
            by[side + 2] = -std::copysign (x, now);
        }
        const D2 less (by[0], by[1]);
        across_ = across_ * less;
        base_ = base_ * less;
        before_ = before_ * less;
        smooth_.x = D2 (by[2], by[3]);
        smooth_.y = smooth_.y * less;
        smooth_.later = smooth_.later * less;
        input_ = input_ * D2 (by[0]); // both hang on the first one, whose output feeds the second
        return less;
    }

    D2 operator() (D2 in) noexcept
    {
        if (left_ > 0)
        {
            if (--left_ == 0) now_ = to_;
            else
            {
                for (std::size_t i = 0; i < now_.size(); ++i) now_[i] = now_[i] + step_[i];
                // The current at rest and its logarithm don't go along one straight line, and what is between them would be a thump.
                const D2 q = now_[8] * now_[7] * D2 (1 / kVt);
                now_[10] = q + q + D2 (std::log (q.left()), std::log (q.right()));
            }
        }
        const D2 one (1.0), zero (0.0), perSource = now_[0], perBase = now_[2], feed = now_[3], load = now_[6], idle = now_[8], shift = now_[10];
        const D2 comes = (in - input_) * perSource, held = now_[4] * across_;
        D2 low (-20.0), high (20.0), base = base_ + base_ - before_, u, current, collector, open;
        for (int round = 1; ; ++round)
        {
            // The transistor, straight around this guess
            const D2 w = omega ((base - idle * now_[7]) * D2 (1 / kVt) + shift);
            const D2 now = w * now_[9], g = w / ((one + w) * now_[7]), rest = now - idle - g * base;
            const D2 b = one / (perBase + g * D2 (1 / kBeta)), a = (comes - rest * D2 (1 / kBeta)) * b, gain = load * g + one;
            // In front of the feedback stand `free` volts behind `inner` kilohms, and in front of the diodes
            const D2 free = zero - load * rest - gain * a, inner = gain * b + load, per = one / (one + inner * feed);
            const D2 r = inner * per;
            open = (free + inner * held) * per - diodeC_;
            const D2 e = diodes (open, r);
            current = (open - e) * (one + inner * feed) * (one / inner);
            u = e + diodeC_;
            const D2 all = feed * u - held + current;
            const D2 next = a + b * all;
            collector = max (zero - load * (rest + g * next + all), zero - now_[12]);
            const D2 by = next - base;
            if (biggest (abs (by)) < near_ || round == 60) { base = next; break; }
            low = pick (by, zero, base, low);
            high = pick (zero, by, base, high);
            const D2 middle = (low + high) * D2 (0.5), at = round % 6 == 0 ? middle : next;
            base = pick (low, at, middle, pick (at, high, middle, at));
        }
        before_ = base_;
        base_ = base;
        across_ = max (u, zero - now_[12] - base);
        diodeC_ = diodeC_ + current * now_[5];
        input_ = input_ + (comes - base * perSource) * now_[1];
        // Where the diodes are full on the output hardly moves, and all of the way between lies within half a volt.
        const D2 inside = max (min (open, D2 (kKnee)), D2 (-kKnee));
        return smooth_ ({ open, inside }, collector);
    }

    static constexpr double kVt = 0.025865, kBeta = 600, kIs = 5.911e-12, kKnee = 0.6;
    static std::array<double, 15> numbers (const Parts& p, double h) noexcept
    {
        const double source = p.source + h / (2 * p.inputC), re = p.emitter * (1 + 1 / kBeta) + 0.1 / kBeta;
        // The current at rest just as the table has it, or a hair of it would creep out of every start
        const double shift = std::log (p.idle * re / kVt) + 2 * p.idle * re / kVt, rests = omegaTable().omega (D1 (shift - p.idle * re / kVt)).v * kVt / re;
        // and what the diodes have in front of them at rest: its logarithm is taken from there
        const double share = kVt * rests * re / kVt, g = rests / (kVt + share), feed = 1 / p.feedback + p.feedbackC / h;
        const double b = 1 / (1 / source + 1 / p.toGround + g / kBeta), inner = (p.load * g + 1) * b + p.load, near = inner / (1 + inner * feed);
        return { 1 / source, h / p.inputC, 1 / source + 1 / p.toGround, 1 / p.feedback + p.feedbackC / h, p.feedbackC / h, p.diodes > 0 ? h / p.diodes : 0,
                 p.load, re, rests, kVt / re, shift - (p.idle - rests) * re / kVt, p.diodes > 0 ? 1.0 : 0.0, p.collector - 0.25, 1 / near, std::log (near * kSilicon.leak / kSilicon.thermal) };
    }
    
private:
    D2 omega (D2 z) const noexcept { return omega_->omega (z); }
    /** The voltage across the pair when `open` stands behind r. */
    D2 diodes (D2 open, D2 r) const noexcept
    {
        const D2 leak = r * D2 (kSilicon.leak), vt (kSilicon.thermal);
        // r is nearly always that of the feedback's capacitor, so its logarithm needs no table
        const D2 x = r * now_[13] - D2 (1.0), log = x * (D2 (1.0) - x * (D2 (0.5) - x * (D2 (1.0 / 3) - x * D2 (0.25))));
        const D2 size = abs (open), z = (size + leak) * D2 (1 / kSilicon.thermal) + log + now_[14];
        const D2 v = max (size + leak - vt * omega (z), D2 (0.0));
        return pick (open, D2 (0.0), v, D2 (0.0) - v);
    }

    const GridCurrent* omega_ = nullptr;
    double h_ = 5.2, near_ = 2e-4;
    std::array<D2, 15> now_ {}, to_ {}, step_ {};
    int left_ = 0;
    D2 input_, across_, diodeC_, base_, before_; ///< the last two answers: the first guess goes on in a straight line
    SmoothRamp<D2> smooth_;
};

/** The same without diodes, for the first and the last one. Then all but the transistor is straight, and that has one
    formula together with what stands around it (Wright's omega once more), so nothing is searched. */
class Straight
{
public:
    using Parts = Inverters::Parts;
    void prepare (double h) noexcept { h_ = h; omega_ = &omegaTable(); }
    void go (const std::array<Parts, 2>& p, int samples) noexcept
    {
        const auto a = numbers (p[0]), b = numbers (p[1]);
        for (std::size_t i = 0; i < to_.size(); ++i) to_[i] = D2 (a[i], b[i]);
        left_ = samples;
        if (samples <= 0) { now_ = to_; settle(); }
        else for (std::size_t i = 0; i < to_.size(); ++i) step_[i] = (to_[i] - now_[i]) * D2 (1.0 / samples);
    }
    void clear() noexcept
    {
        if (left_ > 0) { now_ = to_; left_ = 0; settle(); }
        input_ = across_ = last_ = before_ = D2 (0.0);
    }
    /** All that isn't at rest yet, to this share. */
    void fades (D2 by) noexcept { for (auto* v : { &input_, &across_, &last_, &before_ }) *v = *v * by; }
    D2 operator() (D2 in) noexcept
    {
        if (left_ > 0) { if (--left_ == 0) now_ = to_; else for (std::size_t i = 0; i < now_.size(); ++i) now_[i] = now_[i] + step_[i]; settle(); }
        const D2 comes = (in - input_) * now_[0], held = now_[4] * across_;
        // What would stand at the base without the transistor
        const D2 open = (comes - held * per_) * perAll_;
        const D2 current = omega_->omega (open * D2 (1 / Inverters::kVt) + shift_) * scale_ - rests_, base = open - current * pulls_;
        const D2 back = D2 (0.0) - (now_[3] * (now_[5] * current + base) + held) * per_;   // through the feedback, to the base
        const D2 free = D2 (0.0) - now_[5] * (current + back), least = D2 (0.0) - now_[9];
        across_ = max (free - base, least - base);
        input_ = input_ + (comes - base * now_[0]) * now_[1];
        // Smoothed like those with diodes, a triangle two steps wide
        const D2 y = max (free, least), out = (before_ + y) * D2 (1.0 / 6) + last_ * D2 (2.0 / 3);
        before_ = last_;
        last_ = y;
        return out;
    }

private:
    std::array<double, 10> numbers (const Parts& p) const noexcept
    {
        const auto n = Inverters::numbers (p, h_);
        return { n[0], n[1], n[2], n[3], n[4], n[6], n[7], n[8], n[10], n[12] };
    }
    void settle() noexcept
    {
        const D2 one (1.0), feed = now_[3], load = now_[5], re = now_[6];
        per_ = one / (one + load * feed);
        perAll_ = one / (now_[2] + feed * per_);
        pulls_ = (D2 (1 / Inverters::kBeta) + feed * load * per_) * perAll_;        // V at the base for each mA of the collector
        const D2 all = re + pulls_, k = all / re;
        scale_ = D2 (Inverters::kVt) / all;
        shift_ = now_[8] + (now_[7] * pulls_ - now_[7] * re) * D2 (1 / Inverters::kVt) + D2 (std::log (k.left()), std::log (k.right()));
        rests_ = omega_->omega (shift_) * scale_; // the current at rest just as the table has it here
    }
    const GridCurrent* omega_ = nullptr;
    double h_ = 5.2;
    std::array<D2, 10> now_ {}, to_ {}, step_ {};
    int left_ = 0;
    D2 per_, perAll_, pulls_, scale_, shift_, rests_;
    D2 input_, across_, last_, before_;
};

/** Halla's Wall: the four transistors of the seventies' sustaining fuzz. The first makes it loud, the second and the third
    clip softly with silicon diodes in their feedback, then a tone control that is only a low and a high pass with a
    gap between them, and the last brings the level back. Part values from the published drawings of its second version. Tear
    is the 100 k from the clipping transistors' bases to ground: with less of it they stand near the top of the supply,
    have no room there, and cut one half of the wave off. */
class WallCircuit
{
public:
    static constexpr int kKnobs = 5;
    static constexpr bool kMatched = true;
    static constexpr Loud<4> kLoud { {
        { 4.6, 5.2, 5.6, 5.9, 6.0, 6.1, 6.2, 6.3, 6.5 },
        { 6.3, 6.3, 6.3, 6.3, 6.3, 6.3, 6.3, 6.1, 4.8 },
        { 2.8, 2.9, 3.2, 3.8, 4.5, 5.5, 6.8, 8.3, 10.2 },
        { 12.1, 11.9, 11.3, 10.3, 9.1, 7.5, 5.7, 4.1, 4.7 },
    } };
    using Knobs = std::array<double, 4>;    ///< Fuzz, Tear, Body, Tone

    /** What a clipping transistor with this current at rest is to the one before it, in kilohm: its 10 k and, at low notes, what
        its feedback leaves of its base. High notes find only the 10 k; `share` of the rest is a middle for all. */
    static double into (double current, double ground, double share) noexcept
    {
        const double foot = 0.1 + 0.025865 / current;
        return 10 + share * beside (470 / (1 + 6 / foot), beside (ground, 600 * foot));
    }
    static constexpr double kStack = 161;   ///< kilohm through the tone control to the ground, which the third one's current feels
    static constexpr double beside (double a, double b) noexcept { return a * b / (a + b); }
    static double toGround (double tear) noexcept { return 100 * std::pow (0.2, tear - 0.4); }
    /** The current at rest, and the collector's voltage. */
    static std::array<double, 2> idle (double toGround, double feedback, double load, double emitter, double supply = 9) noexcept
    {
        static constexpr double kVt = 0.025865, kBeta = 600, kIs = 5.911e-12;
        const double i = root (1e-6, supply / load, [&] (double x)
        {
            const double base = kVt * std::log (x / kIs) + x * emitter * (1 + 1 / kBeta) + 0.1 * x / kBeta;
            return supply - (x + base / toGround + x / kBeta) * load - (base / toGround + x / kBeta) * feedback - base;
        });
        const double base = kVt * std::log (i / kIs) + i * emitter;
        return { i, base + (base / toGround + i / kBeta) * feedback - i * emitter };
    }

    void prepare (double rate, double fine) noexcept
    {
        rate_ = rate;
        for (auto& s : sides_) { s.clips.prepare (1e6 / fine); s.ends.prepare (1e6 / fine); s.out.set (100, 100, 1e6 / fine); }
        h_ = 1e6 / fine;
        patience_ = static_cast<int> (3 * fine);
        clear();
    }
    void clear() noexcept
    {
        for (auto& s : sides_) { s.clips.clear(); s.ends.clear(); s.tone.clear(); s.out.clear(); s.last = {}; }
        if (turn_.left > 0) turn_.go (turn_.to, 0);
        apart_ = false;
        same_ = 0;
        low_.clear();
        scoop_.clear();
    }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        const double turn = 0.01 + 0.99 * k[0], ground = toGround (k[1]);
        const auto first = idle (100, 470, 10, 0.1), clips = idle (ground, 470, 10, 0.1), pulled = idle (ground, 470, beside (10, kStack), 0.1, 9 * kStack / (10 + kStack));
        // The last one's base stands on 430 k and 100 k across the supply.
        const double base = 9 * 100.0 / 530, last = root (0, 2, [&] (double i) { return base - i / 600 * 81.1 - 0.025865 * std::log (std::max (i, 1e-9) / 5.911e-12) - i * 2.2; });
        const Inverters::Parts booster { 39, 100, 100, 470, 0.5, 0, beside (10, 100 * (1 - turn) + beside (100 * turn, 10)), 0.1, first[0], first[1] };
        const Inverters::Parts clip1 { 10 + 100 * turn * (1 - turn), 100, ground, 470, 0.5, 1000, beside (10, into (pulled[0], ground, 0.8)), 0.1, clips[0], clips[1] };
        const Inverters::Parts clip2 { 10, 100, ground, 470, 0.5, 1000, 7.2, 0.1, pulled[0], pulled[1] };
        const Inverters::Parts recovery { 0.001, 100, 1 / (1 / 100.0 + 1 / 430.0), 1e6, 0, 0, 9.1, 2.2, last, 9 - 10 * last - 2.2 * last };
        for (auto& s : sides_)
        {
            s.ends.go ({ booster, recovery }, n);
            s.clips.go ({ clip1, clip2 }, n);
            s.tone.go (stack (k[3]), n);
        }
        turn_.go (turn, n);
        low_.go (tkt::tone::lowShelf (120, 14 * k[2] - 7, rate_), samples);
        scoop_.go (tkt::tone::bell (700, 14 * k[2] - 7, 0.6, rate_), samples);
    }
    D2 step (D2 in) noexcept
    {
        const double turn = turn_.next(), l = in.left(), r = in.right();
        if (l != r) { if (! apart_) { sides_[1] = sides_[0]; apart_ = true; } same_ = 0; }
        else if (apart_ && ++same_ > patience_) apart_ = false;
        const double y = sides_[0].step (l, turn);
        return apart_ ? D2 (y, sides_[1].step (r, turn)) : D2 (y);
    }
    D2 after (D2 y) noexcept { return scoop_ (low_ (y)); }
    /** What a PedalRig calls when it wakes. */
    void slept (double t) noexcept
    {
        for (auto& s : sides_)
        {
            const D2 less = s.clips.slept (t);
            s.ends.fades (bothRight (less));
            s.tone.z1 = s.tone.z1 * bothRight (less);
            s.tone.z2 = s.tone.z2 * bothRight (less);
            s.out.held = s.out.held * bothRight (less);
            s.last[1] *= less.left();
            s.last[2] *= less.right();
        }
    }
    void search (double near) noexcept { for (auto& s : sides_) s.clips.search (near); }

private:
    /** 39 k and 10 nF to ground at one end of a 100 k pot, 4 nF and 22 k to ground at the other, 81 k behind its wiper. */
    tkt::tone::Coefs stack (double tone) const noexcept
    {
        const double ra = 100 * tone + 0.01, rb = 100 * (1 - tone) + 0.01, d = 1 / ra + 1 / rb + 1 / 81.0;
        const double a1 = 1 / 39.0 + 1 / ra - 1 / (ra * ra * d), a2 = 1 / 22.0 + 1 / rb - 1 / (rb * rb * d), m = 1 / (ra * rb * d);
        const double pa = 1 / (ra * d), pb = 1 / (rb * d);
        return fromS (pa * a2 / 39 + pb * m / 39, pa * (4 / 39.0 + 4 * m) + pb * 4 * a1, pb * 40, a1 * a2 - m * m, 10 * a2 + 4 * a1, 40, h_);
    }
    struct Side
    {
        Straight ends;      ///< the first and the last transistor
        Inverters clips;    ///< and the two between them
        tkt::tone::Biquad tone;
        Couple out;
        std::array<double, 3> last {};
        /** Each transistor works on what the one before it gave a step ago, 5 microseconds. */
        double step (double in, double turn) noexcept
        {
            const D2 a = ends (D2 (in, last[2])), b = clips (D2 (last[0] * turn, last[1]));
            last = { a.left(), b.left(), tone (D2 (b.right())).left() };
            return out (D2 (a.right())).left();
        }
    };
    std::array<Side, 2> sides_;
    double rate_ = 48000, h_ = 5.2;
    bool apart_ = false;
    int same_ = 0, patience_ = 0;
    Ramp turn_;
    tkt::tone::Biquad low_, scoop_;
};

} // namespace poljin::drive
