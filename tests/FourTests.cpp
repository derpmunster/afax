// The building blocks that work on several samples at once give the same sound as sample by sample.
#include "dsp/Dynamics.h"
#include "dsp/SoundMemory.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <cstring>
#include <random>

using namespace afax;
using Catch::Approx;
using dsp::Four;

namespace
{
    using Values = std::array<float, 4>;

    Values valuesOf (Four x)
    {
        Values v;
        x.store (v.data());
        return v;
    }

    std::vector<float> noise (int n, unsigned seed)
    {
        std::mt19937 rng (seed);
        std::uniform_real_distribution<float> any (-1.0f, 1.0f);
        std::vector<float> x ((size_t) n);
        for (auto& v : x)
            v = any (rng);
        return x;
    }

    /** ARM compilers join a multiplication and an addition of floats into one step, so its last digits may differ. */
    bool same (float a, float b, float room = 2.0e-6f) { return std::abs (a - b) <= room * std::max (1.0f, std::abs (b)); }

    /** The largest error against the exact value, compared with that value, for `many` numbers from `low` to `high`. */
    template <typename Curve, typename Exact>
    double worstError (float low, float high, Curve&& curve, Exact&& exact)
    {
        constexpr int many = 200000;
        double worst = 0.0;
        for (int i = 0; i < many; i += 4)
        {
            Values x;
            for (int k = 0; k < 4; ++k)
                x[(size_t) k] = low + (high - low) * ((float) (i + k) + 0.5f) / (float) many;
            const auto y = valuesOf (curve (Four::load (x.data())));
            for (size_t k = 0; k < 4; ++k)
            {
                const double wanted = exact ((double) x[k]);
                worst = std::max (worst, std::abs (y[k] - wanted) / std::max (1.0e-30, std::abs (wanted)));
            }
        }
        return worst;
    }

    /** The same for every single number from `low` to `high`, both above zero. `sign` turns them over for the curve;
        `exact` gets them the way the curve does. With `absolute`, the error itself counts. */
    template <typename Curve, typename Exact>
    double worstOfAll (float low, float high, Curve&& curve, Exact&& exact, float sign = 1.0f, bool absolute = false)
    {
        std::uint32_t from, to;
        std::memcpy (&from, &low, sizeof (from));
        std::memcpy (&to, &high, sizeof (to));
        double worst = 0.0;
        for (std::uint64_t i = from; i <= to; i += 4)
        {
            Values x;
            for (size_t k = 0; k < 4; ++k)
            {
                const auto bits = (std::uint32_t) std::min ((std::uint64_t) to, i + k);
                std::memcpy (&x[k], &bits, sizeof (bits));
                x[k] *= sign;
            }
            const auto y = valuesOf (curve (Four::load (x.data())));
            for (size_t k = 0; k < 4; ++k)
            {
                const double wanted = exact ((double) x[k]), off = std::abs (y[k] - wanted);
                worst = std::max (worst, absolute ? off : off / std::max (1.0e-30, std::abs (wanted)));
            }
        }
        return worst;
    }

    /** All numbers within a two-thousandth of the places where one part of a curve ends and the next begins. */
    template <typename Curve, typename Exact>
    double worstAtSeams (std::initializer_list<double> seams, Curve&& curve, Exact&& exact, bool absolute = false)
    {
        double worst = 0.0;
        for (const double seam : seams)
        {
            const auto at = (float) std::abs (seam);
            worst = std::max (worst, worstOfAll (at * (1.0f - 1.0f / 2048.0f), at * (1.0f + 1.0f / 2048.0f), curve, exact, seam < 0.0 ? -1.0f : 1.0f, absolute));
        }
        return worst;
    }
}

