#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Ahjo's Box: the crunch of a British amp in a box, after the type with an op-amp of much gain into two MOSFETs back to
    back. Each of them conducts one way as a square law above 2 V and the other way as a plain diode, and on one side stands a
    germanium diode more. So it clips late, softly and not alike on both sides. A second amplifier with the treble control
    follows; it never comes near its rails and is a plain gain here. Low and Mid stand behind the circuit. */
class BoxCircuit
{
public:
    static constexpr int kKnobs = 5;
    static constexpr bool kMatched = true;
    static constexpr Loud<4> kLoud { {
        { 7.6, 8.1, 9.4, 11.6, 14.5, 17.6, 19.9, 21.1, 21.7 },
        { 19.3, 19.3, 19.4, 19.5, 19.7, 19.9, 20.3, 21.0, 22.0 },
        { 15.6, 15.7, 16.1, 16.7, 17.7, 19.0, 20.9, 23.3, 26.4 },
        { 18.3, 18.4, 18.6, 19.0, 19.4, 19.9, 20.3, 20.6, 20.7 },
    } };
    using Knobs = std::array<double, 4>;    ///< Gain, Low, Mid, High

    static double feedback (double gain) noexcept { const double k = 2 * std::log (1 / 0.12 - 1); return 18 + 1000 * (std::exp (k * gain) - 1) / (std::exp (k) - 1); }
    static double dark (double high) noexcept { return 1 + 33 * (1 - high) * (1 - high); }

    void prepare (double rate, double fine) noexcept
    {
        rate_ = rate;
        h_ = 1e6 / fine;
        tables_ = &tables();
        in_.set (22, 1000, h_);
        amp_.prepare (h_, -4.2, 4.2);
        into_ = h_ / (2 * kC);
        out_.set (1000, 100, h_);
        clear();
    }
    void clear() noexcept { in_.clear(); amp_.clear(); dark_.clear(); out_.clear(); low_.clear(); mid_.clear(); held_ = D2 (0.0); mean_ = {}; }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        // 68 nF: https://aionfx.com/app/files/docs/titan_documentation.pdf, from the fourth version on, which has this one
        // germanium diode, and https://pcbguitarmania.com/wp-content/uploads/2018/02/TOC-2v1-Building-Docs.pdf in all versions.
        amp_.go ({ feedback (k[0]), 0.22, 1e6, 2.2, 68 }, n);
        dark_.go (10, dark (k[3]), h_, n);
        low_.go (tkt::tone::lowShelf (140, 20 * k[1] - 10, rate_), samples);
        mid_.go (tkt::tone::bell (650, 20 * k[2] - 10, 0.6, rate_), samples);
    }
    D2 step (D2 in) noexcept
    {
        const Railed r = amp_.point (in_ (in));
        const D2 zero (0.0), open = r.at - held_, size = abs (open);
        const auto up = tables_->up (size), down = tables_->down (size);
        const D2 y = pick (open, zero, up.y, zero - down.y);
        // The 10 k's own share with the capacitor's half step is a hair more than the table's 10 k, and left out.
        held_ = held_ + (open - y) * D2 (2 * into_ / kR);
        return out_ (dark_ (mean_ (r.open - r.at, open, y, pick (open, zero, up.area, down.area), pick (open, zero, up.deep, zero - down.deep))));
    }
    D2 after (D2 y) noexcept { return mid_ (low_ (y)); }

private:
    static constexpr double kR = 10, kLoad = 100, kC = 1000;
    struct Tables { DeepCurve up, down; };
    /** The volts across the MOSFETs when `open` volts stand behind the 10 k. */
    static const Tables& tables()
    {
        const auto one = [] (double more)
        {
            return DeepCurve (10, 1024, [more] (double open)
            {
                // V for a current of e^l mA; it only rises, so what the 10 k takes with it crosses `open` once.
                const auto across = [more] (double i) { return 2.0 + std::sqrt (2 * i / 100) + 1.1 * 0.025852 * std::log1p (i / 1e-9) + more * (1.6 * 0.025852 * std::log1p (i / 2.6e-3) + 0.0065 * i); };
                if (open * kLoad / (kLoad + kR) <= 2.0) return open * kLoad / (kLoad + kR);
                const double i = root (0, open / kR, [&] (double x) { const double v = across (x); return open - v - kR * (x + v / kLoad); });
                return std::min (open * kLoad / (kLoad + kR), across (i));
            });
        };
        static const Tables t { one (0), one (1) };
        return t;
    }

    const Tables* tables_ = nullptr;
    double rate_ = 48000, h_ = 5.2, into_ = 0;
    Couple in_, out_;
    OpAmp amp_;
    Dull dark_;
    D2 held_;
    Smooth mean_;
    tkt::tone::Biquad low_, mid_;
};

} // namespace poljin::drive
