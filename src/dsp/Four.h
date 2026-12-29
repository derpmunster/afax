#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

#if JUCE_INTEL
 #include <emmintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
 #include <arm_neon.h>
#else
 #error "dsp::Four needs the vector instructions of a 64-bit Intel or ARM processor"
#endif

namespace afax::dsp
{

/** Four numbers that go through the same arithmetic at once, with the vector instructions every computer the
    plugin runs on has. Each of them gets what a float on its own would get, so a loop can move from float to Four
    without changing the sound: to the last bit on Intel, and within that bit on ARM, where compilers join a
    multiplication and an addition of floats into one step. A stereo sound sits in the first two. */
struct Four
{
   #if JUCE_INTEL
    using Native = __m128;
   #else
    using Native = float32x4_t;
   #endif
    Native v;

    Four() noexcept : Four (0.0f) {}
    Four (Native n) noexcept : v (n) {}
   #if JUCE_INTEL
    Four (float all) noexcept : v (_mm_set1_ps (all)) {}
    Four (float a, float b, float c = 0.0f, float d = 0.0f) noexcept : v (_mm_setr_ps (a, b, c, d)) {}
    static Four load (const float* from) noexcept { return _mm_loadu_ps (from); }
    void store (float* to) const noexcept { _mm_storeu_ps (to, v); }
    float first() const noexcept { return _mm_cvtss_f32 (v); }
    /** The first two only. If both are the same place, it keeps the first. */
    void store (float& a, float& b) const noexcept
    {
        _mm_store_ss (&b, _mm_shuffle_ps (v, v, _MM_SHUFFLE (1, 1, 1, 1)));
        _mm_store_ss (&a, v);
    }
   #else
    Four (float all) noexcept : v (vdupq_n_f32 (all)) {}
    Four (float a, float b, float c = 0.0f, float d = 0.0f) noexcept
    {
        const float all[4] { a, b, c, d };
        v = vld1q_f32 (all);
    }
    static Four load (const float* from) noexcept { return vld1q_f32 (from); }
    void store (float* to) const noexcept { vst1q_f32 (to, v); }
    float first() const noexcept { return vgetq_lane_f32 (v, 0); }
    void store (float& a, float& b) const noexcept
    {
        vst1q_lane_f32 (&b, v, 1);
        vst1q_lane_f32 (&a, v, 0);
    }
   #endif