TEST_CASE ("Four numbers at once go through the same arithmetic as one", "[dsp][four]")
{
    std::mt19937 rng (1);
    std::uniform_real_distribution<float> any (-3.0f, 3.0f);
    int wrong = 0;
    for (int round = 0; round < 20000; ++round)
    {
        Values a, b;
        for (size_t k = 0; k < 4; ++k)
        {
            a[k] = any (rng);
            b[k] = any (rng);
        }
        const Four x = Four::load (a.data()), y = Four::load (b.data());
        const auto check = [&] (Four result, auto&& one)
        {
            const auto r = valuesOf (result);
            for (size_t k = 0; k < 4; ++k)
                wrong += juce::exactlyEqual (r[k], one (a[k], b[k])) ? 0 : 1;
        };
        check (x + y, [] (float p, float q) { return p + q; });
        check (x - y, [] (float p, float q) { return p - q; });
        check (x * y, [] (float p, float q) { return p * q; });
        check (x / y, [] (float p, float q) { return p / q; });
        check (-x, [] (float p, float) { return -p; });
        check (dsp::abs (x), [] (float p, float) { return std::abs (p); });
        check (dsp::sqrt (dsp::abs (x)), [] (float p, float) { return std::sqrt (std::abs (p)); });
        check (dsp::min (x, y), [] (float p, float q) { return std::min (p, q); });
        check (dsp::max (x, y), [] (float p, float q) { return std::max (p, q); });
        check (dsp::copySign (x, y), [] (float p, float q) { return std::copysign (p, q); });
        check (dsp::choose (x < y, x, 7.0f), [] (float p, float q) { return p < q ? p : 7.0f; });
        check (dsp::choose (x > y, x, 7.0f), [] (float p, float q) { return p > q ? p : 7.0f; });
        check (dsp::choose ((x > y) & (x > 0.0f), x, 7.0f), [] (float p, float q) { return p > q && p > 0.0f ? p : 7.0f; });
        check (dsp::choose ((x > y) | (x > 0.0f), x, 7.0f), [] (float p, float q) { return p > q || p > 0.0f ? p : 7.0f; });
        const Four large = 50.0f * x;
        check (dsp::toFour (dsp::truncated (large)), [] (float p, float) { return std::trunc (50.0f * p); });
        check (dsp::toFour (dsp::nearest (large)), [] (float p, float) { return std::nearbyint (50.0f * p); });
        check (dsp::powerOfTwo (dsp::truncated (large * 0.5f)), [] (float p, float) { return std::ldexp (1.0f, (int) (50.0f * p * 0.5f)); });
        for (int bit = 0; bit < 3; ++bit)
            check (dsp::choose (dsp::hasBit (dsp::truncated (large), bit), 1.0f, 0.0f), [bit] (float p, float) { return ((int) (50.0f * p) & (1 << bit)) != 0 ? 1.0f : 0.0f; });
        Four rest;
        const Four power = dsp::takePowerOfTwo (dsp::abs (large), rest);
        check (rest * dsp::powerOfTwo (dsp::nearest (power)), [] (float p, float) { return std::abs (50.0f * p); });
        check (dsp::choose (rest < 1.4143f, dsp::choose (rest > 0.7071f, 1.0f, 0.0f), 0.0f), [] (float, float) { return 1.0f; });
    }
    CHECK (wrong == 0);

    const Four x (1.0f, 2.0f, 3.0f, 4.0f), y (5.0f, 6.0f, 7.0f, 8.0f);
    CHECK (valuesOf (dsp::swapped (x)) == Values { 2.0f, 1.0f, 3.0f, 4.0f });
    CHECK (valuesOf (dsp::firstHalves (x, y)) == Values { 1.0f, 2.0f, 5.0f, 6.0f });
    CHECK (valuesOf (dsp::lastHalves (x, y)) == Values { 3.0f, 4.0f, 7.0f, 8.0f });
    CHECK (valuesOf (dsp::pairSums (x, y)) == Values { 3.0f, 7.0f, 11.0f, 15.0f });
    CHECK (valuesOf (dsp::pairPeaks (Four (1.0f, 2.0f, 4.0f, 3.0f), y)) == Values { 2.0f, 4.0f, 6.0f, 8.0f });
    CHECK (juce::exactlyEqual (dsp::louder ({ -3.0f, 2.0f }), 3.0f));
    CHECK (juce::exactlyEqual (dsp::louder ({ -3.0f, 4.0f }), 4.0f));
    CHECK (juce::exactlyEqual (y.first(), 5.0f));
    for (const Four& z : { Four (9.0f, 1.0f, 2.0f, 3.0f), Four (1.0f, 9.0f, 2.0f, 3.0f), Four (1.0f, 2.0f, 9.0f, 3.0f), Four (1.0f, 2.0f, 3.0f, 9.0f) })
    {
        CHECK (juce::exactlyEqual (dsp::largest (z), 9.0f));
        CHECK (dsp::anyOf (z > 8.0f));
        CHECK (! dsp::anyOf (z > 9.0f));
    }
    Four a = x, b = y, c = x * 10.0f, d = y * 10.0f;
    dsp::transpose (a, b, c, d);
    CHECK (valuesOf (a) == Values { 1.0f, 5.0f, 10.0f, 50.0f });
    CHECK (valuesOf (b) == Values { 2.0f, 6.0f, 20.0f, 60.0f });
    CHECK (valuesOf (c) == Values { 3.0f, 7.0f, 30.0f, 70.0f });
    CHECK (valuesOf (d) == Values { 4.0f, 8.0f, 40.0f, 80.0f });
    float left = 0.0f, right = 0.0f;
    x.store (left, right);
    CHECK ((juce::exactlyEqual (left, 1.0f) && juce::exactlyEqual (right, 2.0f)));
    x.store (left, left); // a mono sound keeps the left one
    CHECK (juce::exactlyEqual (left, 1.0f));
}

