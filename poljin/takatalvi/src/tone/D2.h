// Copied from github.com/derpmunster/takatalvi, core/src/tone/D2.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
// Two doubles side by side, left and right: SSE2 on every 64-bit PC, NEON on Apple Silicon, plain C++ elsewhere.
// Never fused, so a build gives the same bits every time. Doubles, because a filter at 35 Hz that runs
// at 192 kHz has poles too close to 1 for floats.
#include <algorithm>
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define TKT_D2_SSE 1
#elif defined(__aarch64__) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define TKT_D2_NEON 1
#endif

namespace tkt::tone {

struct D2
{
#if TKT_D2_SSE
    __m128d v = _mm_setzero_pd();
    D2() = default;
    D2 (__m128d x) noexcept : v (x) {}
    D2 (double x) noexcept : v (_mm_set1_pd (x)) {}
    D2 (double l, double r) noexcept : v (_mm_set_pd (r, l)) {}
    double left() const noexcept { return _mm_cvtsd_f64 (v); }
    double right() const noexcept { return _mm_cvtsd_f64 (_mm_unpackhi_pd (v, v)); }
    friend D2 operator+ (D2 a, D2 b) noexcept { return _mm_add_pd (a.v, b.v); }
    friend D2 operator- (D2 a, D2 b) noexcept { return _mm_sub_pd (a.v, b.v); }
    friend D2 operator* (D2 a, D2 b) noexcept { return _mm_mul_pd (a.v, b.v); }
    friend D2 operator/ (D2 a, D2 b) noexcept { return _mm_div_pd (a.v, b.v); }
    friend D2 min (D2 a, D2 b) noexcept { return _mm_min_pd (a.v, b.v); }
    friend D2 max (D2 a, D2 b) noexcept { return _mm_max_pd (a.v, b.v); }
    friend D2 root (D2 a) noexcept { return _mm_sqrt_pd (a.v); }
    friend D2 abs (D2 a) noexcept { return _mm_andnot_pd (_mm_set1_pd (-0.0), a.v); }
    /** yes where a > b, else no. */
    friend D2 pick (D2 a, D2 b, D2 yes, D2 no) noexcept { const auto m = _mm_cmpgt_pd (a.v, b.v); return _mm_or_pd (_mm_and_pd (m, yes.v), _mm_andnot_pd (m, no.v)); }
#elif TKT_D2_NEON
    float64x2_t v = vdupq_n_f64 (0);
    D2() = default;
    D2 (float64x2_t x) noexcept : v (x) {}
    D2 (double x) noexcept : v (vdupq_n_f64 (x)) {}
    D2 (double l, double r) noexcept : v (vsetq_lane_f64 (r, vdupq_n_f64 (l), 1)) {}
    double left() const noexcept { return vgetq_lane_f64 (v, 0); }
    double right() const noexcept { return vgetq_lane_f64 (v, 1); }
    friend D2 operator+ (D2 a, D2 b) noexcept { return vaddq_f64 (a.v, b.v); }
    friend D2 operator- (D2 a, D2 b) noexcept { return vsubq_f64 (a.v, b.v); }
    friend D2 operator* (D2 a, D2 b) noexcept { return vmulq_f64 (a.v, b.v); }
    friend D2 operator/ (D2 a, D2 b) noexcept { return vdivq_f64 (a.v, b.v); }
    friend D2 min (D2 a, D2 b) noexcept { return vminq_f64 (a.v, b.v); }
    friend D2 max (D2 a, D2 b) noexcept { return vmaxq_f64 (a.v, b.v); }
    friend D2 root (D2 a) noexcept { return vsqrtq_f64 (a.v); }
    friend D2 abs (D2 a) noexcept { return vabsq_f64 (a.v); }
    friend D2 pick (D2 a, D2 b, D2 yes, D2 no) noexcept { return vbslq_f64 (vcgtq_f64 (a.v, b.v), yes.v, no.v); }
#else
    double a = 0, b = 0;
    D2() = default;
    D2 (double x) noexcept : a (x), b (x) {}
    D2 (double l, double r) noexcept : a (l), b (r) {}
    double left() const noexcept { return a; }
    double right() const noexcept { return b; }
    friend D2 operator+ (D2 x, D2 y) noexcept { return { x.a + y.a, x.b + y.b }; }
    friend D2 operator- (D2 x, D2 y) noexcept { return { x.a - y.a, x.b - y.b }; }
    friend D2 operator* (D2 x, D2 y) noexcept { return { x.a * y.a, x.b * y.b }; }
    friend D2 operator/ (D2 x, D2 y) noexcept { return { x.a / y.a, x.b / y.b }; }
    friend D2 min (D2 x, D2 y) noexcept { return { std::min (x.a, y.a), std::min (x.b, y.b) }; }
    friend D2 max (D2 x, D2 y) noexcept { return { std::max (x.a, y.a), std::max (x.b, y.b) }; }
    friend D2 root (D2 x) noexcept { return { std::sqrt (x.a), std::sqrt (x.b) }; }
    friend D2 abs (D2 x) noexcept { return { std::abs (x.a), std::abs (x.b) }; }
    friend D2 pick (D2 x, D2 y, D2 yes, D2 no) noexcept { return { x.a > y.a ? yes.a : no.a, x.b > y.b ? yes.b : no.b }; }
#endif
};

/** A host may send anything. NaN becomes silence, and nothing gets in above +24 dBFS. */
inline double tame (float x) noexcept { return std::isfinite (x) ? std::clamp (static_cast<double> (x), -16.0, 16.0) : 0.0; }

} // namespace tkt::tone
