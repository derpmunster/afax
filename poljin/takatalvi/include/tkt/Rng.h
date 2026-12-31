// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Rng.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <cstdint>

namespace tkt {

/** The only source of randomness in the engine (D15). PCG32: small, fast, and the same on every
    platform. Do not use <random> distributions, because their results differ between compilers.

    Block sizes must not change the sound, so the ORDER of draws may not depend on the block size.
    In practice: give every voice that draws once per sample its own Rng, on its own stream. If two
    strings share one generator and are rendered one after the other, the block size leaks in.

    Sample rates must not change the performance either, so decisions made once per stroke need a
    generator that no per-sample noise draws from. */
class Rng
{
public:
    Rng() noexcept : Rng (1) {}
    explicit Rng (std::uint64_t seed, std::uint64_t stream = 0) noexcept { reset (seed, stream); }

    void reset (std::uint64_t seed, std::uint64_t stream = 0) noexcept
    {
        state_ = 0;
        increment_ = (stream << 1u) | 1u;
        next();
        state_ += seed;
        next();
    }

    std::uint32_t next() noexcept
    {
        const auto old = state_;
        state_ = old * 6364136223846793005ull + increment_;
        const auto shifted = static_cast<std::uint32_t> (((old >> 18u) ^ old) >> 27u);
        const auto rotation = static_cast<std::uint32_t> (old >> 59u);
        return (shifted >> rotation) | (shifted << ((32u - rotation) & 31u));
    }

    /** 0 up to but not including 1. */
    float uniform() noexcept { return static_cast<float> (next() >> 8u) * 0x1p-24f; }

    /** -1 up to but not including 1. */
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }

    /** Close to a normal distribution with mean 0 and deviation 1, never beyond 6. Uses no maths
        library, so it is the same everywhere. */
    float gaussian() noexcept
    {
        float sum = -6.0f;
        for (int i = 0; i < 12; ++i)
            sum += uniform();
        return sum;
    }

private:
    std::uint64_t state_ = 0, increment_ = 1;
};

} // namespace tkt
