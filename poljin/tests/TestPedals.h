#pragma once
#include "engine/Pedals.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

/** Pedals that are hard on a board, one for each way to go wrong. They are plain textbook things and stand in
    for the real ones, so that the board is tested on its own. */
namespace testpedal {

/** Set to false to see what a board does with pedals that cannot be copied. */
inline bool copies = true;

template <typename Self>
struct Base : poljin::Processor
{
    void setParam (int, float) noexcept override {}
    int latencySamples() const noexcept override { return 0; }
    bool copyStateFrom (const Processor& other) noexcept override
    {
        if (copies) static_cast<Self&> (*this) = static_cast<const Self&> (other);
        return copies;
    }
    double rate = 48000;
};

/** Leaves the sound as it is. */
struct Nothing final : Base<Nothing>
{
    void prepare (double, int) override {}
    void reset() noexcept override {}
    void process (float*, float*, int, const poljin::Context&) noexcept override {}
};

/** Memory of the level: attack 15 ms, release 150 ms, 4 to 1 over -30 dBFS, 9 dB of make-up gain. */
struct Squeezer final : Base<Squeezer>
{
    void prepare (double r, int) override { rate = r; }
    void reset() noexcept override { level = 0; }
    void process (float* l, float* r, int n, const poljin::Context&) noexcept override
    {
        const double up = 1 - std::exp (-1 / (0.015 * rate)), down = 1 - std::exp (-1 / (0.150 * rate));
        for (int i = 0; i < n; ++i)
        {
            const double x = std::max (std::abs (l[i]), std::abs (r[i]));
            level += (x > level ? up : down) * (x - level);
            const double over = std::max (0.0, 20 * std::log10 (level + 1e-9) + 30);
            const auto g = static_cast<float> (std::pow (10.0, (9 - 0.75 * over) / 20));
            l[i] *= g;
            r[i] *= g;
        }
    }
    double level = 0;
};

/** A filter that rings: a peak of 12 dB at 300 Hz, Q 8. Linear, so its order among linear pedals makes no
    difference to the sound, only to what is in it. */
struct Ringer final : Base<Ringer>
{
    explicit Ringer (double f = 300) : hz (f) {}
    void prepare (double r, int) override { rate = r; }
    void reset() noexcept override { s = {}; }
    void process (float* l, float* r, int n, const poljin::Context&) noexcept override
    {
        const double a = std::pow (10.0, 12.0 / 40), w = 2 * std::numbers::pi * hz / rate, alpha = std::sin (w) / 16, c = std::cos (w);
        const double a0 = 1 + alpha / a, b0 = (1 + alpha * a) / a0, b1 = -2 * c / a0, b2 = (1 - alpha * a) / a0, a1 = b1, a2 = (1 - alpha / a) / a0;
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& z = s[static_cast<std::size_t> (ch)];
                float& v = ch == 0 ? l[i] : r[i];
                const double x = static_cast<double> (v), y = b0 * x + z[0];
                z[0] = b1 * x - a1 * y + z[1];
                z[1] = b2 * x - a2 * y;
                v = static_cast<float> (y);
            }
    }
    double hz;
    std::array<std::array<double, 2>, 2> s {};
};

/** 500 ms, half of it again and again, 40 % beside the untouched sound. */
struct Echo final : Base<Echo>
{
    void prepare (double r, int) override { rate = r; l_.assign (static_cast<std::size_t> (0.5 * r), 0.0f); r_ = l_; }
    void reset() noexcept override { std::fill (l_.begin(), l_.end(), 0.0f); std::fill (r_.begin(), r_.end(), 0.0f); at = 0; }
    void process (float* l, float* r, int n, const poljin::Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = l_[at], b = r_[at];
            l_[at] = l[i] + 0.5f * a;
            r_[at] = r[i] + 0.5f * b;
            if (++at == l_.size()) at = 0;
            l[i] += 0.4f * a;
            r[i] += 0.4f * b;
        }
    }
    std::vector<float> l_, r_;
    std::size_t at = 0;
};

/** 10 dB of gain into a soft clip, and back down. No memory. */
struct Driver final : Base<Driver>
{
    void prepare (double, int) override {}
    void reset() noexcept override {}
    void process (float* l, float* r, int n, const poljin::Context&) noexcept override
    {
        for (int i = 0; i < n; ++i) { l[i] = 0.4f * std::tanh (3 * l[i]); r[i] = 0.4f * std::tanh (3 * r[i]); }
    }
};

/** Opens in 1 ms and shuts in 100 ms, by the clean string. */
struct Gate final : Base<Gate>
{
    void prepare (double r, int) override { rate = r; }
    void reset() noexcept override { gain = level = 0; }
    void process (float* l, float* r, int n, const poljin::Context& c) noexcept override
    {
        const double hold = std::exp (-1 / (0.020 * rate)), up = 1 - std::exp (-1 / (0.001 * rate)), down = 1 - std::exp (-1 / (0.100 * rate));
        for (int i = 0; i < n; ++i)
        {
            level = std::max (static_cast<double> (std::abs (c.clean[i])), level * hold);
            const double to = level > 0.003 ? 1 : 0;
            gain += (to > gain ? up : down) * (to - gain);
            l[i] *= static_cast<float> (gain);
            r[i] *= static_cast<float> (gain);
        }
    }
    double gain = 0, level = 0;
};

/** For Engine::setPedalFactory. The board sees the types, and knows that a Kaiku has a tail. */
inline std::unique_ptr<poljin::Processor> make (poljin::PedalType t)
{
    switch (t)
    {
        case poljin::PedalType::Routa:    return std::make_unique<Gate>();
        case poljin::PedalType::Paine:    return std::make_unique<Squeezer>();
        case poljin::PedalType::Pakkanen: return std::make_unique<Driver>();
        case poljin::PedalType::Avanto:   return std::make_unique<Ringer>();
        case poljin::PedalType::Napa:     return std::make_unique<Ringer> (900);
        case poljin::PedalType::Kaiku:
        case poljin::PedalType::Usva:     return std::make_unique<Echo>();
        case poljin::PedalType::Isku:     return std::make_unique<Nothing>();
        default:                       return poljin::makePedal (t);
    }
}

} // namespace testpedal
