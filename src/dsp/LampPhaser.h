#pragma once

#include "Four.h"
#include <array>
#include <complex>

namespace afax::dsp
{

/** tanh (drive * x) / drive, close to the last digits that matter and at a fraction of the price. Every stage has to
    wait for the one before it, so both sums are put together from halves that are worked out at the same time. */
inline Four softClip (Four x, float drive) noexcept
{
    const float k = drive * drive, most = 6.0f / drive;
    x = min (most, max (-most, x));
    const Four x2 = x * x, x4 = x2 * x2;
    const Four above = (34459425.0f + x2 * (4729725.0f * k)) + x4 * ((135135.0f * k * k + x2 * (990.0f * k * k * k)) + x4 * (k * k * k * k));
    const Four below = (34459425.0f + x2 * (16216200.0f * k)) + x4 * ((945945.0f * k * k + x2 * (13860.0f * k * k * k)) + x4 * (45.0f * k * k * k * k));
    return x * above / below;
}

/** A light bulb between light-sensitive resistors, one bulb for the left side and one for the right (D150).

    The wire glows as hot as the current makes it, and loses its heat the faster the hotter it is; the resistors need
    time as well, and more of it in the dark. So the sweep hurries up and dawdles down, and gets smaller the faster it
    is, without a curve that says so. */
class Lamp
{
public:
    /** As if it had been at half strength for ever. */
    void settle() noexcept
    {
        heat = std::sqrt (middle);
        carriers = middle * std::sqrt (middle);
    }

    /** `swing`: the sine of the sweep, -1 to 1. `depth` 0 to 1. `seconds`: a millisecond or two at most. */
    void step (Four swing, float depth, float hz, float seconds) noexcept
    {
        const float reach = most * depth * (1.0f + 0.3f * std::min (1.0f, hz / 7.6f)); // the original's oscillator gets stronger too
        const Four volts = max (0.0f, middle + reach * swing), square = heat * heat;
        heat += (seconds / wireSeconds) * (volts * volts - square * square);
        const Four hot = heat * heat, light = hot * hot * hot;
        carriers += (seconds / resistorSeconds) * (light - carriers * carriers);
    }

    /** What a resistor lets through together with the fixed one in front of it, in 1 / ohm. */
    Four conductance() const noexcept { return carriers / (fixedOhms * carriers + lightOhms); }

    /** The left bulb, 0 dark to 1 as bright as it gets. */
    float brightness() const noexcept
    {
        const float h = (heat * heat).first();
        return std::min (1.0f, h * h * h / 1.1f);
    }

private:
    static constexpr float middle = 0.45f, most = 0.47f, wireSeconds = 0.02f, resistorSeconds = 0.02f, fixedOhms = 4700.0f, lightOhms = 12000.0f;
    Four heat { 0.6708204f }, carriers { 0.3018692f };
};

/** The four phase stages around the lamp. Their capacitors are 15 nF, 220 nF, 470 pF and 4.7 nF, so they turn the phase
    at four very different places, and none of them lets everything through equally: the highs come out a little
    louder than the lows. Values: Darabundit, Wedelich and Bischoff, "Digital Grey Box Model of the Uni-Vibe Effects
    Pedal", DAFx 2019, table 1. */
namespace lampStages
{
    constexpr int count = 4;
    constexpr float farads[count] { 15e-9f, 220e-9f, 470e-12f, 4.7e-9f }, coupling = 1e-6f; // the second is what couples each stage
    constexpr float lowGain[count] { 1.01f, 0.98f, 0.97f, 0.95f }, highGain[count] { 1.11f, 1.09f, 1.10f, 1.09f };
    constexpr float loudest = 1.4507f; // all four high gains together

    /** Hz for each 1 / ohm. */
    constexpr float tuning (int k) noexcept { return (coupling + farads[k]) / (6.28318531f * farads[k] * coupling); }
    /** What is left of the lows, far below the stage's place. */
    constexpr float bottom (int k) noexcept { return (lowGain[k] * coupling - highGain[k] * farads[k]) / (coupling + farads[k]); }

    struct State { std::array<Four, count> z {}; Four fb; };
    using Places = std::array<Four, count>; // of a low-pass: g / (1 + g)

    inline Places places (Four conductance, float sampleRate) noexcept
    {
        Places to;
        for (int k = 0; k < count; ++k)
        {
            const Four a = min (1.41f, conductance * (3.14159265f * tuning (k) / sampleRate)), u = a * a;
            const Four up = a * (945.0f + u * (u - 105.0f)), down = 945.0f + u * (15.0f * u - 420.0f); // their quotient is the tangent
            to[(size_t) k] = up / (up + down);
        }
        return to;
    }

    inline Four run (State& s, Four in, const Places& at, float feedback) noexcept
    {
        Four x = in + (feedback / loudest) * softClip (s.fb, 1.5f);
        for (int k = 0; k < count; ++k)
        {
            auto& z = s.z[(size_t) k];
            const Four low = z + (x - z) * at[(size_t) k];
            z = 2.0f * low - z;
            x = softClip (bottom (k) * low - highGain[k] * (x - low), 0.9f);
        }
        return s.fb = x;
    }

    /** What run() does to a quiet tone, `bend` being the tangent of half its angle per sample; `loop` is the feedback, a sample late. */
    inline std::complex<float> response (const std::array<float, count>& at, float bend, std::complex<float> loop) noexcept
    {
        std::complex<float> all = 1.0f;
        for (int k = 0; k < count; ++k)
        {
            const float g = at[(size_t) k] / (1.0f - at[(size_t) k]);
            const auto low = 1.0f / std::complex<float> (1.0f, bend / g);
            all *= bottom (k) * low - highGain[k] * (1.0f - low);
        }
        return all / (1.0f - loop / loudest * all);
    }
}

} // namespace afax::dsp