TEST_CASE ("Curves for four numbers are exact to the last digits", "[dsp][four]")
{
    constexpr double fine = 3.5e-7; // three units in the last place
    CHECK (worstError (-0.5f, 0.4f, [] (Four x) { return dsp::log1pNear0 (x); }, [] (double x) { return std::log1p (x); }) < fine);
    CHECK (worstError (0.0f, 50.0f, [] (Four x) { return dsp::log1pAbove0 (x); }, [] (double x) { return std::log1p (x); }) < fine);
    CHECK (worstError (0.001f, 100.0f, [] (Four x) { return dsp::logOf (x + 1.5f); }, [] (double x) { return std::log ((double) ((float) x + 1.5f)); }) < fine);
    CHECK (worstError (-80.0f, 80.0f, [] (Four x) { return dsp::expOf (x); }, [] (double x) { return std::exp (x); }) < fine);
    CHECK (worstError (-30.0f, 0.0f, [] (Four x) { return dsp::expm1Below0 (x); }, [] (double x) { return std::expm1 (x); }) < fine);
    CHECK (worstError (-0.001f, 0.0f, [] (Four x) { return dsp::expm1Below0 (x); }, [] (double x) { return std::expm1 (x); }) < fine);
    CHECK (worstError (-8.0f, 8.0f, [] (Four x) { return dsp::tanhOf (x); }, [] (double x) { return std::tanh (x); }) < fine);
    CHECK (worstError (-20.0f, 20.0f, [] (Four x) { return dsp::atanOf (x); }, [] (double x) { return std::atan (x); }) < fine);

    // Sines cross zero in between, so there it is the size of the error that counts.
    constexpr double turn = juce::MathConstants<double>::twoPi;
    double worst = 0.0;
    for (int i = 0; i < 100000; ++i)
    {
        const float turns = -2.0f + 4.0f * (float) i / 100000.0f, angle = 6.0f * turns;
        Four s, c;
        dsp::sineAndCosine (angle, s, c);
        worst = std::max ({ worst, std::abs (dsp::sineOfTurns (turns).first() - std::sin (turn * turns)),
                            std::abs (s.first() - std::sin ((double) angle)), std::abs (c.first() - std::cos ((double) angle)) });
    }
    CHECK (worst < 2.5e-7);
}

