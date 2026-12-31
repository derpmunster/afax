#pragma once
#include "Ear.h"
#include "Strokes.h"
#include <tkt/Rng.h>

namespace poljin::kaamos {

/** How loud each part of the spectrum is at this moment. The highs of a chord are gone long before its lows, and a look at the last third of a second still has
    the pick in it: this says what is left of it. */
class Bands
{
public:
    static constexpr std::size_t kCount = 8;
    using Row = std::array<double, kCount>;

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        static constexpr Row hz { 110, 220, 440, 880, 1500, 2250, 3050, 3900 }, q { 1.4, 1.4, 1.4, 1.6, 2.2, 3, 4, 5 };
        for (std::size_t b = 0; b < kCount; ++b)
        {
            const double w = 2 * tkt::tone::kPi * hz[b] / rate, a = std::sin (w) / (2 * q[b]);
            in_[b] = a / (1 + a);
            turn_[b] = 2 * std::cos (w) / (1 + a);
            keep_[b] = (1 - a) / (1 + a);
        }
        soon_ = tkt::tone::perSample (0.012, rate);
        clear();
    }
    void clear() noexcept { a_ = b_ = c_ = d_ = power_ = {}; for (auto& p : past_) p = {}; at_ = 0; }
    void push (double x) noexcept
    {
        for (std::size_t b = 0; b < kCount; ++b)
        {
            const double u = in_[b] * x, y = u + a_[b];
            a_[b] = turn_[b] * y + b_[b];
            b_[b] = -u - keep_[b] * y;
            const double v = in_[b] * y, z = v + c_[b];
            c_[b] = turn_[b] * z + d_[b];
            d_[b] = -v - keep_[b] * z;
            power_[b] += (z * z - power_[b]) * soon_;
        }
    }
    /** About 3000 times a second. `highs`: how much of them is let through at the moment. */
    void tick (double highs) noexcept
    {
        for (std::size_t b = 0; b < kCount; ++b)
        {
            if (power_[b] < 1e-18) power_[b] = 0;
            if (std::abs (a_[b]) + std::abs (b_[b]) + std::abs (c_[b]) + std::abs (d_[b]) < 1e-12) a_[b] = b_[b] = c_[b] = d_[b] = 0;
        }
        past_[at_] = power_;
        for (std::size_t b = 5; b < kCount; ++b) past_[at_][b] *= 0.6 * highs * highs; // and a little less, because steady tones have higher peaks than strings
        at_ = (at_ + 1) % past_.size();
    }
    /** As it was so many ticks ago, up to 255 with the steps. The finger or the pick that comes for the next stroke is heard in the highs some milliseconds before it, so there
        the least of four looks counts, each `step` ticks before the other. */
    Row before (int ticks, int step) const noexcept
    {
        const auto at = [&] (int ago) -> const Row& { return past_[(at_ + 2 * past_.size() - 1 - static_cast<std::size_t> (ago)) % past_.size()]; };
        Row now = at (ticks);
        for (int k = 1; k < 4; ++k) for (std::size_t b = 4; b < kCount; ++b) now[b] = std::min (now[b], at (ticks + k * step)[b]);
        return now;
    }
    /** For each tone, how much of it is left when the bands are like that. Never more than all of it. */
    std::array<float, ear::Spectrum::kMost> left (const ear::Spectrum::Tones& tones, const Row& now) const noexcept
    {
        std::array<Row, ear::Spectrum::kMost> through;
        std::array<double, ear::Spectrum::kMost> power {}, part {}, weight {};
        const auto count = static_cast<std::size_t> (tones.count);
        for (std::size_t i = 0; i < count; ++i)
        {
            const double w = 2 * tkt::tone::kPi * tones.peaks[i].hz / rate_, c = std::cos (w), s = std::sin (w), c2 = c * c - s * s, s2 = 2 * s * c, size = static_cast<double> (tones.peaks[i].size);
            power[i] = 0.5 * size * size;
            part[i] = 1;
            for (std::size_t b = 0; b < kCount; ++b)
            {
                const double re = 1 - turn_[b] * c + keep_[b] * c2, im = turn_[b] * s - keep_[b] * s2, one = in_[b] * in_[b] * 4 * s * s / (re * re + im * im);
                through[i][b] = one * one;
                weight[i] += one * one;
            }
        }
        // Bands overlap: what they say together is found in a few rounds.
        for (int round = 0; round < 6; ++round)
        {
            Row then {};
            for (std::size_t i = 0; i < count; ++i) for (std::size_t b = 0; b < kCount; ++b) then[b] += power[i] * part[i] * through[i][b];
            for (std::size_t b = 0; b < kCount; ++b) then[b] = now[b] / std::max (then[b], 1e-20);
            for (std::size_t i = 0; i < count; ++i)
            {
                double sum = 0;
                for (std::size_t b = 0; b < kCount; ++b) sum += through[i][b] * then[b];
                part[i] = std::min (1.0, part[i] * sum / (weight[i] + 1e-30));
            }
        }
        std::array<float, ear::Spectrum::kMost> all {};
        for (std::size_t i = 0; i < count; ++i) all[i] = static_cast<float> (std::sqrt (part[i]));
        return all;
    }

private:
    Row in_ {}, turn_ {}, keep_ {}, a_ {}, b_ {}, c_ {}, d_ {}, power_ {};
    std::array<Row, 256> past_ {};
    std::size_t at_ = 0;
    double rate_ = 12000, soon_ = 1;
};