    Four& operator+= (Four b) noexcept;
    Four& operator-= (Four b) noexcept;
    Four& operator*= (Four b) noexcept;
};

/** Where something is true of four numbers. */
struct Which { Four::Native bits; };

/** Four whole numbers. */
struct FourInts
{
   #if JUCE_INTEL
    __m128i v;
    void store (int* to) const noexcept { _mm_storeu_si128 (reinterpret_cast<__m128i*> (to), v); }
   #else
    int32x4_t v;
    void store (int* to) const noexcept { vst1q_s32 (to, v); }
   #endif
};

#if JUCE_INTEL
inline Four operator+ (Four a, Four b) noexcept { return _mm_add_ps (a.v, b.v); }
inline Four operator- (Four a, Four b) noexcept { return _mm_sub_ps (a.v, b.v); }
inline Four operator* (Four a, Four b) noexcept { return _mm_mul_ps (a.v, b.v); }
inline Four operator/ (Four a, Four b) noexcept { return _mm_div_ps (a.v, b.v); }
inline Four operator- (Four a) noexcept { return _mm_xor_ps (a.v, _mm_set1_ps (-0.0f)); }
inline Which operator< (Four a, Four b) noexcept { return { _mm_cmplt_ps (a.v, b.v) }; }
inline Which operator> (Four a, Four b) noexcept { return { _mm_cmpgt_ps (a.v, b.v) }; }
inline Which operator& (Which a, Which b) noexcept { return { _mm_and_ps (a.bits, b.bits) }; }
inline Which operator| (Which a, Which b) noexcept { return { _mm_or_ps (a.bits, b.bits) }; }
/** One bit for each of the four. */
inline std::uint8_t bitsOf (Which w) noexcept { return (std::uint8_t) _mm_movemask_ps (w.bits); }
inline bool anyOf (Which w) noexcept { return _mm_movemask_ps (w.bits) != 0; }
/** `a` where it is true, `b` where it isn't. */
inline Four choose (Which w, Four a, Four b) noexcept { return _mm_or_ps (_mm_and_ps (w.bits, a.v), _mm_andnot_ps (w.bits, b.v)); }
inline Four min (Four a, Four b) noexcept { return _mm_min_ps (a.v, b.v); }
inline Four max (Four a, Four b) noexcept { return _mm_max_ps (a.v, b.v); }
inline Four abs (Four a) noexcept { return _mm_andnot_ps (_mm_set1_ps (-0.0f), a.v); }
inline Four sqrt (Four a) noexcept { return _mm_sqrt_ps (a.v); }
/** The size of `a` with the sign of `b`. */
inline Four copySign (Four a, Four b) noexcept
{
    const __m128 sign = _mm_set1_ps (-0.0f);
    return _mm_or_ps (_mm_andnot_ps (sign, a.v), _mm_and_ps (sign, b.v));
}
/** Without what is behind the point. */
inline FourInts truncated (Four a) noexcept { return { _mm_cvttps_epi32 (a.v) }; }
inline FourInts nearest (Four a) noexcept { return { _mm_cvtps_epi32 (a.v) }; }
inline Four toFour (FourInts a) noexcept { return _mm_cvtepi32_ps (a.v); }
/** 2 to the power of a whole number from -126 to 127. */
inline Four powerOfTwo (FourInts k) noexcept { return _mm_castsi128_ps (_mm_slli_epi32 (_mm_add_epi32 (k.v, _mm_set1_epi32 (127)), 23)); }
/** Where one of the lowest bits is set: `bit` 0 for odd numbers. */
inline Which hasBit (FourInts k, int bit) noexcept { return { _mm_castsi128_ps (_mm_srai_epi32 (_mm_slli_epi32 (k.v, 31 - bit), 31)) }; }
/** A positive number is `rest` times 2 to the power of what comes back; `rest` is between 0.707 and 1.414. */
inline Four takePowerOfTwo (Four a, Four& rest) noexcept
{
    const __m128i bits = _mm_castps_si128 (a.v), k = _mm_srai_epi32 (_mm_sub_epi32 (bits, _mm_set1_epi32 (0x3f3504f3)), 23);
    rest = _mm_castsi128_ps (_mm_sub_epi32 (bits, _mm_slli_epi32 (k, 23)));
    return _mm_cvtepi32_ps (k);
}
/** Rows become columns. */
inline void transpose (Four& a, Four& b, Four& c, Four& d) noexcept { _MM_TRANSPOSE4_PS (a.v, b.v, c.v, d.v); }
/** The first and the second change places. */
inline Four swapped (Four a) noexcept { return _mm_shuffle_ps (a.v, a.v, _MM_SHUFFLE (3, 2, 0, 1)); }
/** The first two of `a`, then the first two of `b`; and the last two of both. */
inline Four firstHalves (Four a, Four b) noexcept { return _mm_movelh_ps (a.v, b.v); }
inline Four lastHalves (Four a, Four b) noexcept { return _mm_movehl_ps (b.v, a.v); }
/** The largest of the four. */
inline float largest (Four a) noexcept
{
    const auto pairs = _mm_max_ps (a.v, _mm_movehl_ps (a.v, a.v));
    return _mm_cvtss_f32 (_mm_max_ss (pairs, _mm_shuffle_ps (pairs, pairs, 1)));
}
/** What neighbours add up to: the two pairs of `a`, then the two of `b`. And the larger of each pair. */
inline Four pairSums (Four a, Four b) noexcept
{
    return _mm_add_ps (_mm_shuffle_ps (a.v, b.v, _MM_SHUFFLE (2, 0, 2, 0)), _mm_shuffle_ps (a.v, b.v, _MM_SHUFFLE (3, 1, 3, 1)));
}
inline Four pairPeaks (Four a, Four b) noexcept
{
    return _mm_max_ps (_mm_shuffle_ps (a.v, b.v, _MM_SHUFFLE (2, 0, 2, 0)), _mm_shuffle_ps (a.v, b.v, _MM_SHUFFLE (3, 1, 3, 1)));
}
#else
inline Four operator+ (Four a, Four b) noexcept { return vaddq_f32 (a.v, b.v); }
inline Four operator- (Four a, Four b) noexcept { return vsubq_f32 (a.v, b.v); }
inline Four operator* (Four a, Four b) noexcept { return vmulq_f32 (a.v, b.v); }
inline Four operator/ (Four a, Four b) noexcept { return vdivq_f32 (a.v, b.v); }
inline Four operator- (Four a) noexcept { return vnegq_f32 (a.v); }
inline Which operator< (Four a, Four b) noexcept { return { vreinterpretq_f32_u32 (vcltq_f32 (a.v, b.v)) }; }
inline Which operator> (Four a, Four b) noexcept { return { vreinterpretq_f32_u32 (vcgtq_f32 (a.v, b.v)) }; }
inline Which operator& (Which a, Which b) noexcept { return { vreinterpretq_f32_u32 (vandq_u32 (vreinterpretq_u32_f32 (a.bits), vreinterpretq_u32_f32 (b.bits))) }; }
inline Which operator| (Which a, Which b) noexcept { return { vreinterpretq_f32_u32 (vorrq_u32 (vreinterpretq_u32_f32 (a.bits), vreinterpretq_u32_f32 (b.bits))) }; }
inline std::uint8_t bitsOf (Which w) noexcept
{
    const std::uint32_t bit[4] { 1, 2, 4, 8 };
    return (std::uint8_t) vaddvq_u32 (vandq_u32 (vreinterpretq_u32_f32 (w.bits), vld1q_u32 (bit)));
}
inline bool anyOf (Which w) noexcept { return vmaxvq_u32 (vreinterpretq_u32_f32 (w.bits)) != 0; }
inline Four choose (Which w, Four a, Four b) noexcept { return vbslq_f32 (vreinterpretq_u32_f32 (w.bits), a.v, b.v); }
inline Four min (Four a, Four b) noexcept { return vminnmq_f32 (a.v, b.v); }
inline Four max (Four a, Four b) noexcept { return vmaxnmq_f32 (a.v, b.v); }
inline Four abs (Four a) noexcept { return vabsq_f32 (a.v); }
inline Four sqrt (Four a) noexcept { return vsqrtq_f32 (a.v); }
inline Four copySign (Four a, Four b) noexcept { return vbslq_f32 (vdupq_n_u32 (0x80000000u), b.v, a.v); }
inline FourInts truncated (Four a) noexcept { return { vcvtq_s32_f32 (a.v) }; }
inline FourInts nearest (Four a) noexcept { return { vcvtnq_s32_f32 (a.v) }; }
inline Four toFour (FourInts a) noexcept { return vcvtq_f32_s32 (a.v); }
inline Four powerOfTwo (FourInts k) noexcept { return vreinterpretq_f32_s32 (vshlq_n_s32 (vaddq_s32 (k.v, vdupq_n_s32 (127)), 23)); }
inline Which hasBit (FourInts k, int bit) noexcept { return { vreinterpretq_f32_u32 (vtstq_s32 (k.v, vdupq_n_s32 (1 << bit))) }; }
inline Four takePowerOfTwo (Four a, Four& rest) noexcept
{
    const int32x4_t bits = vreinterpretq_s32_f32 (a.v), k = vshrq_n_s32 (vsubq_s32 (bits, vdupq_n_s32 (0x3f3504f3)), 23);
    rest = vreinterpretq_f32_s32 (vsubq_s32 (bits, vshlq_n_s32 (k, 23)));
    return vcvtq_f32_s32 (k);
}
inline void transpose (Four& a, Four& b, Four& c, Four& d) noexcept
{
    const auto ab = vtrnq_f32 (a.v, b.v), cd = vtrnq_f32 (c.v, d.v);
    a = vcombine_f32 (vget_low_f32 (ab.val[0]), vget_low_f32 (cd.val[0]));
    b = vcombine_f32 (vget_low_f32 (ab.val[1]), vget_low_f32 (cd.val[1]));
    c = vcombine_f32 (vget_high_f32 (ab.val[0]), vget_high_f32 (cd.val[0]));
    d = vcombine_f32 (vget_high_f32 (ab.val[1]), vget_high_f32 (cd.val[1]));
}
inline Four swapped (Four a) noexcept { return vcombine_f32 (vrev64_f32 (vget_low_f32 (a.v)), vget_high_f32 (a.v)); }
inline Four firstHalves (Four a, Four b) noexcept { return vcombine_f32 (vget_low_f32 (a.v), vget_low_f32 (b.v)); }
inline Four lastHalves (Four a, Four b) noexcept { return vcombine_f32 (vget_high_f32 (a.v), vget_high_f32 (b.v)); }
inline float largest (Four a) noexcept { return vmaxvq_f32 (a.v); }
inline Four pairSums (Four a, Four b) noexcept { return vpaddq_f32 (a.v, b.v); }
inline Four pairPeaks (Four a, Four b) noexcept { return vpmaxq_f32 (a.v, b.v); }
#endif

inline Four& Four::operator+= (Four b) noexcept { return *this = *this + b; }
inline Four& Four::operator-= (Four b) noexcept { return *this = *this - b; }
inline Four& Four::operator*= (Four b) noexcept { return *this = *this * b; }

/** The louder of left and right. */
inline float louder (Four x) noexcept
{
    x = abs (x);
    return max (x, swapped (x)).first();
}

/** Sound goes through an effect in runs of at most this many samples, one step after the other. */
constexpr int longestRun = 32;
using Run = std::array<Four, (size_t) longestRun>;

/** Calls `work (start, n)` for every run of a block. */
template <typename Work>
void inRuns (int numSamples, Work&& work)
{
    for (int start = 0; start < numSamples; start += longestRun)
        work (start, std::min (longestRun, numSamples - start));
}

//==============================================================================
// Curves, as exact as those of the C library: they are off by a unit in the last place or two. With
// AFAX_LIBRARY_CURVES the library's own take their place. That is slow and only for comparing versions of the
// plugin bit by bit: it shows that nothing else has changed.

/** The function of the C library, one by one. */
template <typename Function>
Four oneByOne (Four x, Function&& f) noexcept
{
    float a[4];
    x.store (a);
    return { f (a[0]), f (a[1]), f (a[2]), f (a[3]) };
}

namespace curves
{
    constexpr float ln2High = 0.693145752f, ln2Low = 1.42860677e-6f; // together the logarithm of 2