TEST_CASE ("Curves for four numbers have no wrong number where their parts meet", "[dsp][four]")
{
    // 1 plus the largest number below the square root of 2, less 1, rounds up to that root. log1pAbove0() took the
    // parts for the two sides of it at once, and was off by the logarithm of 2: a loud click in Adaa, once in a while.
    constexpr double fine = 3.5e-7, root = juce::MathConstants<double>::sqrt2, half = 0.5 * 0.69314718055994531, quarter = juce::MathConstants<double>::halfPi;
    const auto log1p = [] (double x) { return std::log1p (x); };
    CHECK (worstAtSeams ({ root - 1.0, 1.0, 2.0 * root - 1.0, 3.0, 4.0 * root - 1.0, 7.0, 8.0 * root - 1.0 }, [] (Four x) { return dsp::log1pAbove0 (x); }, log1p) < fine);
    CHECK (worstAtSeams ({ -0.292893219, -0.25, 0.4 / 1.001 }, [] (Four x) { return dsp::log1pNear0 (x); }, log1p) < fine);
    CHECK (worstAtSeams ({ 0.25 * root, 0.5 * root, 1.0, root, 2.0, 2.0 * root }, [] (Four x) { return dsp::logOf (x); }, [] (double x) { return std::log (x); }) < fine);
    CHECK (worstAtSeams ({ -5.0 * half, -3.0 * half, -half, half, 3.0 * half, 5.0 * half }, [] (Four x) { return dsp::expOf (x); }, [] (double x) { return std::exp (x); }) < fine);
    CHECK (worstAtSeams ({ -half, -3.0 * half, -5.0 * half, -7.0 * half }, [] (Four x) { return dsp::expm1Below0 (x); }, [] (double x) { return std::expm1 (x); }) < fine);
    CHECK (worstAtSeams ({ 0.5 * half, -0.5 * half, 1.5 * half, 2.5 * half, 3.5 * half }, [] (Four x) { return dsp::tanhOf (x); }, [] (double x) { return std::tanh (x); }) < fine);
    CHECK (worstAtSeams ({ root - 1.0, -(root - 1.0), 1.0, root + 1.0, -(root + 1.0) }, [] (Four x) { return dsp::atanOf (x); }, [] (double x) { return std::atan (x); }) < fine);
    CHECK (worstAtSeams ({ -0.375, -0.125, 0.125, 0.25, 0.375, 0.5, 0.625, 0.875, 1.0 }, [] (Four x) { return dsp::sineOfTurns (x); },
                         [] (double x) { return std::sin (juce::MathConstants<double>::twoPi * x); }, true) < 2.5e-7);
    CHECK (worstAtSeams ({ -1.5 * quarter, -0.5 * quarter, 0.5 * quarter, quarter, 1.5 * quarter, 2.5 * quarter, 3.5 * quarter },
                         [] (Four x) { Four s, c; dsp::sineAndCosine (x, s, c); return s; }, [] (double x) { return std::sin (x); }, true) < 2.5e-7);
    CHECK (worstAtSeams ({ -1.5 * quarter, -0.5 * quarter, 0.5 * quarter, quarter, 1.5 * quarter, 2.5 * quarter, 3.5 * quarter },
                         [] (Four x) { Four s, c; dsp::sineAndCosine (x, s, c); return c; }, [] (double x) { return std::cos (x); }, true) < 2.5e-7);
}

