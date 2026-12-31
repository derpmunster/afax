#pragma once
#include "PedalParts.h"

namespace poljin::drive {

/** Pakkanen's Gold: the overdrive of the nineties that mixes the untouched sound with one that is clipped by germanium
    diodes. A pot in front of an op-amp with much gain around 1 kHz, 1 uF and 1 k into the diodes, and an op-amp that adds
    both; the pot has a second track that takes the clean sound back as the first one opens. Then an active treble control.
    Tight moves the corner of the driven part, 82 nF with 2 k at the default, as in the drawing. */
class GoldCircuit
{
public:
    static constexpr int kKnobs = 4;
    static constexpr bool kMatched = true;
    static constexpr Loud<3> kLoud { {
        { 25.7, 26.0, 26.4, 26.5, 26.4, 26.0, 25.3, 24.3, 22.9 },
        { 24.1, 24.2, 24.4, 24.9, 25.5, 26.1, 26.6, 27.0, 27.1 },
        { 26.8, 26.7, 26.7, 26.7, 26.6, 26.6, 26.5, 26.4, 26.3 },
    } };
    using Knobs = std::array<double, 3>;    ///< Drive, Tone, Tight

    void prepare (double, double fine) noexcept
    {
        h_ = 1e6 / fine;
        in_.set (100, 100, h_);
        amp_.prepare (h_, -4.3, 4.3);
        clip_.prepare (1000, 1, kClipped, kGermanium, kGermanium, h_);
        cleanTop_.set (kCleanC, kClean, h_);
        out_.set (4700, 100.56, h_);
        clear();
    }
    void clear() noexcept { in_.clear(); amp_.clear(); clip_.clear(); cleanTop_.clear(); sum_.clear(); out_.clear(); }
    void tune (const Knobs& k, int samples, int fine) noexcept
    {
        const int n = samples * fine;
        turn_.go (0.02 + 0.98 * k[0], n);
        clean_.go (1 - 0.8 * k[0], n);
        amp_.go ({ 422, 0.39, 15, 2, legCapacitor (k[2]) }, n);
        // The adding op-amp: 392 k beside 820 pF. The treble control: 100 k in front and around, and a pot of 10 k between
        // 1.8 k from the input and 4.7 k from the output, its wiper through 3.9 nF to the lower input.
        const double pot = treble (k[1]), a = 1.8 + 10 * (1 - pot), b = 4.7 + 10 * pot, g = 1 / a + 1 / b, c = 3.9, r = 392;
        const double n0 = g / 100, n1 = c / 100 + c / a, d0 = g / 100, d1 = c / 100 + c / b, t = r * 0.82;
        sum_.go (fromS (r * n0, r * n1, 0, d0, d1 + d0 * t, d1 * t, h_), n);
    }
    D2 step (D2 in) noexcept
    {
        const D2 x = in_ (in), clipped = clip_ (amp_.point (x * D2 (turn_.next())));
        // The two ways of the clean sound: 68 k for all of it, and 27 k behind 27 nF.
        const D2 clean = (x * D2 (1 / kCleanAll) + cleanTop_ (x) * D2 (1 / kClean)) * D2 (clean_.next());
        return out_ (sum_ (clipped * D2 (1 / kClipped) + clean));
    }
    static D2 after (D2 y) noexcept { return y; }
    /** The circuit is right, and dark: the adding op-amp takes the highs away from 495 Hz up, as published, and the pot in its middle
        gives back 3 dB of that, of the 18 at its end. So on recorded guitar the middle was 6 dB darker than what went in, where Green
        stays within 1 dB. The middle of Tone is now the pot at eight tenths; both ends are where they were. */
    static double treble (double tone) noexcept { return 1 - std::pow (1 - std::clamp (tone, 0.0, 1.0), 2.3219); }
    static double legCapacitor (double tight) noexcept { return 82 * std::pow (2.65, 0.6 - tight); }

private:
    static constexpr double kClipped = 47, kClean = 27, kCleanC = 27, kCleanAll = 68;
    double h_ = 5.2;
    Couple in_, cleanTop_, out_;
    OpAmp amp_;
    Shunt clip_;
    Ramp turn_, clean_;
    tkt::tone::Biquad sum_;
};

} // namespace poljin::drive