/** The tones of a chord, each from an oscillator of its own that stays exactly on its pitch, so that nothing is ever repeated and nothing has to be
    joined. They breathe and wander from side to side, each at its own slow pace. A tone that goes to the left leaves as
    much on the right, so left and right together are always the same: width costs nothing in mono. */
class Tones
{
public:
    static constexpr int kSlow = 64; ///< samples from one place of the wander to the next

    void silence() noexcept { on_ = false; }
    bool on() const noexcept { return on_; }

    /** `ahead`: how many samples after the middle of the frame its first sample is. `loud`: each tone against the frame, or null. */
    void start (const ear::Spectrum::Tones& tones, double ahead, const std::array<float, ear::Spectrum::kMost>* loud, double rate, double width, tkt::Rng& rng) noexcept
    {
        count_ = tones.count;
        on_ = count_ > 0;
        age_ = 0;
        heard_ = 1;
        for (std::size_t i = 0; i < kMost; ++i)
        {
            if (i >= static_cast<std::size_t> (count_)) { size_[i] = left_[i] = right_[i] = leftStep_[i] = rightStep_[i] = c_[i] = s_[i] = 0; continue; }
            const auto& p = tones.peaks[i];
            const double turns = p.phase + p.hz / rate * ahead, w = 2 * tkt::tone::kPi * p.hz / rate, at = 2 * tkt::tone::kPi * (turns - std::floor (turns));
            c_[i] = static_cast<float> (std::cos (at));
            s_[i] = static_cast<float> (std::sin (at));
            wc_[i] = static_cast<float> (std::cos (w));
            ws_[i] = static_cast<float> (std::sin (w));
            size_[i] = loud != nullptr ? p.size * (*loud)[i] : p.size;
            hz_[i] = p.hz;
            // Low tones stay in the middle. Neighbors go to different sides.
            const double far = std::min (1.0, p.hz / 400) * (0.55 + 0.4 * static_cast<double> (rng.uniform()));
            side_[i] = static_cast<float> (i % 2 == 0 ? far : -far);
            for (auto* turn : { &breath_, &sway_ })
            {
                (*turn)[i].at = rng.uniform();
                (*turn)[i].step = static_cast<float> ((0.06 + 0.24 * static_cast<double> (rng.uniform())) * kSlow / rate);
            }
            left_[i] = size_[i] * static_cast<float> (1 + width * static_cast<double> (side_[i]));
            right_[i] = size_[i] * static_cast<float> (1 - width * static_cast<double> (side_[i]));
        }
        wander (width, rate);
    }