/** Two minutes: afax_tests "[everynumber]", after a change to one of the curves. */
TEST_CASE ("Curves for four numbers are right for every number there is", "[.][everynumber]")
{
    constexpr double fine = 3.5e-7;
    constexpr float tiny = 1.0e-30f, huge = 1.0e30f;
    CHECK (worstOfAll (tiny, huge, [] (Four x) { return dsp::log1pAbove0 (x); }, [] (double x) { return std::log1p (x); }) < fine);
    CHECK (worstOfAll (tiny, 0.4f, [] (Four x) { return dsp::log1pNear0 (x); }, [] (double x) { return std::log1p (x); }) < fine);
    CHECK (worstOfAll (tiny, 0.5f, [] (Four x) { return dsp::log1pNear0 (x); }, [] (double x) { return std::log1p (x); }, -1.0f) < fine);
    CHECK (worstOfAll (tiny, huge, [] (Four x) { return dsp::logOf (x); }, [] (double x) { return std::log (x); }) < fine);
    CHECK (worstOfAll (tiny, 87.0f, [] (Four x) { return dsp::expOf (x); }, [] (double x) { return std::exp (x); }) < fine);
    CHECK (worstOfAll (tiny, 86.0f, [] (Four x) { return dsp::expOf (x); }, [] (double x) { return std::exp (x); }, -1.0f) < fine);
    CHECK (worstOfAll (tiny, 1000.0f, [] (Four x) { return dsp::expm1Below0 (x); }, [] (double x) { return std::expm1 (x); }, -1.0f) < fine);
    CHECK (worstOfAll (tiny, huge, [] (Four x) { return dsp::tanhOf (x); }, [] (double x) { return std::tanh (x); }) < fine);
    CHECK (worstOfAll (tiny, huge, [] (Four x) { return dsp::atanOf (x); }, [] (double x) { return std::atan (x); }) < fine);
    CHECK (worstOfAll (tiny, 1000.0f, [] (Four x) { return dsp::sineOfTurns (x); }, [] (double x) { return std::sin (juce::MathConstants<double>::twoPi * x); }, 1.0f, true) < 2.5e-7);
    CHECK (worstOfAll (tiny, 6283.0f, [] (Four x) { Four s, c; dsp::sineAndCosine (x, s, c); return s; }, [] (double x) { return std::sin (x); }, 1.0f, true) < 2.5e-7);
    CHECK (worstOfAll (tiny, 6283.0f, [] (Four x) { Four s, c; dsp::sineAndCosine (x, s, c); return c; }, [] (double x) { return std::cos (x); }, 1.0f, true) < 2.5e-7);
}

TEST_CASE ("A delay line gives the same sound in runs as sample by sample", "[dsp][four]")
{
    const auto sound = noise (4 * 6000, 2);
    dsp::DelayLine single, runs;
    single.setMaxSamples (900, 4);
    runs.setMaxSamples (900, 4);
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> delays (0.0f, 1100.0f); // longer than there is room for, too
    int wrong = 0;
    for (int at = 0; at + 40 < 6000;)
    {
        const int n = 1 + (int) (rng() % (unsigned) dsp::longestRun);
        // Before the run comes in: only what is older than the run can be read.
        const Four late (32.0f + delays (rng), 32.0f + delays (rng), 32.0f + delays (rng), 32.0f + delays (rng));
        const auto each = valuesOf (late);
        const int whole = 40 + (int) (rng() % 800);
        std::array<std::array<float, 36>, 4> read;
        std::array<const float*, 4> plain;
        std::vector<Values> together;
        for (int ch = 0; ch < 4; ++ch)
        {
            runs.read (ch, each[(size_t) ch], read[(size_t) ch].data(), n);
            plain[(size_t) ch] = runs.run (ch, whole);
        }
        for (int i = 0; i < n; ++i)
            together.push_back (valuesOf (runs.readChannels (0, late, i)));
        const auto one = valuesOf (runs.readFour (1, late));
        for (int k = 0; k < 4; ++k)
            wrong += same (one[(size_t) k], single.read (1, each[(size_t) k])) ? 0 : 1;

        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 4; ++ch)
            {
                const float wanted = single.read (ch, each[(size_t) ch]);
                wrong += same (read[(size_t) ch][(size_t) i], wanted) ? 0 : 1;
                wrong += same (together[(size_t) i][(size_t) ch], wanted) ? 0 : 1;
                wrong += juce::exactlyEqual (plain[(size_t) ch][i], single.readInt (ch, whole)) ? 0 : 1;
            }
            for (int ch = 0; ch < 4; ++ch)
                single.push (ch, sound[(size_t) (4 * (at + i) + ch)]);
            single.advance();
        }
        for (int ch = 0; ch < 4; ++ch)
        {
            std::array<float, dsp::longestRun> x;
            for (int i = 0; i < n; ++i)
                x[(size_t) i] = sound[(size_t) (4 * (at + i) + ch)];
            runs.push (ch, x.data(), n);
        }
        runs.advance (n);
        at += n;
    }
    CHECK (wrong == 0);
}