    /** e to the power of r, less 1 + r, for r within half the logarithm of 2. */
    inline Four expRest (Four r) noexcept
    {
        return r * r * (0.5f + r * (0.166666657f + r * (0.0416663475f + r * (0.00833339151f + r * (0.00139416521f + r * 0.000198459587f)))));
    }
    /** The logarithm of 1 + z, for z from -0.293 to 0.415. */
    inline Four logNear1 (Four z) noexcept
    {
        const Four q = 0.333333105f + z * (-0.250000089f + z * (0.200022161f + z * (-0.166681871f + z * (0.142175451f + z * (-0.124005415f + z * (0.11898876f + z * (-0.117131136f + z * 0.0676855296f)))))));
        return z + z * z * (z * q - 0.5f);
    }
}

/** A sine that takes 1 for a full turn; `x` from -1000 to 1000. */
inline Four sineOfTurns (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::sin (juce::MathConstants<float>::twoPi * t); });
   #else
    const auto quarter = nearest (x * 4.0f);
    const Four t = x - 0.25f * toFour (quarter), u = t * t; // both exact
    const Four s = t * (6.28318548f + u * (-41.3416595f + u * (81.5923309f + u * -75.3922501f)));
    const Four c = 1.0f + u * (-19.7392082f + u * (64.9393234f + u * (-85.4437180f + u * 59.2449722f)));
    const Four y = choose (hasBit (quarter, 0), c, s);
    return choose (hasBit (quarter, 1), -y, y);
   #endif
}

