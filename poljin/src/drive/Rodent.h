#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Ahjo's Rodent: an old, slow op-amp with up to 67 dB of gain, whose output can't move faster than 0.3 V in a microsecond,
    into two silicon diodes to ground, and behind them one resistance and 3.3 nF that sweep from bright to very dark. High is
    that sweep; Low and Mid stand behind the circuit and do nothing in the middle.

    The op-amp is its input pair and one capacitor: dV/dt = 0.3 V/us tanh (difference / 52 mV), which gives both the slew
    rate and the 0.9 MHz of gain-bandwidth of the data sheet. */
class RodentCircuit
{
public:
    static constexpr int kKnobs = 5;
    static constexpr bool kMatched = true;
    static constexpr Loud<4> kLoud { {
        { 1.4, 3.2, 6.0, 7.7, 8.8, 9.5, 9.9, 10.1, 10.2 },
        { 8.7, 8.7, 8.8, 8.9, 9.2, 9.6, 10.2, 11.1, 12.5 },
        { 6.0, 6.1, 6.4, 7.0, 7.8, 8.9, 10.5, 12.7, 15.7 },
        { 7.9, 8.0, 8.3, 8.7, 9.2, 9.7, 10.0, 10.2, 10.2 },
    } };
    using Knobs = std::array<double, 4>;    ///< Gain, Low, Mid, High

    static double feedback (double gain) noexcept { const double k = 2 * std::log (1 / 0.12 - 1); return 0.1 + 100 * (std::exp (k * gain) - 1) / (std::exp (k) - 1); }
    static double dark (double high) noexcept { return 1.5 + 100 * (1 - high) * (1 - high) * (1 - high); }

    void prepare (double rate, double fine) noexcept
    {
        rate_ = rate;
        h_ = 1e6 / fine;
        in_.set (22, 1000, h_);
        hiss_.go (1, 1, h_, 0);
        clip_.prepare (4700, 1, 100, kSilicon, kSilicon, h_);
        out_.set (1000, 100, h_);
        next_.set (1000, 32, 1e6 / rate); // 5 Hz
        tanh_ = &table();
        middle_ = tanh_->area (tanh_->find (D1 (0.0))).v;
        clear();
    }
    void clear() noexcept
    {
        in_.clear(); hiss_.clear(); clip_.clear(); dark_.clear(); out_.clear(); next_.clear(); low_.clear(); mid_.clear();
        v_ = pulls_ = area_ = u_ = aim_ = feedbackV_ = leg1V_ = leg2V_ = D2 (0.0);
        if (feedback_.left > 0) { feedback_.go (feedback_.to, 0); }
        settle();
    }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        feedback_.go (1 / feedback (k[0]), n);
        if (n == 0) settle();
        dark_.go (3.3, dark (k[3]), h_, n);
        low_.go (tkt::tone::lowShelf (140, 20 * k[1] - 10, rate_), samples);
        mid_.go (tkt::tone::bell (650, 20 * k[2] - 10, 0.6, rate_), samples);
    }
    D2 step (D2 in) noexcept { return out_ (dark_ (clip_ (amp (hiss_ (in_ (in))), dark_.draws))); }
    /** The capacitors at the op-amp's legs empty through its feedback in most of a second, and that creeps through the one behind it.
        What a pedal feeds has a capacitor of its own, which keeps it out. */
    D2 after (D2 y) noexcept { return mid_ (low_ (next_ (y))); }
    /** For the tests: how near an answer must be, in units of 52 mV at the inputs. */
    void search (double near) noexcept { near_ = near; }

