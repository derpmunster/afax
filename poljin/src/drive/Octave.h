#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Halla's Octave: an amplifier drives a transformer whose two ends go through a germanium diode each into one load, so
    both halves of a wave come out upwards and the note an octave higher. That second half is the sixties' octave fuzz; the
    amplifier in front is an op-amp on 9 V in the place of its transistors. Tear holds the diodes back by a voltage: soft
    sounds don't get past it, and a dying note chokes. The transformer passes up to 13 kHz, as small ones do by their leakage.
    Without that the notch where a square wave turns over lasts a microsecond, and no rate here can hold it.

    Both diodes and the load have one formula: with a = the diodes' thermal voltage, x e^x = 2 R Is / a cosh (v / a) e^((2 R Is - tear) / a)
    gives x = R (i + 2 Is) / a. It hangs on v and on Tear alone, so there is a table for each of some places of Tear, and
    between two of them a straight line. */
class OctaveCircuit
{
public:
    static constexpr int kKnobs = 5;
    static constexpr bool kMatched = true;
    static constexpr Loud<4> kLoud { {
        { 9.4, 9.9, 11.5, 13.7, 15.8, 16.4, 15.6, 13.8, 11.7 },
        { 14.5, 14.5, 14.5, 14.5, 14.5, 14.5, 14.3, 14.0, 13.2 },
        { 12.5, 12.6, 12.7, 12.9, 13.2, 13.9, 14.8, 16.4, 18.7 },
        { 12.8, 12.8, 12.9, 13.1, 13.4, 13.9, 14.8, 16.3, 18.6 },
    } };
    using Knobs = std::array<double, 4>;    ///< Fuzz, Tear, Body, Tone

    static double leg (double fuzz) noexcept { return std::pow (100.0, 1 - fuzz); }
    static double held (double tear) noexcept { return 1.2 * tear * tear; }

    void prepare (double rate, double fine) noexcept
    {
        rate_ = rate;
        const double h = 1e6 / fine;
        tables_ = &tables();
        in_.set (100, 1000, h);
        amp_.prepare (h, -4.2, 4.2);
        first_.set (1000, 100, h);
        out_.set (1000, 100, h);
        transformer_.go (12, 1, h, 0);
        clear();
    }
    void clear() noexcept
    {
        in_.clear(); transformer_.clear(); amp_.clear(); first_.clear(); low_.clear(); tone_.clear();
        if (tear_.left > 0) tear_.go (tear_.to, 0);
        const auto now = look (D2 (0.0));
        mean_.start (now.y, now.area, now.deep);
        out_.held = now.y;
    }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        amp_.go ({ 470, 0.1, 1e6, leg (k[0]), 1000 }, n);
        tear_.go (k[1] * kPlaces, n);
        low_.go (tkt::tone::lowShelf (180, 16 * k[2] - 8, rate_), samples);
        tone_.go (tkt::tone::highShelf (1200, 18 * k[3] - 9, rate_), samples);
    }
    D2 step (D2 in) noexcept
    {
        if (tear_.left > 0)
        {
            // The areas are differences along one curve, so when the curve moves, the last point has to come along. So does what
            // comes out at rest: Tear lifts it by up to a volt, which would be a thump behind the capacitor there.
            const D2 before = look (D2 (0.0)).y;
            tear_.next();
            const D2 lifts = look (D2 (0.0)).y - before;
            out_.held = out_.held + lifts;
            mean_.later = mean_.later + lifts * D2 (0.5);
            const auto last = look (mean_.x);
            mean_.y = last.y; mean_.area = last.area; mean_.deep = last.deep;
        }
        const D2 v = transformer_ (first_ (amp_ (in_ (in))));
        const auto now = look (v);
        return out_ (mean_ (D2 (0.0), v, now.y, now.area, now.deep));
    }
    D2 after (D2 y) noexcept { return tone_ (low_ (y)); }

private:
    static constexpr int kPlaces = 20;
    static constexpr double kLoad = 22, kAll = 24.2, kLeak = 2.6e-3, kThermal = 1.6 * 0.025852;
    using Tables = std::array<DeepCurve, kPlaces + 1>;
    static const Tables& tables()
    {
        static const Tables all = []
        {
            Tables t;
            for (int k = 0; k <= kPlaces; ++k)
            {
                const double back = held (static_cast<double> (k) / kPlaces);
                t[static_cast<std::size_t> (k)] = DeepCurve (9, 1024, [back] (double v)
                {
                    const double c = 2 * kAll * kLeak / kThermal, z = std::log (c / 2) + c + (v - back) / kThermal + std::log1p (std::exp (-2 * v / kThermal));
                    double x = z > 1 ? z - std::log (z) : std::exp (z); // x + ln x = z, by Newton's steps in ln x
                    double l = std::log (x);
                    for (int i = 0; i < 40; ++i) l -= (std::exp (l) + l - z) / (std::exp (l) + 1);
                    x = std::exp (l);
                    return back + kLoad * (x * kThermal / kAll - 2 * kLeak);
                });
            }
            return t;
        }();
        return all;
    }
    DeepCurve::Point look (D2 v) const noexcept
    {
        const D2 size = abs (v), zero (0.0);
        const int k = std::clamp (static_cast<int> (tear_.now), 0, kPlaces - 1);
        const double t = tear_.now - k;
        auto p = (*tables_)[static_cast<std::size_t> (k)] (size);
        if (t > 1e-9)
        {
            const auto q = (*tables_)[static_cast<std::size_t> (k) + 1] (size);
            const D2 by (t);
            p = { p.y + by * (q.y - p.y), p.area + by * (q.area - p.area), p.deep + by * (q.deep - p.deep) };
        }
        p.area = pick (v, zero, p.area, zero - p.area);
        return p;
    }

    const Tables* tables_ = nullptr;
    double rate_ = 48000;
    Ramp tear_;
    Couple in_, first_, out_;
    Dull transformer_;
    OpAmp amp_;
    Smooth mean_;
    tkt::tone::Biquad low_, tone_;
};

} // namespace poljin::drive
