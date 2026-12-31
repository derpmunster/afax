// Copied from github.com/derpmunster/takatalvi, core/src/strings/F4.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
// Four floats side by side: SSE2 on every 64-bit PC, NEON on Apple Silicon, plain C++ elsewhere.
// Only add, subtract and multiply, never fused, so every machine gives the same bits.
#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
 #define TKT_F4_SSE 1
#elif defined(__ARM_NEON) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define TKT_F4_NEON 1
#endif

namespace tkt {

struct F4
{
#if TKT_F4_SSE
    __m128 v;
    static F4 load (const float* p) noexcept { return { _mm_load_ps (p) }; }
    static F4 all (float x) noexcept { return { _mm_set1_ps (x) }; }
    void store (float* p) const noexcept { _mm_store_ps (p, v); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return { _mm_add_ps (a.v, b.v) }; }
    friend F4 operator- (F4 a, F4 b) noexcept { return { _mm_sub_ps (a.v, b.v) }; }
    friend F4 operator* (F4 a, F4 b) noexcept { return { _mm_mul_ps (a.v, b.v) }; }
#elif TKT_F4_NEON
    float32x4_t v;
    static F4 load (const float* p) noexcept { return { vld1q_f32 (p) }; }
    static F4 all (float x) noexcept { return { vdupq_n_f32 (x) }; }
    void store (float* p) const noexcept { vst1q_f32 (p, v); }
    friend F4 operator+ (F4 a, F4 b) noexcept { return { vaddq_f32 (a.v, b.v) }; }
    friend F4 operator- (F4 a, F4 b) noexcept { return { vsubq_f32 (a.v, b.v) }; }
    friend F4 operator* (F4 a, F4 b) noexcept { return { vmulq_f32 (a.v, b.v) }; }
#else
    float v[4];
    static F4 load (const float* p) noexcept { return { { p[0], p[1], p[2], p[3] } }; }
    static F4 all (float x) noexcept { return { { x, x, x, x } }; }
    void store (float* p) const noexcept { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
    friend F4 operator+ (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] += b.v[i]; return a; }
    friend F4 operator- (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] -= b.v[i]; return a; }
    friend F4 operator* (F4 a, F4 b) noexcept { for (int i = 0; i < 4; ++i) a.v[i] *= b.v[i]; return a; }
#endif
};

} // namespace tkt