private:
    static constexpr double kSlew = 0.3, kPair = 2 * 0.025852, kC = 0.1, kRail = 4.3;
    static constexpr double kLeg1 = 0.047, kLeg1C = 2200, kLeg2 = 0.56, kLeg2C = 4700;
    static const Curve& table() { static const Curve c (-16, 16, 1024, [] (double x) { return std::tanh (x); }); return c; }

    void settle() noexcept
    {
        store_ = 2 * kC / h_;
        leg1_ = 1 / (kLeg1 + h_ / (2 * kLeg1C));
        leg2_ = 1 / (kLeg2 + h_ / (2 * kLeg2C));
        all_ = 1 / (feedback_.now + store_ + leg1_ + leg2_);
        share_ = (feedback_.now + store_) * all_;       // of the output that comes back at once
        // Between the trapezoid rule, right for a slow loop, and the end of the step alone, right for one that is far
        // quicker than a step. This share is exact for a straight loop of any speed.
        const double x = std::max (1e-6, h_ * kSlew / kPair * share_);
        ends_ = x < 1e-3 ? 0.5 : 1 / (1 - std::exp (-x)) - 1 / x;
        gain_ = h_ * kSlew * share_ / kPair;
    }
    Railed amp (D2 in) noexcept
    {
        if (feedback_.left > 0) { feedback_.next(); settle(); }
        // The lower input stands at share v + rest. v moves by h slew times a mix of the mean of tanh on the way of u, which
        // keeps false tones out, and of tanh u at the end.
        const D2 rest = (D2 (leg1_) * leg1V_ + D2 (leg2_) * leg2V_ - D2 (store_) * feedbackV_) * D2 (all_);
        const D2 aim = (in - rest - D2 (share_) * v_) * D2 (1 / kPair);
        const D2 pull = solve (aim);
        const D2 open = v_ + D2 (h_ * kSlew) * pull;
        const D2 last = v_;
        v_ = max (min (open, D2 (kRail)), D2 (-kRail));
        if (biggest (abs (open - v_)) > 0)
        {
            // It came to a rail on the way. There the inputs stand further apart than the search thought.
            const D2 no (0.0), off = abs (open - v_), u = aim - (v_ - last) * D2 (share_ / kPair);
            D2 area, height;
            settleAt (u, area, height);
            u_ = pick (off, no, u, u_);
            pulls_ = pick (off, no, height, pulls_);
            area_ = pick (off, no, area, area_);
        }
        const D2 lower = D2 (share_) * v_ + rest;
        leg1V_ = leg1V_ + (lower - leg1V_) * D2 (leg1_ * h_ / kLeg1C);
        leg2V_ = leg2V_ + (lower - leg2V_) * D2 (leg2_ * h_ / kLeg2C);
        feedbackV_ = D2 (2.0) * (v_ - lower) - feedbackV_;
        return { open, v_ };
    }
    void settleAt (D2 u, D2& area, D2& height) const noexcept
    {
        const auto s = tanh_->find (u);
        height = Curve::height (s);
        area = tanh_->area (s) - D2 (middle_) + (u - s.x) * height;
    }
    /** u + gain pull (u) = aim, where pull lies between -1 and 1 and rises with u. So there is one answer, within `gain` of
        the aim. Newton's steps, held between the nearest two values that were tried; every fourth halves what is left. */
    D2 solve (D2 aim) noexcept
    {
        const D2 g (gain_), one (1.0), zero (0.0), half (0.5), end (2 * ends_ - 1), mean (2 - 2 * ends_);
        // At a rail the output waits until u has changed its sign, somewhere within a step, and only what comes after counts.
        const D2 stuck = pick (abs (v_), D2 (kRail - 1e-9), pick (v_ * pulls_, zero, one, zero), zero), side = v_;
        const D2 from = area_ * (one - stuck);
        D2 low = aim - g, high = aim + g, u = max (min (u_ + aim - aim_, high), low), height, area, pull; // most often within a hair already
        aim_ = aim;
        for (int round = 1; ; ++round)
        {
            const auto s = tanh_->find (u);
            const D2 slope = tanh_->slope (s);
            height = Curve::height (s);
            // Past the table's end tanh is 1, and its area goes on in a straight line.
            area = tanh_->area (s) - D2 (middle_) + (u - s.x) * height;
            const D2 by = u - u_, small = pick (D2 (1e-3), abs (by), one, D2 (0.0)), over = one / (by + small);
            const D2 way = pick (small, half, (height + pulls_) * half, (area - from) * over);
            const D2 lean = pick (small, half, slope * half, (height - way) * over);
            const D2 counts = one - pick (u * side, zero, stuck, zero);
            pull = (way * mean + height * end) * counts;
            const D2 wrong = u + g * pull - aim, tilt = max (lean * mean + slope * end, zero) * counts;
            D2 next = u - wrong / (one + g * tilt);
            low = pick (wrong, D2 (0.0), low, u);
            high = pick (wrong, D2 (0.0), u, high);
            const D2 middle = (low + high) * half;
            const bool ends = biggest (abs (wrong)) < near_ * (1 + gain_) || round == 100;
            if (round % 4 == 0 && ! ends) next = middle;
            next = pick (low, next, middle, pick (next, high, middle, next));
            const D2 go = next - u;
            u = next;
            if (! ends) continue;
            // The last step is so small that the pull goes along in a straight line. The area is looked up anew: a hair
            // too much of it would be a jump when the next point falls close to this one.
            pull = pull + tilt * go;
            settleAt (u, area_, pulls_);
            u_ = u;
            break;
        }
        return pull;
    }

    const Curve* tanh_ = nullptr;
    double rate_ = 48000, h_ = 5.2, near_ = 1e-2, middle_ = 0, store_ = 0, leg1_ = 1, leg2_ = 1, all_ = 1, share_ = 1, ends_ = 1, gain_ = 1;
    Ramp feedback_;
    Couple in_, out_, next_;
    Dull hiss_, dark_;
    Shunt clip_;
    tkt::tone::Biquad low_, mid_;
    D2 v_, pulls_, area_, u_, aim_, feedbackV_, leg1V_, leg2V_;
};

} // namespace poljin::drive