TEST_CASE ("Filters do the same for both channels at once as for one after the other", "[dsp][four]")
{
    constexpr double sr = 48000.0;
    constexpr int n = 4000;
    const auto left = noise (n, 4), right = noise (n, 5);
    using Type = dsp::Svf::Type;
    int wrong = 0;
    for (auto type : { Type::lowPass, Type::highPass, Type::bandPass, Type::notch, Type::bell, Type::lowShelf, Type::highShelf, Type::allPass })
    {
        dsp::Svf a, b;
        a.setup (type, sr, 700.0f, 1.3f, 5.0f);
        b.setup (type, sr, 700.0f, 1.3f, 5.0f);
        for (int start = 0; start < n; start += 500) // the state survives from run to run
        {
            dsp::Svf::Both both (b);
            for (int i = start; i < start + 500; ++i)
            {
                const auto y = valuesOf (both.process ({ left[(size_t) i], right[(size_t) i] }));
                wrong += same (y[0], a.process (left[(size_t) i], 0), 2.0e-5f) && same (y[1], a.process (right[(size_t) i], 1), 2.0e-5f) ? 0 : 1;
            }
        }
    }
    CHECK (wrong == 0);

    dsp::CutFilter cutA, cutB;
    cutA.setup (true, sr, 300.0f, 6);
    cutB.setup (true, sr, 300.0f, 6);
    dsp::OnePole poleA, poleB;
    poleA.setCutoff (sr, 2000.0f);
    poleB.setCutoff (sr, 2000.0f);
    dsp::EnvelopeFollower followA, followB;
    followA.setup (sr, 3.0f, 80.0f);
    followB.setup (sr, 3.0f, 80.0f);
    juce::dsp::LinkwitzRileyFilter<float> crossA;
    crossA.prepare ({ sr, 512, 2 });
    crossA.setCutoffFrequency (900.0f);
    auto roundA = crossA;
    roundA.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    dsp::Crossover crossB, roundB;
    crossB.setCutoff (sr, 900.0f);
    roundB.setCutoff (sr, 900.0f);
    std::array<int, 5> off {};
    {
        dsp::CutFilter::Both cut (cutB);
        dsp::OnePole::Both pole (poleB);
        dsp::EnvelopeFollower::Both follow (followB);
        for (int i = 0; i < n; ++i)
        {
            const std::array<float, 2> x { left[(size_t) i], right[(size_t) i] };
            const Four in (x[0], x[1]);
            const auto c = valuesOf (cut.process (in)), p = valuesOf (pole.lowPass (in)), f = valuesOf (follow.process (dsp::abs (in)));
            Four low, high;
            crossB.split (in, low, high);
            const auto l = valuesOf (low), h = valuesOf (high), r = valuesOf (roundB.allPass (in));
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto k = (size_t) ch;
                float lowA = 0.0f, highA = 0.0f;
                crossA.processSample (ch, x[k], lowA, highA);
                off[0] += same (c[k], cutA.process (x[k], ch), 2.0e-5f) ? 0 : 1;
                off[1] += same (p[k], poleA.lowPass (x[k], ch)) ? 0 : 1;
                off[2] += same (f[k], followA.process (std::abs (x[k]), ch)) ? 0 : 1;
                off[3] += same (l[k], lowA, 2.0e-5f) && same (h[k], highA, 2.0e-5f) ? 0 : 1;
                off[4] += same (r[k], roundA.processSample (ch, x[k]), 2.0e-5f) ? 0 : 1;
            }
        }
    }
    CHECK (off == std::array<int, 5> {});
}

