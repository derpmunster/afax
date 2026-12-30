#pragma once
#include "Lanes.h"
#include <array>
#include <utility>

/** Circuits by their parts, for the amps and the overdrive. The units everywhere: volt, milliampere, kiloohm,
    nanofarad, millihenry and microsecond, which fit together without a factor. */
namespace poljin::drive {

/** A list of parts between nodes. Node -1 is ground. Built again whenever a knob turns, so nothing here allocates. */
class Plan
{
public:
    static constexpr int kNodes = 10, kStates = 6, kInputs = 2;

    void r (int a, int b, double kiloohm) noexcept { join (still_, a, b, 1 / std::max (kiloohm, 1e-4)); }
    /** A state: the voltage from a to b. */
    void c (int a, int b, double nanofarad) noexcept { store_[static_cast<std::size_t> (states_++)] = { a, b, nanofarad, false }; }
    /** A state: the current from a to b. */
    void l (int a, int b, double millihenry) noexcept { store_[static_cast<std::size_t> (states_++)] = { a, b, millihenry, true }; }
    /** An input: a current that flows into this node. */
    void in (int node) noexcept { into_[static_cast<std::size_t> (inputs_++)] = node; }

    struct Solved
    {
        std::array<std::array<double, kStates>, kStates> a {};
        std::array<std::array<double, kInputs>, kStates> b {};
        std::array<std::array<double, kStates>, kNodes> c {}; ///< each node's voltage from the states ...
        std::array<std::array<double, kInputs>, kNodes> d {}; ///< ... and from the inputs at that moment
    };

    /** One step of `h` microseconds by the implicit midpoint rule, for inputs given as their mean over the step.
        In the parts' own energy no step can grow, and neither can any mixture of two, so a knob may slide from one
        solution to another in a straight line. */
    Solved solve (double h) const noexcept
    {
        Solved s;
        auto g = still_;
        for (int k = 0; k < states_; ++k) join (g, at (k).a, at (k).b, at (k).coil ? h / (2 * at (k).size) : 2 * at (k).size / h);
        auto v = inverse (g);
        for (int col = 0; col < states_ + inputs_; ++col)
        {
            const auto volts = excite (v, col, [&] (const Part& p) { return p.coil ? -1.0 : 2 * p.size / h; });
            for (int k = 0; k < states_; ++k)
            {
                const auto& p = at (k);
                const double middle = across (volts, p), own = col == k ? 1 : 0;
                put (s.a, s.b, k, col, p.coil ? own + h / p.size * middle : 2 * middle - own);
            }
        }
        // At one moment a capacitor is a voltage source, here one with a very small resistance, and a coil a current source.
        static constexpr double kStiff = 1e5;
        g = still_;
        for (int k = 0; k < states_; ++k) if (! at (k).coil) join (g, at (k).a, at (k).b, kStiff);
        v = inverse (g);
        for (int col = 0; col < states_ + inputs_; ++col)
        {
            const auto volts = excite (v, col, [] (const Part& p) { return p.coil ? -1.0 : kStiff; });
            for (int n = 0; n < kNodes; ++n) put (s.c, s.d, n, col, volts[static_cast<std::size_t> (n)]);
        }
        return s;
    }

private:
    struct Part { int a = -1, b = -1; double size = 1; bool coil = false; };
    using Matrix = std::array<std::array<double, kNodes>, kNodes>;
    using Volts = std::array<double, kNodes>;

