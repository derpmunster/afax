#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Pakkanen's Blues: two amplifiers built from single transistors, each with a track of the same 250 k pot around it. Such an
    amplifier doesn't rest in the middle of its supply, so it clips one half of the wave earlier. Between them a network
    thins the lows out; behind them two silicon diodes one way and one the other. Then a plain tone control.
    Tight is the capacitor from the first amplifier's lower input to ground.

    OPEN: the parts around the amplifiers. Two sources agree on 1.5 k with 150 nF, 22 k and 47 pF, then 2.2 k with 1 uF, 33 k and 100 pF:
        https://forum.pedalpcb.com/threads/this-week-on-the-breadboard-blues-driver-bd-2-bd-2w-part-4.7544/ (which stage each is in)
        https://madbeanpedals.com/projects/_folders/DistBoostOD/pdf/BlueSteel24.pdf (the parts list of a clone)
    and between them stands a tone stack, treble at nothing and bass all open, with 220 pF, 330 k and 15 k:
        https://forum.pedalpcb.com/threads/two-articles-are-in-contradiction-about-the-bd-2-tonestack-which-one-is-right.17666/
    (its 100 k, 100 nF, 47 nF and 1 M are in the clone's list alone). So built it follows ngspice within 2.2 dB, but folds down false
    tones at -37 dB with Drive at 1, where this one stays under -52, and four times the rate, at four times the cost, gives -56. */
class BluesCircuit
{
public:
    static constexpr int kKnobs = 4;
    static constexpr bool kMatched = true;
    static constexpr Loud<3> kLoud { {
        { -2.5, 0.5, 5.9, 9.0, 10.4, 11.1, 11.4, 11.6, 11.8 },
        { 8.9, 8.9, 9.0, 9.2, 9.4, 9.7, 10.1, 10.6, 11.1 },
        { 11.2, 11.2, 11.2, 11.1, 10.9, 10.6, 10.1, 9.3, 8.3 },
    } };
    using Knobs = std::array<double, 3>;    ///< Drive, Tone, Tight
    static constexpr double kLow1 = -4.4, kHigh1 = 2.6, kLow2 = -2.9, kHigh2 = 4.2;

    void prepare (double, double fine) noexcept
    {
        h_ = 1e6 / fine;
        in_.set (47, 1000, h_);
        one_.prepare (h_, kLow1, kHigh1);
        two_.prepare (h_, kLow2, kHigh2);
        // 47 nF, then 15 k beside 10 nF, and 10 k to ground
        const double c0 = 47, r1 = 15, r2 = 10, t = r1 * 10;
        between_.go (fromS (0, c0 * r2, c0 * r2 * t, 1, t + c0 * (r1 + r2), c0 * r2 * t, h_), 0);
        clip_.prepare (1000, 2.2, 100, twoOf (kSilicon), kSilicon, h_);
        out_.set (1000, 100, h_);
        clear();
    }
    void clear() noexcept { in_.clear(); one_.clear(); two_.clear(); between_.clear(); clip_.clear(); tone_.clear(); out_.clear(); }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        one_.go ({ 4.7 + 250 * k[0], 0.047, 1e6, 3.3, legCapacitor (k[2]) }, n);
        two_.go ({ 10 + 250 * k[0], 0.1, 1e6, 10, 220 }, n);
        tone_.go (10, dull (k[1]), h_, n);
    }
    D2 step (D2 in) noexcept
    {
        return out_ (tone_ (clip_ (two_.point (between_ (one_ (in_ (in)))))));
    }
    static D2 after (D2 y) noexcept { return y; }
    static double legCapacitor (double tight) noexcept { return 47 * std::pow (8.0, 0.6 - tight); }
    static double dull (double tone) noexcept { return 1 + 20 * (1 - tone); }

private:
    double h_ = 5.2;
    Couple in_, out_;
    tkt::tone::Biquad between_;
    OpAmp one_, two_;
    Dull tone_;
    Shunt clip_;
};

} // namespace poljin::drive