TEST_CASE ("Compressors do the same for both sides at once as for one after the other", "[dsp][four]")
{
    int wrong = 0;
    const auto check = [&wrong] (Four four, float one) { wrong += same (four.first(), one, 5.0e-6f) ? 0 : 1; };
    for (int i = 0; i < 2000; ++i)
    {
        const float db = -100.0f + 0.06f * (float) i, gain = dsp::dbToGain (db);
        check (dsp::dbToGain (Four (db)) / gain, 1.0f);
        check (dsp::gainToDb (Four (gain)), dsp::gainToDb (gain));
        check (dsp::powerOf (0.9f + 0.00005f * (float) i, 0.0005f * (float) i), std::pow (0.9f + 0.00005f * (float) i, 0.0005f * (float) i));
        for (float ratio : { 1.0f, 1.5f, 4.0f, 100.0f })
            for (float knee : { 0.0f, 6.0f, 20.0f })
                check (dsp::compressorGainDb (Four (db), -18.0f, ratio, knee), dsp::compressorGainDb (db, -18.0f, ratio, knee));
    }
    CHECK (wrong == 0);

    // With Link at 0, each side is compressed as if it were alone; at 1, both get the same gain.
    const auto left = noise (6000, 7), right = noise (6000, 8);
    using Compressor = dsp::Compressor;
    for (auto character : { Compressor::Character::clean, Compressor::Character::opto, Compressor::Character::fet, Compressor::Character::vca, Compressor::Character::variMu })
        for (bool autoRelease : { false, true })
        {
            Compressor::Settings s;
            s.autoRelease = autoRelease;
            s.character = character;
            std::array<Compressor, 4> comps; // both sides linked, both unlinked, left alone, right alone
            for (size_t k = 0; k < comps.size(); ++k)
            {
                s.link = k == 0 ? 1.0f : 0.0f;
                comps[k].prepare (48000.0);
                comps[k].setSettings (s);
            }
            int apart = 0, uneven = 0;
            for (size_t i = 0; i < left.size(); ++i)
            {
                const float fade = i < 3000 ? 1.0f : 0.01f; // so that there is a release too
                const Four x (fade * left[i], 0.3f * fade * right[i]);
                const auto linked = valuesOf (comps[0].process (x)), own = valuesOf (comps[1].process (x));
                uneven += juce::exactlyEqual (linked[0], linked[1]) ? 0 : 1;
                apart += same (own[0], comps[2].process (Four (x.first())).first()) && same (own[1], comps[3].process (Four (swapped (x).first())).first()) ? 0 : 1;
            }
            CHECK (apart == 0);
            CHECK (uneven == 0);
            CHECK (comps[0].takeGainReduction() > 3.0f);
            CHECK (comps[1].takeGainReduction() == Approx (std::max (comps[2].takeGainReduction(), comps[3].takeGainReduction())).margin (1.0e-4));

            // In runs of any length, the gains are those of one sample after the other.
            for (float link : { 1.0f, 0.4f })
            {
                s.link = link;
                Compressor single, runs;
                for (auto* c : { &single, &runs })
                {
                    c->prepare (48000.0);
                    c->setSettings (s);
                }
                std::mt19937 rng (9);
                int off = 0;
                for (int at = 0; at < 5900;)
                {
                    const int n = 1 + (int) (rng() % (unsigned) dsp::longestRun);
                    dsp::Run x, gains;
                    for (int i = 0; i < n; ++i)
                        x[(size_t) i] = (at < 3000 ? 1.0f : 0.01f) * Four (left[(size_t) (at + i)], 0.3f * right[(size_t) (at + i)]);
                    runs.process (x, gains, n);
                    for (int i = 0; i < n; ++i)
                    {
                        const auto wanted = valuesOf (single.process (x[(size_t) i])), got = valuesOf (gains[(size_t) i]);
                        off += same (got[0], wanted[0], 5.0e-6f) && same (got[1], wanted[1], 5.0e-6f) ? 0 : 1;
                    }
                    at += n;
                }
                CHECK (off == 0);
                CHECK (runs.takeGainReduction() == Approx (single.takeGainReduction()).margin (1.0e-3));
            }
        }
}

TEST_CASE ("A saturator does the same in runs as sample by sample", "[dsp][four]")
{
    const auto left = noise (6000, 10), right = noise (6000, 11);
    const auto check = [&] (auto single)
    {
        auto runs = single;
        std::mt19937 rng (12);
        int off = 0;
        for (int at = 0; at < 5900;)
        {
            const int n = 1 + (int) (rng() % (unsigned) dsp::longestRun);
            dsp::Run x;
            const float level = at < 2000 ? 0.05f : (at < 4000 ? 6.0f : 1.0f);
            for (int i = 0; i < n; ++i)
                x[(size_t) i] = level * Four (left[(size_t) (at + i)], right[(size_t) (at + i)]);
            const auto in = x;
            runs.process (x, n);
            for (int i = 0; i < n; ++i)
            {
                const auto wanted = valuesOf (single.process (in[(size_t) i])), got = valuesOf (x[(size_t) i]);
                off += same (got[0], wanted[0], 1.0e-5f) && same (got[1], wanted[1], 1.0e-5f) ? 0 : 1;
            }
            at += n;
        }
        CHECK (off == 0);
    };
    check (dsp::Adaa<dsp::shapers::Tanh>());
    check (dsp::Adaa<dsp::shapers::Atan>());
    check (dsp::Adaa<dsp::shapers::Cubic>());
    check (dsp::Adaa<dsp::shapers::HardClip>());
    check (dsp::Adaa<dsp::shapers::SineFold>());
}

