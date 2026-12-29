#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** The curves of two old equalizers, as filters that may be turned while they play.

    Tube is a circuit without amplifiers in it: resistors, capacitors and a coil that a sound can only lose level in, and a
    tube that makes up for it afterwards. The lows are worked out from that circuit. Boost and cut are two different parts
    of it with different corners, so they don't cancel: together they lift the bottom and take away what lies above.
    Console is a set of active filters: shelves that dip a little before they rise, and a bell. */
struct VintageEq
{
    struct Settings
    {
        bool tube = true;
        float low = 0.0f, lowAt = 60.0f, lowCut = 0.0f;            // dB, Hz, dB (above 0)
        float mid = 0.0f, midAt = 700.0f, high = 0.0f, highAt = 10000.0f, width = 50.0f;
        float highCut = 0.0f, highCutAt = 10000.0f;                // dB (above 0), Hz
    };

    /** One pole and one zero. `rest` is how much of the low-pass is added to the sound. */
    struct Step
    {
        float g = 0.1f, direct = 1.0f, rest = 0.0f;
        std::complex<float> at (std::complex<float> s) const noexcept { return direct + rest * g / (s + g); }
    };
    /** s² + over s + 1 divided by s² + under s + 1. */
    struct Bell
    {
        float g = 0.1f, over = 1.0f, under = 1.0f;
        std::complex<float> at (std::complex<float> s) const noexcept
        {
            const auto x = s / g;
            return (x * x + over * x + 1.0f) / (x * x + under * x + 1.0f);
        }
    };
    struct Shelf
    {
        float g = 0.1f, k = 1.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;
        std::complex<float> at (std::complex<float> s) const noexcept
        {
            const auto x = s / g;
            return m0 + (m1 * x + m2) / (x * x + k * x + 1.0f);
        }
    };

    /** Everything that depends on the settings. */
    struct Design
    {
        Design() = default;
        Design (const Settings& s, double sampleRate) noexcept : tube (s.tube)
        {
            const float sr = (float) sampleRate;
            // Turning Low down in Tube uses the cut of the circuit, as there is no other.
            const float boost = tube ? std::max (0.0f, s.low) : 0.0f, cut = s.lowCut + (tube ? std::max (0.0f, -s.low) : 0.0f);
            designLows (boost, cut, s.lowAt, sr);
            if (! tube)
                low = shelf (false, consoleReach * s.lowAt, 0.8f, s.low, sr);

            const float narrow = std::pow (2.0f, (50.0f - s.width) / 40.0f);
            mid = tube ? coil (s.mid, s.midAt, s.width, 2.0f, sr) : bell (s.mid, s.midAt, 0.9f * narrow, sr);
            if (tube)
                high = coil (std::max (0.0f, s.high), s.highAt, s.width, 3.1f, sr);
            else
                top = shelf (true, 0.5f * s.highAt, 0.6f, s.high, sr);
            highDown = dull (tube ? std::max (0.0f, -s.high) : 0.0f, s.highAt, sr);
            highCut = dull (s.highCut, s.highCutAt, sr);
        }

        float responseDb (float hz, double sampleRate) const noexcept
        {
            const std::complex<float> s (0.0f, std::tan (pi * std::min (hz, 0.499f * (float) sampleRate) / (float) sampleRate));
            auto h = lows[0].at (s) * lows[1].at (s) * mid.at (s) * highDown.at (s) * highCut.at (s);
            h *= tube ? high.at (s) : low.at (s) * top.at (s);
            return gainToDb (std::abs (h));
        }

        bool tube = true;
        std::array<Step, 2> lows;
        Step highDown, highCut;
        Bell mid, high;
        Shelf low, top;

    private:
        static float warped (float hz, float sr) noexcept { return std::tan (pi * std::min (hz, 0.45f * sr) / sr); }

        /** The low half of the circuit, in kilohms. Without any boost or cut it passes 1 / 11 of the sound. A boost puts a
            resistor under the output, with a capacitor beside it that the highs go through; a cut puts one in the way.
            The two corners are set so that both knobs at 3 dB or so give what a review measured on the original. */
        void designLows (float boostDb, float cutDb, float ring, float sr) noexcept
        {
            const double g = std::pow (10.0, std::min (boostDb, 18.0f) / 20.0), under = 11.0 * (g - 1.0) / (11.0 - g) + 1.0e-9;
            const double before = 11.0 * (std::pow (10.0, cutDb / 20.0) - 1.0) + 1.0e-9;
            const double turn = juce::MathConstants<double>::twoPi * ring;
            const double tb = under / (4.5 * turn), ta = before / (11.0 * 14.0 * turn); // resistor times capacitor
            double zeros[2] { (1.0 + under) / tb, 1.0 / ta };
            // 11 (1 + s tb)(1 + s ta) + under (1 + s ta) + before (1 + s tb) = 0; both answers are real, as always without a coil
            const double a = 11.0 * ta * tb, b = 11.0 * (ta + tb) + under * ta + before * tb, c = 11.0 + under + before;
            const double larger = (b + std::sqrt (std::max (0.0, b * b - 4.0 * a * c))) / (2.0 * a), smaller = c / (a * larger);
            if (zeros[0] > zeros[1])
                std::swap (zeros[0], zeros[1]);
            const double poles[2] { smaller, larger };
            for (size_t k = 0; k < 2; ++k)
                lows[k] = { warped ((float) (std::min (poles[k], 1.0e6) / juce::MathConstants<double>::twoPi), sr), 1.0f, (float) (zeros[k] / poles[k] - 1.0) };
        }