/** Sine and cosine of an angle in radians, up to a thousand turns either way. */
inline void sineAndCosine (Four x, Four& sine, Four& cosine) noexcept
{
   #if AFAX_LIBRARY_CURVES
    sine = oneByOne (x, [] (float t) { return std::sin (t); });
    cosine = oneByOne (x, [] (float t) { return std::cos (t); });
   #else
    const auto quarter = nearest (x * 0.636619772f);
    const Four n = toFour (quarter);
    const Four r = ((x - n * 1.5703125f) - n * 4.83751297e-4f) - n * 7.54978995e-8f, u = r * r; // a quarter of a turn in three parts
    const Four s = r + r * u * (-0.166666552f + u * (0.00833215564f + u * -0.000195146320f));
    const Four c = 1.0f + u * (-0.5f + u * (0.0416666456f + u * (-0.00138873619f + u * 2.44377297e-5f)));
    const auto odd = hasBit (quarter, 0), half = hasBit (quarter, 1);
    const Four a = choose (odd, c, s), b = choose (odd, s, c);
    sine = choose (half, -a, a);
    cosine = choose (hasBit (nearest (n + 1.0f), 1), -b, b);
   #endif
}

/** e to the power of x, for x from -87 to 88: any gain there is. */
inline Four expOf (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::exp (t); });
   #else
    x = min (max (x, -87.0f), 88.0f);
    const auto k = nearest (x * 1.44269504f);
    const Four n = toFour (k), r = (x - n * curves::ln2High) - n * curves::ln2Low;
    return powerOfTwo (k) * (1.0f + (r + curves::expRest (r)));
   #endif
}

