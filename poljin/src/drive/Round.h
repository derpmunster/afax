#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Halla's Round: the fuzz of the sixties with two germanium transistors, the second one's emitter feeding the first one's
    base. In front stand 10 k, about what a guitar is; they let it clean up when it is played softer. Parts from the
    published drawing: 2.2 uF, 33 k, 8.2 k with 470 ohms, 100 k back, a 1 k pot with 20 uF, 10 nF into 500 k. Tear is the
    100 k: more of it starves the first transistor, and soft sounds no longer get through.

    There are no capacitors inside, so at each moment all of it is one equation in the voltage in front of the first base. A
    base behind a resistance has a formula (Wright's omega), and what comes back from the second emitter only holds the first
    base down, so there is one answer. */
class RoundCircuit
{
public:
    static constexpr int kKnobs = 5;
    static constexpr bool kMatched = true;
    static constexpr Loud<4> kLoud { {
        { -0.7, -0.7, -0.6, -0.5, -0.3, -0.1, 0.1, 0.4, 1.0 },
        { 0.1, 0.1, 0.2, 0.3, 0.3, 0.3, 0.2, -0.3, -1.1 },
        { -1.4, -1.4, -1.3, -1.0, -0.7, -0.1, 0.6, 1.8, 3.4 },
        { -0.2, -0.2, -0.2, -0.1, -0.0, 0.2, 0.5, 1.0, 2.1 },
    } };
    using Knobs = std::array<double, 4>;    ///< Fuzz, Tear, Body, Tone

    static double back (double tear) noexcept { return 100 * std::pow (8.0, tear - 0.4); }

    void prepare (double rate, double fine) noexcept
    {
        rate_ = rate;
        h_ = 1e6 / fine;
        omega_ = &omegaTable();
        logs_ = &logs();
        out_.set (10, 508, h_);
        clear();
    }
    void clear() noexcept
    {
        for (auto* r : { &open_, &back_ }) if (r->left > 0) r->go (r->to, 0);
        settle();
        // The higher the emitter's voltage, the less the second transistor sends there.
        Still at;
        const auto free = [&] (double slow) { return root (0, 1, [&] (double v) { return missing ({ v, slow }).free; }); };
        at.slow = root (0, kSupply, [&] (double slow) { return missing ({ free (slow), slow }).slow; });
        at.free = free (at.slow);
        rests_ = at;
        moves_ = {};
        moving_ = 0;
        slow_ = D2 (at.slow);
        input_ = D2 (0.0 - at.free);
        aim_ = guess_ = eases_ = D2 (0.0);
        const auto rest = answer (D2 (at.free * open1_));
        smooth_.start (rest.way, rest.y);
        out_.held = rest.y;
        rests_.y = rest.y.left();
        low_.clear();
        tone_.clear();
    }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        const double open = 1 / (1 - k[0] + kFoot), feeds = 1 / back (k[1]);
        if (n > 0 && (open != open_.to || feeds != back_.to)) follow (open, feeds, n);
        open_.go (open, n);
        back_.go (feeds, n);
        if (n == 0) settle();
        low_.go (tkt::tone::lowShelf (180, 16 * k[2] - 8, rate_), samples);
        tone_.go (tkt::tone::highShelf (1200, 18 * k[3] - 9, rate_), samples);
    }
    D2 step (D2 in) noexcept
    {
        if (open_.left > 0 || back_.left > 0) { open_.next(); back_.next(); settle(); }
        if (moving_ > 0)
        {
            --moving_;
            input_ = input_ - D2 (moves_.free);
            slow_ = slow_ + D2 (moves_.slow);
            out_.held = out_.held + D2 (moves_.y);
        }
        const D2 free = in - input_, a = free * D2 (open1_);
        const auto now = answer (a);
        const D2 base = now.x - now.base * D2 (first_);
        input_ = input_ + (free - base) * D2 (h_ / (kInputC * (kGuitar + h_ / (2 * kInputC))));
        slow_ = slow_ + (now.emitter - slow_ * D2 (perFoot_)) * D2 (h_ / kFootC);
        return out_ (smooth_ (now.way, now.y));
    }
    D2 after (D2 y) noexcept { return tone_ (low_ (y)); }
    /** For the tests: how near an answer must be, in volts at the first base. */
    void search (double near) noexcept { near_ = near; }

private:
    // mA, V, kilohm, nF. The transistor: 2 uA, 90 and 8, 50 ohms at the base.
    static constexpr double kBeta = 90, kIs = 2e-3, kStart = kIs / kBeta, kLeak = kIs / 8, kBaseR = 0.05, kVt = 0.025865;
    static constexpr double kSupply = 9, kPlate = 33, kLoad = 8.67, kTap = 0.47 / 8.67, kGuitar = 10, kInputC = 2200, kFootC = 20000;
    static constexpr double kBack = 8, kFilled = 0.272, kBothShare = 1 / kBeta + 1 / (kBack + 1); ///< mA through 33 k; and of kIs, for each mA there
    static constexpr double kFoot = 0.05;    ///< about a transistor's own resistance at its emitter
    static constexpr double kSaturated = 0.05, kShut = 0.01; ///< V from emitter to collector, and mA that count as none

    /** kVt ln (first collector's current / its start), against that collector's voltage. */
    static const Curve& logs() { static const Curve c (0, 8.9, 512, [] (double v) { return kVt * std::log (((kSupply - v) / kPlate - kLeak) / kIs); }); return c; }

    void settle() noexcept
    {
        const double source = kGuitar + h_ / (2 * kInputC);
        first_ = 1 / (1 / source + back_.now);          // what the first base sees
        open1_ = first_ / source;
        share_ = first_ * back_.now;                    // of the second emitter's voltage that comes back
        r1_ = first_ + kBaseR;
        shift1_ = std::log (kStart * r1_ / kVt) + (kStart + kLeak) * r1_ / kVt;
        shift3_ = std::log (kIs * kBothShare * r1_ / kVt) + kFilled / (kBack + 1) * r1_ / kVt;
        // A ninth of what goes back through a collector comes from the base, and what stands before the base gives way to it.
        const auto knee = [] (double load, double source, double base) { const double w = source * base / kVt; return std::log (load * kIs * (1 + 1 / kBack) * (1 + kBeta / (kBack + 1) * w / (1 + w)) / kVt); };
        shift5_ = knee (kPlate, r1_, kFilled / kBeta);
        rt_ = std::max (0.0, 1 / open_.now - kFoot);
        const double rt = rt_;
        perBoth_ = 1 / ((kLoad + rt) * (kPlate + rt) - rt * rt);
        foot_ = std::max (1e-3, 1 - rt);
        perFoot_ = 1 / foot_;
        r2_ = kPlate + kBaseR + (kBeta + 1) * rt;
        const double most = (kSupply - 0.5) / (kLoad + rt); // about, for its logarithm
        shift2_ = std::log (kStart * r2_ / kVt) + (kPlate * (kStart + kLeak) + rt * kStart) / kVt;
        shuts_ = kVt * std::log (kShut / kIs) + r2_ * kShut / kBeta;
        fills_ = kVt * std::log (most / kIs);
        shift4_ = knee (kLoad, r2_, most / kBeta);
    }
    struct Answer { D2 x, base, emitter, y; Railed way; };
    /** The circuit without a sound: the first base's voltage, which its capacitor holds, the emitter's, and what comes out. */
    struct Still { double free = 0, slow = 0, y = 0; };
    /** How far from rest it is with these. At rest nothing comes through the capacitors. */
    Still missing (const Still& at) noexcept
    {
        const D2 slow = slow_, aim = aim_, guess = guess_, eases = eases_;
        const double near = near_;
        slow_ = D2 (at.slow);
        aim_ = guess_ = D2 (at.free * open1_);
        eases_ = D2 (0.0);
        near_ = 1e-10;
        const auto a = answer (D2 (at.free * open1_));
        slow_ = slow; aim_ = aim; guess_ = guess; eases_ = eases; near_ = near;
        return { (a.x - a.base * D2 (first_)).left() - at.free, a.emitter.left() * foot_ - at.slow, a.y.left() };
    }
    /** Fuzz and Tear move the points where both transistors rest. The capacitors would need a tenth of a second to go along, and all of
        that would come out as a thump. So they are taken along, over the same steps as the knobs. */
    void follow (double open, double feeds, int samples) noexcept
    {
        const Ramp was[2] { open_, back_ };
        open_.now = open;
        back_.now = feeds;
        settle();
        Still at = rests_;
        // Newton's steps in two unknowns. A knob glides, so the last answer is near.
        for (int round = 0; round < 12; ++round)
        {
            static constexpr double kBit = 1e-6;
            const auto here = missing (at), a = missing ({ at.free + kBit, at.slow }), b = missing ({ at.free, at.slow + kBit });
            at.y = here.y;
            if (std::abs (here.free) + std::abs (here.slow) < 1e-9) break;
            const double ff = (a.free - here.free) / kBit, sf = (a.slow - here.slow) / kBit, fs = (b.free - here.free) / kBit, ss = (b.slow - here.slow) / kBit, all = ff * ss - fs * sf;
            if (std::abs (all) < 1e-9) break;
            at.free = std::clamp (at.free - (here.free * ss - here.slow * fs) / all, at.free - 0.05, at.free + 0.05);
            at.slow = std::clamp (at.slow - (here.slow * ff - here.free * sf) / all, at.slow - 0.5, at.slow + 0.5);
        }
        open_ = was[0];
        back_ = was[1];
        settle();
        moves_ = { (at.free - rests_.free) / samples, (at.slow - rests_.slow) / samples, (at.y - rests_.y) / samples };
        rests_ = at;
        moving_ = samples;
    }
    /** `a`: what would stand at the first base without its current and without the way back. */
    Answer answer (D2 a) noexcept
    {
        const double rt = rt_;
        const D2 one (1.0), zero (0.0), vt (kVt), room = D2 (kSupply - kSaturated) - slow_, most = room * D2 (1 / (kLoad + rt * (1 + 1 / kBeta)));
        const D2 share (share_), up = D2 (kVt * (kBeta + 1) / r2_), filled = slow_ + D2 (rt) * most;
        D2 low = a - D2 (1.0), high = a + share * D2 (kSupply), x = max (min (guess_ + (a - aim_) * eases_, high), low); // as if all went on in a straight line
        Answer now;
        D2 e;
        for (int round = 1; ; ++round)
        {
            const D2 w1 = omega (x * D2 (1 / kVt) + D2 (shift1_));
            const D2 i1 = w1 * D2 (kVt / r1_);
            D2 v1 = D2 (kSupply - kPlate * kLeak) - i1 * D2 (kPlate * kBeta), eases = one;
            // Near its emitter a collector gives back a part of the current, which rounds the corner.
            if (const D2 over = x - i1 * D2 (r1_) - v1; biggest (over) > -0.25)
            {
                const D2 w = omega (over * D2 (1 / kVt) + D2 (shift5_));
                v1 = v1 + w * vt;
                eases = one / (one + w);
            }
            const D2 w2 = omega ((v1 - slow_) * D2 (1 / kVt) + D2 (shift2_));
            const D2 i2 = w2 * D2 (kVt / r2_), wants = i2 * D2 (kBeta) + D2 (kLeak);
            // More than its load lets through it can't take. Then the rest of the base's current goes out of the emitter
            // too, and lifts it: two plain equations.
            const D2 full = pick (wants, most, one, zero), rest = v1 - slow_ - D2 (fills_);
            const D2 flood = max ((rest * D2 (kLoad + rt) - room * D2 (rt)) * D2 (perBoth_), i2);
            const D2 collector = min (wants, min (most, (room * D2 (kPlate + rt) - max (rest, zero) * D2 (rt)) * D2 (perBoth_) + D2 (1e-3)) * full + most * (one - full));
            const D2 out = pick (full, D2 (0.5), collector + flood, up * w2 - D2 (kStart));
            e = slow_ + D2 (rt) * out;
            now.x = x;
            now.base = i1 - D2 (kStart + kLeak);
            if (biggest (i1) > kFilled / kBeta)
            {
                // The first collector is at the ground too. What more comes to the base goes through both its junctions.
                const D2 both = omega (x * D2 (1 / kVt) + D2 (shift3_)) * D2 (kVt / r1_) - D2 (kFilled / (kBack + 1));
                now.base = max (now.base, both);
            }
            now.emitter = out;
            now.y = pick (full, D2 (0.5), zero - D2 (kLoad) * collector - D2 (kSaturated), zero - D2 (kLoad) * wants) * D2 (kTap);
            const D2 wrong = x - a - share * e;
            // How fast the second base's drive and the emitter's current fall when x rises
            const D2 falls1 = D2 (kPlate * kBeta / r1_) * w1 / (one + w1) * eases, less = D2 (1 / r2_) * w2 / (one + w2);
            const D2 falls2 = falls1 * pick (full, D2 (0.5), D2 (1 / (kPlate + rt)), D2 (kBeta + 1) * less), falls = falls2 * D2 (rt);
            if (round == kRounds || biggest (abs (wrong)) < near_)
            {
                // What is left is so little that everything goes along in a straight line.
                const D2 straight = one / (one + share * falls), go = zero - wrong * straight;
                now.x = now.x + go;
                now.base = now.base + go * w1 / ((one + w1) * D2 (r1_));
                now.emitter = now.emitter - go * falls2;
                now.y = now.y + go * falls1 * pick (full, D2 (0.5), zero, less) * D2 (kBeta * kLoad * kTap);
                eases_ = straight;
                break;
            }
            low = pick (wrong, zero, low, x);
            high = pick (wrong, zero, x, high);
            const D2 middle = (low + high) * D2 (0.5), next = round % 4 == 0 ? middle : x - wrong / (one + share * falls);
            x = pick (low, next, middle, pick (next, high, middle, next));
        }
        aim_ = a;
        guess_ = now.x;
        // Before it is full its collector comes down to its base, and what flows back between them rounds that corner.
        const D2 forward = D2 (kSupply) + now.y * D2 (1 / kTap), over = slow_ + D2 (rt) * now.emitter + D2 (fills_) - forward;
        if (biggest (over) > -0.3) now.y = now.y + omega (over * D2 (1 / kVt) + D2 (shift4_)) * D2 (kVt * kTap);
        // Between which voltages in front the second transistor goes from full to shut
        const D2 fullAt = D2 (fills_ + kPlate * kLeak) + filled + most * D2 ((kPlate + kBaseR) / kBeta), shutAt = slow_ + D2 (shuts_);
        const D2 lowRail = before (fullAt) - share * filled, highRail = max (before (shutAt) - share * slow_, lowRail + D2 (1e-6));
        now.way = { a, max (min (a, highRail), lowRail) };
        return now;
    }
    /** What stands in front of the first base when its collector is at v. */
    D2 before (D2 v) const noexcept
    {
        const D2 at = max (min (v, D2 (8.8)), D2 (0.0));
        const D2 i = (D2 (kSupply / kPlate - kLeak) - at * D2 (1 / kPlate)) * D2 (1 / kBeta);
        return (*logs_) (at) + (i - D2 (kStart + kLeak)) * D2 (r1_);
    }
    D2 omega (D2 z) const noexcept { return z.left() == z.right() ? D2 (omega_->omega (D1 (z.left())).v) : omega_->omega (z); }

    static constexpr int kRounds = 120;
    const GridCurrent* omega_ = nullptr;
    const Curve* logs_ = nullptr;
    double rate_ = 48000, h_ = 5.2, near_ = 3e-5, foot_ = 1, perFoot_ = 1, perBoth_ = 1;
    double rt_ = 0, first_ = 9, open1_ = 1, share_ = 0, r1_ = 9, shift1_ = 0, r2_ = 33, shift2_ = 0, shift3_ = 0, shift4_ = 0, shift5_ = 0, shuts_ = 0, fills_ = 0;
    Ramp open_, back_;                      ///< the pot, by what it lets through with the transistor's own 50 ohms, so that a throw is even; and 1 / kilohm back to the base
    D2 input_, slow_;                       ///< the first capacitor, and the emitter's
    D2 aim_, guess_, eases_;                ///< the last answer
    Still rests_, moves_;                   ///< where all of it rests with these knobs, and how that goes along in each step
    int moving_ = 0;
    SmoothRamp<D2> smooth_;
    Couple out_;
    tkt::tone::Biquad low_, tone_;
};

} // namespace poljin::drive