        static Step dull (float cutDb, float hz, float sr) noexcept
        {
            const float left = dbToGain (-cutDb);
            return { warped (0.25f * hz, sr), left, 1.0f - left };
        }

        /** Near half the sample rate a bell gets narrower than it should be: this gives it back the side towards the lows. */
        static float unsqueezed (float hz, float sr) noexcept
        {
            const float w = pi * std::min (hz, 0.45f * sr) / sr;
            return std::tan (w) / w;
        }

        static Bell bell (float db, float hz, float q, float sr) noexcept
        {
            const float a = std::pow (10.0f, db / 40.0f), k = unsqueezed (hz, sr) / q;
            return { warped (hz, sr), k * a, k / a };
        }

        /** A coil and a capacitor beside part of the 10 kilohms that the sound goes through. The more of them is bridged the
            narrower the bell; Width puts a resistor in line with the coil. A cut is the same upside down. */
        static Bell coil (float db, float hz, float width, float reactance, float sr) noexcept
        {
            const float g = dbToGain (std::abs (db)), r = 0.4f + 0.022f * width, d = 110.0f * (g - 1.0f);
            const float bridged = (d + std::sqrt (d * d + 4400.0f * g * r * (g - 1.0f))) / (200.0f * g);
            const float k = unsqueezed (hz, sr) * (10.0f * bridged + r) / reactance;
            return db < 0.0f ? Bell { warped (hz, sr), k / g, k } : Bell { warped (hz, sr), k, k / g };
        }

        static Shelf shelf (bool upwards, float hz, float q, float db, float sr) noexcept
        {
            const float a = std::pow (10.0f, db / 40.0f), g = warped (hz, sr), k = 1.0f / q;
            if (upwards)
                return { g * std::sqrt (a), k, a * a, k * (1.0f - a) * a, 1.0f - a * a };
            return { g / std::sqrt (a), k, 1.0f, k * (a - 1.0f), a * a - 1.0f };
        }
        static constexpr float consoleReach = 2.2f; // the lows are nearly all the way up at the frequency that the knob says
    };

    /** The filters. Left and right at once. */
    class Filters
    {
    public:
        void reset() noexcept { *this = {}; }
        void set (const Design& d) noexcept
        {
            tube = d.tube;
            low0.set (d.lows[0]);
            low1.set (d.lows[1]);
            down.set (d.highDown);
            cut.set (d.highCut);
            mid.set (d.mid.g, d.mid.under, 1.0f, d.mid.over - d.mid.under, 0.0f);
            if (tube)
            {
                top.set (d.high.g, d.high.under, 1.0f, d.high.over - d.high.under, 0.0f);
            }
            else
            {
                shelf.set (d.low.g, d.low.k, d.low.m0, d.low.m1, d.low.m2);
                top.set (d.top.g, d.top.k, d.top.m0, d.top.m1, d.top.m2);
            }
        }
        Four process (Four x) noexcept
        {
            x = low1.process (low0.process (x));
            if (! tube)
                x = shelf.process (x);
            return cut.process (down.process (top.process (mid.process (x))));
        }
        float loudest() const noexcept
        {
            return largest (max (max (max (abs (low0.s), abs (low1.s)), max (abs (down.s), abs (cut.s))),
                                 max (max (abs (mid.s1), abs (mid.s2)), max (max (abs (shelf.s1), abs (shelf.s2)), max (abs (top.s1), abs (top.s2))))));
        }

    private:
        struct One
        {
            Four G = 0.1f, direct = 1.0f, rest = 0.0f, s = 0.0f;
            void set (const Step& d) noexcept
            {
                G = d.g / (1.0f + d.g);
                direct = d.direct;
                rest = d.rest;
            }
            Four process (Four x) noexcept { return direct * x + rest * OnePole::lowPass (x, s, G); }
        };
        struct Two
        {
            Four a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m0 = 1.0f, m1 = 0.0f, m2 = 0.0f, s1 = 0.0f, s2 = 0.0f;
            void set (float g, float k, float n0, float n1, float n2) noexcept
            {
                const float first = 1.0f / (1.0f + g * (g + k));
                a1 = first;
                a2 = g * first;
                a3 = g * g * first;
                m0 = n0;
                m1 = n1;
                m2 = n2;
            }
            Four process (Four x) noexcept
            {
                const Four v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
                s1 = 2.0f * v1 - s1;
                s2 = 2.0f * v2 - s2;
                return m0 * x + m1 * v1 + m2 * v2;
            }
        };
        bool tube = true;
        One low0, low1, down, cut;
        Two shelf, mid, top;
    };
};

} // namespace afax::dsp