    /** Two strings a few hertz apart are one tone here, whose strength in one frame is chance: they may just have been against each other. So while the
        chord rings on, the next frames are heard as well, and the mean counts. */
    void hear (const ear::Spectrum::Tones& tones, double rate) noexcept
    {
        ++heard_;
        for (std::size_t i = 0, k = 0; i < static_cast<std::size_t> (count_); ++i)
        {
            const auto at = [&] (std::size_t n) { return std::abs (tones.peaks[n].hz - hz_[i]); };
            while (k + 1 < static_cast<std::size_t> (tones.count) && at (k + 1) <= at (k)) ++k;
            const float size = tones.count > 0 && at (k) < 4 ? tones.peaks[k].size : 0;
            if (size > 0) // the first frame began before the stroke: from the second on they say the pitch
            {
                hz_[i] += (tones.peaks[k].hz - hz_[i]) / (heard_ - 1);
                const double w = 2 * tkt::tone::kPi * hz_[i] / rate;
                wc_[i] = static_cast<float> (std::cos (w));
                ws_[i] = static_cast<float> (std::sin (w));
            }
            size_[i] = std::sqrt (size_[i] * size_[i] + (size * size - size_[i] * size_[i]) / static_cast<float> (heard_));
        }
    }

    void next (float gain, float& l, float& r) noexcept
    {
        std::array<float, 4> a {}, b {};
        for (std::size_t i = 0; i < used(); i += 4)
            for (std::size_t k = i; k < i + 4; ++k)
            {
                a[k - i] += c_[k] * left_[k];
                b[k - i] += c_[k] * right_[k];
                left_[k] += leftStep_[k];
                right_[k] += rightStep_[k];
                const float c = c_[k] * wc_[k] - s_[k] * ws_[k];
                s_[k] = s_[k] * wc_[k] + c_[k] * ws_[k];
                c_[k] = c;
            }
        l += gain * ((a[0] + a[2]) + (a[1] + a[3]));
        r += gain * ((b[0] + b[2]) + (b[1] + b[3]));
    }
    /** Every kSlow samples. */
    void wander (double width, double rate) noexcept
    {
        const auto deep = static_cast<float> (std::min (1.0, age_ / 1.5)); // it begins exactly as the chord was
        age_ += kSlow / rate;
        for (std::size_t i = 0; i < static_cast<std::size_t> (count_); ++i)
        {
            const float breath = 1 + 0.22f * deep * breath_[i].next(), side = static_cast<float> (width) * std::clamp (side_[i] + 0.3f * deep * sway_[i].next(), -0.98f, 0.98f);
            leftStep_[i] = (size_[i] * breath * (1 + side) - left_[i]) / kSlow;
            rightStep_[i] = (size_[i] * breath * (1 - side) - right_[i]) / kSlow;
            const float even = 1.5f - 0.5f * (c_[i] * c_[i] + s_[i] * s_[i]);
            c_[i] *= even;
            s_[i] *= even;
        }
    }

private:
    static constexpr std::size_t kMost = ear::Spectrum::kMost;
    using Row = std::array<float, kMost>;
    struct Turn
    {
        float at = 0, step = 0;
        /** Like a sine, from two parabolas. */
        float next() noexcept
        {
            at += step;
            if (at >= 1) at -= 1;
            const float x = 2 * at - 1;
            return 4 * x * (1 - std::abs (x));
        }
    };
    std::size_t used() const noexcept { return (static_cast<std::size_t> (count_) + 3) & ~std::size_t { 3 }; }

    alignas (16) Row c_ {}, s_ {}, wc_ {}, ws_ {}, left_ {}, right_ {}, leftStep_ {}, rightStep_ {}, size_ {}, side_ {};
    std::array<Turn, kMost> breath_ {}, sway_ {};
    std::array<double, kMost> hz_ {};
    double age_ = 0;
    int count_ = 0, heard_ = 1;
    bool on_ = false;
};

} // namespace poljin::kaamos
