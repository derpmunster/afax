#pragma once
#include <tone/D2.h>
#include <algorithm>
#include <cmath>
#include <type_traits>

/** The amps are written once for any number of sounds side by side. A guitar is one sound until a pedal makes it two,
    and one costs little more than half. Where one sound needs a further
    round of Newton's, the other gets it too, so the two ways differ, but only far below what can be heard. */
namespace poljin::drive {

using tkt::tone::D2;

/** One sound. */
struct D1
{
    double v = 0;
    D1() = default;
    D1 (double x) noexcept : v (x) {}
    friend D1 operator+ (D1 a, D1 b) noexcept { return a.v + b.v; }
    friend D1 operator- (D1 a, D1 b) noexcept { return a.v - b.v; }
    friend D1 operator* (D1 a, D1 b) noexcept { return a.v * b.v; }
    friend D1 operator/ (D1 a, D1 b) noexcept { return a.v / b.v; }
    friend D1 min (D1 a, D1 b) noexcept { return a.v < b.v ? a.v : b.v; }
    friend D1 max (D1 a, D1 b) noexcept { return a.v > b.v ? a.v : b.v; }
    friend D1 abs (D1 a) noexcept { return std::abs (a.v); }
    friend D1 pick (D1 a, D1 b, D1 yes, D1 no) noexcept { return a.v > b.v ? yes : no; }
};

/** Two tubes of two sounds. */
struct D4
{
    D2 a, b;
    D4() = default;
    D4 (double x) noexcept : a (x), b (x) {}
    D4 (D2 x, D2 y) noexcept : a (x), b (y) {}
    friend D4 operator+ (D4 x, D4 y) noexcept { return { x.a + y.a, x.b + y.b }; }
    friend D4 operator- (D4 x, D4 y) noexcept { return { x.a - y.a, x.b - y.b }; }
    friend D4 operator* (D4 x, D4 y) noexcept { return { x.a * y.a, x.b * y.b }; }
    friend D4 operator/ (D4 x, D4 y) noexcept { return { x.a / y.a, x.b / y.b }; }
    friend D4 min (D4 x, D4 y) noexcept { return { min (x.a, y.a), min (x.b, y.b) }; }
    friend D4 max (D4 x, D4 y) noexcept { return { max (x.a, y.a), max (x.b, y.b) }; }
    friend D4 abs (D4 x) noexcept { return { abs (x.a), abs (x.b) }; }
    friend D4 pick (D4 x, D4 y, D4 yes, D4 no) noexcept { return { pick (x.a, y.a, yes.a, no.a), pick (x.b, y.b, yes.b, no.b) }; }
};

/** Whole numbers from 0 up, and the same as doubles. */
struct Whole2 { int l, r; D2 back; };
inline Whole2 whole (D2 x) noexcept
{
#if TKT_D2_SSE
    const __m128i n = _mm_cvttpd_epi32 (x.v);
    return { _mm_cvtsi128_si32 (n), _mm_cvtsi128_si32 (_mm_shuffle_epi32 (n, 1)), D2 (_mm_cvtepi32_pd (n)) };
#else
    const int l = static_cast<int> (x.left()), r = static_cast<int> (x.right());
    return { l, r, D2 (l, r) };
#endif
}

inline D2 bothLeft (D2 x) noexcept
{
#if TKT_D2_SSE
    return D2 (_mm_unpacklo_pd (x.v, x.v));
#else
    return D2 (x.left());
#endif
}
inline D2 bothRight (D2 x) noexcept
{
#if TKT_D2_SSE
    return D2 (_mm_unpackhi_pd (x.v, x.v));
#else
    return D2 (x.right());
#endif
}

inline double biggest (D1 x) noexcept { return x.v; }
inline double biggest (D2 x) noexcept { return std::max (x.left(), x.right()); }
inline double biggest (D4 x) noexcept { return biggest (max (x.a, x.b)); }

/** The two tubes of a push-pull stage beside each other: for one sound they fill one register. */
template <typename V> struct PairOf;
template <> struct PairOf<D1>
{
    using Type = D2;
    static D2 both (D1 x) noexcept { return D2 (x.v); }
    static D2 join (D1 a, D1 b) noexcept { return D2 (a.v, b.v); }
    static D1 first (D2 p) noexcept { return p.left(); }
    static D1 second (D2 p) noexcept { return p.right(); }
};
template <> struct PairOf<D2>
{
    using Type = D4;
    static D4 both (D2 x) noexcept { return { x, x }; }
    static D4 join (D2 a, D2 b) noexcept { return { a, b }; }
    static D2 first (const D4& p) noexcept { return p.a; }
    static D2 second (const D4& p) noexcept { return p.b; }
};

/** From one sound to two alike, or back to the left one. */
inline void widen (D1 from, D2& to) noexcept { to = D2 (from.v); }
inline void widen (D2 from, D1& to) noexcept { to = from.left(); }
inline void widen (const D4& from, D2& to) noexcept { to = D2 (from.a.left(), from.b.left()); }
inline void widen (D2 from, D4& to) noexcept { to = { D2 (from.left()), D2 (from.right()) }; }

} // namespace poljin::drive