/** e to the power of x, minus 1, for x from 0 down. Exact near 0 too. */
inline Four expm1Below0 (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::expm1 (t); });
   #else
    x = max (x, -60.0f); // -1 from there on
    const auto k = nearest (x * 1.44269504f);
    const Four n = toFour (k), r = (x - n * curves::ln2High) - n * curves::ln2Low;
    const Four scale = powerOfTwo (k);
    return scale * (r + curves::expRest (r)) + (scale - 1.0f);
   #endif
}

/** The natural logarithm of a positive number. */
inline Four logOf (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::log (t); });
   #else
    Four m;
    const Four k = takePowerOfTwo (x, m);
    return k * curves::ln2High + (curves::logNear1 (m - 1.0f) + k * curves::ln2Low);
   #endif
}

/** A positive number to any power, as long as the result is one that expOf() can give. */
inline Four powerOf (Four x, Four exponent) noexcept
{
   #if AFAX_LIBRARY_CURVES
    float a[4], b[4];
    x.store (a);
    exponent.store (b);
    return { std::pow (a[0], b[0]), std::pow (a[1], b[1]), std::pow (a[2], b[2]), std::pow (a[3], b[3]) };
   #else
    return expOf (exponent * logOf (x));
   #endif
}

/** The natural logarithm of 1 + x, for x from -0.5 to 0.4. Exact near 0 too. */
inline Four log1pNear0 (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::log1p (t); });
   #else
    const auto twice = x < -0.292893219f; // there the logarithm of twice as much, less that of 2
    const Four y = curves::logNear1 (choose (twice, x + (x + 1.0f), x));
    return choose (twice, y - 0.693147182f, y);
   #endif
}

/** The natural logarithm of 1 + x, for x from 0 up. Exact near 0 too. */
inline Four log1pAbove0 (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::log1p (t); });
   #else
    const Four u = 1.0f + x, lost = choose (x < 1.0f, x - (u - 1.0f), 1.0f - (u - x)); // what adding 1 rounded off
    Four m;
    const Four k = takePowerOfTwo (u, m);
    const Four z = choose (k < 0.5f, x, (m - 1.0f) + lost * (m / u)); // k decides, or it's off by the logarithm of 2 where u rounds up to the next one
    return k * curves::ln2High + (curves::logNear1 (z) + k * curves::ln2Low);
   #endif
}

/** The hyperbolic tangent. */
inline Four tanhOf (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::tanh (t); });
   #else
    const Four e = expm1Below0 (-2.0f * abs (x));
    return copySign (-e / (2.0f + e), x);
   #endif
}

/** The angle, in radians, that has this tangent. */
inline Four atanOf (Four x) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (x, [] (float t) { return std::atan (t); });
   #else
    // Measured from 90, 45 or 0 degrees, whichever is nearest.
    const Four a = abs (x);
    const auto steep = a > 2.41421356f, flat = a < 0.414213562f;
    const Four z = choose (steep, -1.0f, choose (flat, a, a - 1.0f)) / choose (steep, a, choose (flat, 1.0f, a + 1.0f)), u = z * z;
    const Four y = z + z * u * (-0.333333164f + u * (0.19998461f + u * (-0.142433107f + u * (0.105920784f + u * -0.0607361197f))));
    return copySign (choose (steep, 1.57079637f, choose (flat, 0.0f, 0.785398185f)) + y, x);
   #endif
}

} // namespace afax::dsp