    const Part& at (int k) const noexcept { return store_[static_cast<std::size_t> (k)]; }
    static void join (Matrix& m, int a, int b, double siemens) noexcept
    {
        if (a >= 0) m[static_cast<std::size_t> (a)][static_cast<std::size_t> (a)] += siemens;
        if (b >= 0) m[static_cast<std::size_t> (b)][static_cast<std::size_t> (b)] += siemens;
        if (a < 0 || b < 0) return;
        m[static_cast<std::size_t> (a)][static_cast<std::size_t> (b)] -= siemens;
        m[static_cast<std::size_t> (b)][static_cast<std::size_t> (a)] -= siemens;
    }
    static double across (const Volts& v, const Part& p) noexcept
    {
        return (p.a >= 0 ? v[static_cast<std::size_t> (p.a)] : 0) - (p.b >= 0 ? v[static_cast<std::size_t> (p.b)] : 0);
    }
    template <typename Strength>
    Volts excite (const Matrix& v, int col, Strength strength) const noexcept
    {
        Volts out {};
        const auto push = [&] (int node, double current)
        {
            if (node >= 0) for (std::size_t n = 0; n < out.size(); ++n) out[n] += v[n][static_cast<std::size_t> (node)] * current;
        };
        if (col >= states_) { push (into_[static_cast<std::size_t> (col - states_)], 1); return out; }
        push (at (col).a, strength (at (col)));
        push (at (col).b, -strength (at (col)));
        return out;
    }
    template <typename A, typename B>
    void put (A& states, B& inputs, int row, int col, double v) const noexcept
    {
        if (col < states_) states[static_cast<std::size_t> (row)][static_cast<std::size_t> (col)] = v;
        else inputs[static_cast<std::size_t> (row)][static_cast<std::size_t> (col - states_)] = v;
    }
    /** Gauss and Jordan. These matrices are symmetric and positive, so no pivot is needed. Unused nodes stay at 0. */
    static Matrix inverse (Matrix m) noexcept
    {
        Matrix out {};
        for (std::size_t i = 0; i < m.size(); ++i) { if (m[i][i] <= 0) m[i][i] = 1; out[i][i] = 1; }
        for (std::size_t i = 0; i < m.size(); ++i)
        {
            const double k = 1 / m[i][i];
            for (std::size_t j = 0; j < m.size(); ++j) { m[i][j] *= k; out[i][j] *= k; }
            for (std::size_t r = 0; r < m.size(); ++r)
            {
                const double f = r == i ? 0 : m[r][i];
                if (f == 0) continue;
                for (std::size_t j = 0; j < m.size(); ++j) { m[r][j] -= f * m[i][j]; out[r][j] -= f * out[i][j]; }
            }
        }
        return out;
    }

