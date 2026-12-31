#pragma once
#include "Listener.h"
#include <tkt/Rng.h>

/** What makes steam out of the guitar. It gives about 1 rms while it is played; how loud it is heard is settled outside. */
namespace poljin::steam {

struct Note
{
    double single = 0;        ///< 1 for one note, 0 for a chord, and between them for a moment
    double pressure = 0;
    double tone = 0.5;
};

/** The colour of the steam: how strong it is at a frequency. */
struct Colour
{
    double low = 500, high = 6000;
    static Colour of (double tone, double pressure) noexcept { return { 260 * std::exp2 (2.0 * tone), 2200 * std::exp2 (2.4 * tone + 0.5 * pressure) }; }
    double at (double hz) const noexcept
    {
        const double a = hz / low, b = hz / high, c = hz / 13500 * (hz / 13500), top = c * c * c;
        return a * a / (1 + a * a) / (1 + b * b) / (1 + top * top); // as dark at the top at 44.1 kHz as at 192
    }
};

/** Noise that only moves slowly, drawn once a tick and joined by straight lines: two poles at `hz`, 1 rms. A tone that is
    multiplied with it becomes a band of noise that is that wide to each side. Its rms is 1. */
struct Slow
{
    double a = 0, gain = 0, one = 0, two = 0;
    void set (double hz, double ticksPerSecond) noexcept
    {
        const double x = 2 * tkt::tone::kPi * std::min (hz / ticksPerSecond, 0.2);
        a = 12 * x / (12 + 6 * x + x * x); // 1 - exp (-x), near enough
        const double q = (1 - a) * (1 - a), rest = 1 - q;
        gain = std::sqrt (3 * rest * rest * rest / (1 + q)) / (a * a);
    }
    double next (tkt::Rng& rng) noexcept
    {
        one += (static_cast<double> (rng.bipolar()) - one) * a;
        two += (one - two) * a;
        return two * gain;
    }
};

/** Half the width of the noise around a partial, so that most of it lies within 30 cents. */
inline constexpr double kNarrow = 0.0088;

//==============================================================================
/** Overtones of a wave: its powers from the second to the fifth. What goes in is dark enough that they end under half the
    sample rate, and what is too high to be darkened is left out. */
class Overtones
{
public:
    void prepare (double rate) noexcept
    {
        for (std::size_t k = 0; k < 3; ++k) soft_[k].c = tkt::tone::lowPass (2700, 0.5 / std::cos (tkt::tone::kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate);
        way_ = tkt::tone::perSample (0.006, rate);
        clear();
    }
    void clear() noexcept { for (auto& f : soft_) f.clear(); dark_ = whole_ = {}; }
    double operator() (double x) noexcept
    {
        const double u = soft_[2] (soft_[1] (soft_[0] (tkt::tone::D2 (x)))).left();
        // The size of the wave, from its mean power: a peak would tremble with where the samples fall.
        const double dark = smooth (dark_, u * u), whole = smooth (whole_, x * x);
        if (whole < 1e-16) return 0;
        const double size = 2.2 * std::sqrt (dark + 1e-18), share = std::min (1.0, dark / whole), v = std::clamp (u / size, -1.0, 1.0), v2 = v * v;
        return 2 * size * share * v2 * (0.35 + v * (0.5 + v * (0.6 + 0.8 * v)));
    }

private:
    double smooth (std::array<double, 2>& z, double to) const noexcept
    {
        z[0] += (to - z[0]) * way_;
        z[1] += (z[0] - z[1]) * way_;
        return z[1];
    }
    std::array<tkt::tone::Biquad, 3> soft_;
    std::array<double, 2> dark_ {}, whole_ {};
    double way_ = 1;
};

//==============================================================================
/** The guitar's own sound, turned to breath. It is split into twelve bands, and each is multiplied with a slow
    noise of its own. That smears every partial into a narrow band of noise that stands where the partial stood, whatever is
    played: no pitch is looked for, nothing is late, a bend and a chord come out as they went in. The bands are evened out,
    and the note's own overtones (powers of the wave up to the fifth, which can't alias) fill the top that a string lacks. */
class Whisper
{
public:
    void prepare (double rate, int tick) noexcept
    {
        rate_ = rate;
        tick_ = tick;
        over_.prepare (rate);
        hum_.c = tkt::tone::highPass (110, 0.7, rate);
        for (std::size_t b = 0; b < kBands; ++b)
        {
            hz_[b] = 270 * std::pow (1.37, static_cast<double> (b));
            const double w = 2 * tkt::tone::kPi * hz_[b] / rate, alpha = std::sin (w) / (2 * 3.0), all = 1 / (1 + alpha);
            b0_[b] = static_cast<float> (alpha * all);
            a1_[b] = static_cast<float> (-2 * std::cos (w) * all);
            a2_[b] = static_cast<float> ((1 - alpha) * all);
            noise_[b].set (kNarrow * hz_[b], rate / tick);
        }
    }
    void clear() noexcept
    {
        over_.clear();
        hum_.clear();
        for (auto* v : { &p1_, &p2_, &q1_, &q2_, &gain_, &step_, &heard_ }) v->fill (0);
        power_.fill (0);
        to_.fill (0);
        for (auto& n : noise_) n.one = n.two = 0;
        rng_.reset (12, 2);
    }
    void onTick (const Note& n) noexcept
    {
        const double follow = tkt::tone::perSample (0.025, rate_ / tick_);
        const auto colour = Colour::of (n.tone, n.pressure);
        std::array<double, kBands> want;
        double most = 1e-16, all = 1e-12;
        for (std::size_t b = 0; b < kBands; ++b)
        {
            power_[b] += (static_cast<double> (heard_[b]) / tick_ - power_[b]) * follow;
            heard_[b] = 0;
            most = std::max (most, power_[b]);
        }
        for (std::size_t b = 0; b < kBands; ++b)
        {
            const double part = power_[b] / most;
            want[b] = colour.at (hz_[b]) * std::pow (part + 1e-7, 0.15) * (part / (part + 1e-7)); // nothing is made of a band that is empty
            all += want[b] * want[b];
        }
        for (std::size_t b = 0; b < kBands; ++b)
        {
            gain_[b] = static_cast<float> (to_[b]);
            to_[b] = std::min (3e4, want[b] / std::sqrt (all * (power_[b] + 1e-7 * most + 1e-14))) * noise_[b].next (rng_);
            step_[b] = static_cast<float> ((to_[b] - static_cast<double> (gain_[b])) / tick_);
        }
        overtones_ = 0.25 + 0.75 * n.single; // on a chord they would add notes that nobody plays
    }
    float next (float x) noexcept
    {
        const double in = hum_ (tkt::tone::D2 (x)).left();
        const auto s = static_cast<float> (in + overtones_ * over_ (in));
        std::array<float, 4> sum {};
        for (std::size_t from = 0; from < kBands; from += 4)
            for (std::size_t j = 0; j < 4; ++j)
            {
                const std::size_t b = from + j;
                const float one = b0_[b] * s + p1_[b];
                p1_[b] = p2_[b] - a1_[b] * one;
                p2_[b] = -b0_[b] * s - a2_[b] * one;
                const float two = b0_[b] * one + q1_[b];
                q1_[b] = q2_[b] - a1_[b] * two;
                q2_[b] = -b0_[b] * one - a2_[b] * two;
                heard_[b] += two * two;
                sum[j] += two * gain_[b];
                gain_[b] += step_[b];
            }
        return sum[0] + sum[1] + sum[2] + sum[3];
    }

private:
    static constexpr std::size_t kBands = 12;
    using Bands = std::array<float, kBands>;
    double rate_ = 48000;
    int tick_ = 16;
    double overtones_ = 1;
    tkt::tone::Biquad hum_;
    Overtones over_;
    Bands b0_ {}, a1_ {}, a2_ {}, p1_ {}, p2_ {}, q1_ {}, q2_ {}, gain_ {}, step_ {}, heard_ {};
    std::array<double, kBands> hz_ {}, power_ {}, to_ {};
    std::array<Slow, kBands> noise_ {};
    tkt::Rng rng_ { 12, 2 };
};

} // namespace poljin::steam