TEST_CASE ("The true peaks over a level are exact, and all others stay below it", "[dsp][four][limitteri]")
{
    auto sound = noise (6000, 13);
    for (size_t i = 0; i < sound.size(); ++i)
        sound[i] *= i % 1500 < 700 ? 0.9f : 0.2f; // loud and quiet stretches
    for (float floor : { 0.0f, 0.5f, 0.9f, 1.3f })
    {
        dsp::TruePeakDetector all, some;
        std::mt19937 rng (14);
        int wrong = 0, over = 0;
        for (int at = 0; at < 5900;)
        {
            const int n = 1 + (int) (rng() % (unsigned) dsp::longestRun);
            std::array<float, dsp::longestRun> peaks {};
            some.process (sound.data() + at, n, floor, peaks.data());
            for (int i = 0; i < n; ++i)
            {
                const float wanted = all.process (sound[(size_t) (at + i)]);
                over += wanted > floor ? 1 : 0;
                wrong += (wanted > floor ? juce::exactlyEqual (peaks[(size_t) i], wanted) : peaks[(size_t) i] <= floor) ? 0 : 1;
            }
            at += n;
        }
        CHECK (wrong == 0);
        CHECK (over > 10);
    }
}

TEST_CASE ("Sliding one sound along another finds what a plain loop finds", "[dsp][four][peikko]")
{
    const auto sound = noise (1400, 6);
    for (int apart : { 1, 2 })
    {
        const dsp::Slide slide (sound.data(), sound.data() + 100, 500, apart);
        for (int step = 0; step < dsp::Slide::steps; ++step)
        {
            float cross = 0.0f, own = 1.0e-9f;
            for (int i = 0; i < 500; ++i)
            {
                const float a = sound[(size_t) (i * apart)], b = sound[(size_t) (100 + step + i * apart)];
                cross += a * b;
                own += b * b;
            }
            CHECK (slide.cross[(size_t) step] == Approx (cross).margin (1.0e-4));
            CHECK (slide.own[(size_t) step] == Approx (own).margin (1.0e-4));
        }
    }

    dsp::SoundMemory memory;
    memory.prepare (1000.0, 1.0); // it goes round a few times
    std::vector<float> row (300);
    for (int i = 0; i < 5000; ++i)
        memory.push (sound[(size_t) (i % 1400)], sound[(size_t) ((i + 7) % 1400)]);
    for (std::int64_t place : { 4100, 4500, 4900 })
    {
        memory.mono (place, 300, row.data());
        int wrong = 0;
        for (int i = 0; i < 300; ++i)
            wrong += juce::exactlyEqual (row[(size_t) i], place + i < memory.now() ? memory.mono (place + i) : 0.0f) ? 0 : 1;
        CHECK (wrong == 0);
        const auto there = valuesOf (memory.read ((double) place - 50.0, 0)); // at a whole place it is the sample itself
        CHECK (there[0] == Approx (memory.at (0, place - 50)).margin (1.0e-6));
        CHECK (there[1] == Approx (memory.at (1, place - 50)).margin (1.0e-6));
    }

    dsp::Every every;
    every.set (7);
    int wrong = 0;
    for (std::int64_t place : { 0, 1, 2, 3, 4, 5, 6, 7, 8, 13, 14, 15, 30, 33, 34, 35, 36, 42, 43, 48, 49, 50, 1000, 1001, 1002, 1008 })
        wrong += every (place) == (place % 7 == 0) ? 0 : 1;
    CHECK (wrong == 0);
}