    Matrix still_ {};
    std::array<Part, kStates> store_ {};
    std::array<int, kInputs> into_ {};
    int states_ = 0, inputs_ = 0;
};

/** How rows of numbers fill the registers: two rows of one sound in each, or one row of two sounds. */
template <typename V> struct Rows;
template <> struct Rows<D1>
{
    using Type = D2;
    static constexpr std::size_t kEach = 2;
    static D2 spread (D1 v) noexcept { return D2 (v.v); }
    template <typename A> static D1 get (const A& a, std::size_t i) noexcept { return i % 2 == 0 ? a[i / 2].left() : a[i / 2].right(); }
    template <typename A> static D2 all (const A& a, std::size_t i) noexcept { return i % 2 == 0 ? bothLeft (a[i / 2]) : bothRight (a[i / 2]); }
    template <typename A> static void set (A& a, std::size_t i, D1 v) noexcept { a[i / 2] = i % 2 == 0 ? D2 (v.v, a[i / 2].right()) : D2 (a[i / 2].left(), v.v); }
};
template <> struct Rows<D2>
{
    using Type = D2;
    static constexpr std::size_t kEach = 1;
    static D2 spread (D2 v) noexcept { return v; }
    template <typename A> static D2 get (const A& a, std::size_t i) noexcept { return a[i]; }
    template <typename A> static D2 all (const A& a, std::size_t i) noexcept { return a[i]; }
    template <typename A> static void set (A& a, std::size_t i, D2 v) noexcept { a[i] = v; }
};

/** The solution at work: N states, U inputs, and one node, a plate or a cathode, whose voltage is asked for. */
template <typename V, std::size_t N, std::size_t U>
class Network
{
    static constexpr std::size_t kRows = (N + 2) / 2 * 2;      ///< the states, the node, and room to fill the registers
    static constexpr std::size_t kColumns = N + U, kAll = kRows * kColumns; ///< from the states and from the inputs
    using Numbers = std::array<double, kAll>;
    using Lane = Rows<V>;
    using Kept = typename Lane::Type;
    static constexpr std::size_t kKept = kRows / Lane::kEach;

public:
    void clear() noexcept { x_.fill (Kept (0.0)); held_ = V (0.0); if (left_ > 0) now_ = to_; left_ = 0; spread(); }
    void go (const Plan::Solved& s, int node, int samples) noexcept
    {
        to_.fill (0);
        const auto& c = s.c[static_cast<std::size_t> (node)];
        const auto& d = s.d[static_cast<std::size_t> (node)];
        for (std::size_t i = 0; i < N; ++i)
        {
            for (std::size_t j = 0; j < N; ++j) at (to_, i, j) = s.a[i][j];
            for (std::size_t j = 0; j < U; ++j) at (to_, i, N + j) = s.b[i][j];
        }
        for (std::size_t j = 0; j < N + U; ++j)
            for (std::size_t i = 0; i < N; ++i) at (to_, N, j) += c[i] * at (to_, i, j);
        for (std::size_t j = 0; j < U; ++j) at (to_, N, N + j) += d[j];
        left_ = samples;
        if (samples <= 0) now_ = to_;
        else for (std::size_t i = 0; i < kAll; ++i) step_[i] = (to_[i] - now_[i]) / samples;
        spread();
    }
    /** Once for each sample, before the rest. */
    void slide() noexcept
    {
        if (left_ <= 0) return;
        if (--left_ == 0) now_ = to_;
        else for (std::size_t i = 0; i < kAll; ++i) now_[i] += step_[i];
        spread();
    }
    /** Every state from its last value, as if nothing came in. add() brings the inputs. */
    void step() noexcept
    {
        std::array<Kept, kKept> sum;
        for (std::size_t r = 0; r < kKept; ++r) sum[r] = wide_[r] * all (0);
        for (std::size_t j = 1; j < N; ++j)
        {
            const Kept by = all (j);
            for (std::size_t r = 0; r < kKept; ++r) sum[r] = sum[r] + wide_[j * kKept + r] * by;
        }
        x_ = sum;
        held_ = x (N);
    }
    /** What an input adds to them. */
    void add (std::size_t input, V u) noexcept
    {
        const Kept by = Lane::spread (u);
        for (std::size_t r = 0; r < kKept; ++r) x_[r] = x_[r] + wide_[(N + input) * kKept + r] * by;
    }
    V x (std::size_t state) const noexcept { return Lane::get (x_, state); }
    void set (std::size_t state, V v) noexcept { Lane::set (x_, state, v); }
    V b (std::size_t state, std::size_t input) const noexcept { return number (state, N + input); }
    /** The node's voltage after step(), still without an input ... */
    V held() const noexcept { return held_; }
    void hold (const Network& o) noexcept { held_ = o.held_; }
    /** ... and what each mA of an input adds to it by the end of the step. */
    V reach (std::size_t input = 0) const noexcept { return number (N, N + input); }

    template <typename W> void widenFrom (const Network<W, N, U>& o) noexcept
    {
        now_ = o.now_; to_ = o.to_; step_ = o.step_; left_ = o.left_;
        for (std::size_t i = 0; i < N; ++i) { V v; widen (o.x (i), v); set (i, v); }
        widen (o.held_, held_);
        spread();
    }

private:
    template <typename, std::size_t, std::size_t> friend class Network;
    static double& at (Numbers& n, std::size_t row, std::size_t column) noexcept { return n[column * kRows + row]; }
    Kept all (std::size_t state) const noexcept { return Lane::all (x_, state); }
    V number (std::size_t row, std::size_t column) const noexcept
    {
        if constexpr (std::is_same_v<V, D1>) return now_[column * kRows + row];
        else return wide_[column * kRows + row];
    }
    void spread() noexcept
    {
        if constexpr (std::is_same_v<V, D1>) for (std::size_t i = 0; i < wide_.size(); ++i) wide_[i] = D2 (now_[2 * i], now_[2 * i + 1]);
        else for (std::size_t i = 0; i < wide_.size(); ++i) wide_[i] = V (now_[i]);
    }

    Numbers now_ {}, to_ {}, step_ {};
    std::array<Kept, kKept * kColumns> wide_ {};
    std::array<Kept, kKept> x_ {};      ///< the states, and behind them the node
    V held_;
    int left_ = 0;
};

} // namespace poljin::drive
