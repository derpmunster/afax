#pragma once
#include <tone/D2.h>
#include <array>
#include <utility>

/** Circuits by their parts, for the amps and the overdrive. The units everywhere: volt, milliampere, kiloohm,
    nanofarad, millihenry and microsecond, which fit together without a factor. */
namespace poljin::drive {

using tkt::tone::D2;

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

/** The solution at work: N states, U inputs, and Y nodes that are looked at. */
template <std::size_t N, std::size_t U, std::size_t Y>
class Network
{
    static constexpr std::size_t kMain = (N + Y) * (N + U), kAll = kMain + Y;
    using Numbers = std::array<D2, kAll>; ///< each twice, so that a product needs no shuffling

public:
    void clear() noexcept { x.fill (D2 (0.0)); if (left_ > 0) now_ = to_; left_ = 0; }
    void go (const Plan::Solved& s, const std::array<int, Y>& nodes, int samples) noexcept
    {
        std::size_t k = 0;
        for (std::size_t i = 0; i < N + Y; ++i)
        {
            const auto node = i < N ? 0u : static_cast<std::size_t> (nodes[i - N]);
            for (std::size_t j = 0; j < N; ++j) to_[k++] = i < N ? s.a[i][j] : s.c[node][j];
            for (std::size_t j = 0; j < U; ++j) to_[k++] = i < N ? s.b[i][j] : s.d[node][j];
        }
        for (std::size_t y = 0; y < Y; ++y)
        {
            const auto node = static_cast<std::size_t> (nodes[y]);
            double all = s.d[node][0];
            for (std::size_t j = 0; j < N; ++j) all += s.c[node][j] * s.b[j][0];
            to_[k++] = D2 (all);
        }
        left_ = samples;
        if (samples <= 0) { now_ = to_; return; }
        for (std::size_t i = 0; i < kAll; ++i) step_[i] = (to_[i] - now_[i]) * D2 (1.0 / samples);
    }
    /** Once for each sample, before the rest. */
    void slide() noexcept
    {
        if (left_ <= 0) return;
        if (--left_ == 0) now_ = to_;
        else for (std::size_t i = 0; i < kAll; ++i) now_[i] = now_[i] + step_[i];
    }
    /** Every state from its last value, as if nothing came in. add() brings the inputs. */
    void step() noexcept
    {
        std::array<D2, N> y;
        for (std::size_t i = 0; i < N; ++i)
        {
            const D2* row = now_.data() + i * (N + U);
            D2 sum = row[0] * x[0];
            for (std::size_t j = 1; j < N; ++j) sum = sum + row[j] * x[j];
            y[i] = sum;
        }
        x = y;
    }
    /** What another input adds to them. */
    void add (std::size_t input, D2 u) noexcept { for (std::size_t i = 0; i < N; ++i) x[i] = x[i] + b (i, input) * u; }
    D2 b (std::size_t state, std::size_t input) const noexcept { return now_[state * (N + U) + N + input]; }
    /** A node's voltage as the states make it, without the inputs. */
    D2 at (std::size_t node) const noexcept
    {
        const D2* row = now_.data() + (N + node) * (N + U);
        D2 sum = row[0] * x[0];
        for (std::size_t j = 1; j < N; ++j) sum = sum + row[j] * x[j];
        return sum;
    }
    D2 d (std::size_t node, std::size_t input) const noexcept { return now_[(N + node) * (N + U) + N + input]; }
    /** How far the first input moves a node by the end of a step: straight away and through the states. */
    D2 reach (std::size_t node) const noexcept { return now_[kMain + node]; }

    std::array<D2, N> x {};

private:
    Numbers now_ {}, to_ {}, step_ {};
    int left_ = 0;
};

} // namespace poljin::drive
