#include "Tuner.h"
#include "Shifter.h"
#include <algorithm>
#include <cmath>

namespace poljin {
using namespace tkt::tone;

void Tuner::prepare (double rate)
{
    every_ = rate < 70000 ? 4 : rate < 140000 ? 8 : 16;
    rate_ = rate / every_;
    each_ = static_cast<int> (0.05 * rate_);
    line_.assign (kSize, 0.0f);
    flat_.assign (static_cast<std::size_t> (kWindow + kLongest + 2), 0.0f);
    like_.assign (static_cast<std::size_t> (kLongest + 2), 0.0f);
    cut_.c = highPass (18, 0.7, rate);
    for (std::size_t k = 0; k < 3; ++k) top_[k].c = lowPass (3000, 0.5 / std::cos (kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate);
    reset();
}

void Tuner::reset() noexcept
{
    std::fill (line_.begin(), line_.end(), 0.0f);
    cut_.clear();
    for (auto& f : top_) f.clear();
    last_ = before_ = 0;
    skip_ = at_ = hop_ = since_ = missed_ = 0;
    hz_ = 0;
    sure_ = 0;
}

void Tuner::listen (const float* x, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const double y = top_[2] (top_[1] (top_[0] (cut_ (D2 (tame (x[i])))))).left();
        if (++skip_ < every_) continue;
        skip_ = 0;
        at_ = (at_ + 1) & (kSize - 1);
        line_[static_cast<std::size_t> (at_)] = static_cast<float> (y);
        if (since_ < kSize) ++since_;
        if (++hop_ < each_) continue;
        hop_ = 0;
        find();
    }
}

void Tuner::find() noexcept
{
    double power = 0;
    for (int i = 0; i < each_; ++i) power += static_cast<double> (at (i)) * static_cast<double> (at (i));
    power /= each_;
    if (power > 8 * before_) since_ = std::min (since_, each_); // struck again
    before_ = power;

    float sure = 0;
    const double about = power > kLoud ? period (sure) : 0;
    if (about <= 0)
    {
        // The last note stays for a moment, and then there is none.
        if (++missed_ > 6) { hz_.store (0, std::memory_order_relaxed); last_ = 0; since_ = 0; }
        sure_.store (0, std::memory_order_relaxed);
        return;
    }
    missed_ = 0;
    double hz = rate_ / about;
    if (last_ > 0 && std::abs (std::log2 (hz / last_)) > 0.04) since_ = std::min (since_, each_); // another note
    hz = exact (hz);
    // Hiss makes the answer tremble by a fraction of a cent. A peg that is turned moves it by more.
    last_ = last_ > 0 && std::abs (std::log2 (hz / last_)) < 1.0 / 400 ? last_ + 0.4 * (hz - last_) : hz;
    hz_.store (static_cast<float> (last_), std::memory_order_relaxed);
    sure_.store (sure, std::memory_order_relaxed);
}

/** McLeod's normalised square difference. */
double Tuner::period (float& sure) noexcept
{
    float* x = flat_.data();
    const int size = static_cast<int> (flat_.size());
    for (int i = 0; i < size; ++i) x[i] = at (i);
    double own = 0;
    for (int i = 0; i < kWindow; ++i) own += static_cast<double> (x[i]) * static_cast<double> (x[i]);
    double other = own;
    const int count = static_cast<int> (like_.size());
    const auto c = [this] (int k) -> float& { return like_[static_cast<std::size_t> (k)]; };
    for (int lag = 0; lag < count; ++lag)
    {
        c (lag) = static_cast<float> (2 * static_cast<double> (pitch::dot (x, x + lag, kWindow)) / (own + other + 1e-12));
        if (lag + kWindow < size) other += static_cast<double> (x[lag + kWindow]) * static_cast<double> (x[lag + kWindow]);
        other -= static_cast<double> (x[lag]) * static_cast<double> (x[lag]);
    }
    int start = 1;
    while (start < kLongest && c (start) > 0.2f) ++start;
    const auto peak = [&] (int k) { return c (k) >= c (k - 1) && c (k) > c (k + 1); };
    // How high a hill is between the samples: the shortest periods are only eight of them long.
    const auto height = [&] (int k)
    {
        const float bend = c (k - 1) - 2 * c (k) + c (k + 1), side = c (k + 1) - c (k - 1);
        return bend < -1e-9f ? std::min (1.0f, c (k) - side * side / (8 * bend)) : c (k);
    };
    float best = 0;
    for (int k = std::max (start, kShortest); k <= kLongest; ++k) if (peak (k)) best = std::max (best, height (k));
    sure = std::clamp ((best - 0.8f) / 0.15f, 0.0f, 1.0f);
    if (best < 0.8f) return 0;
    for (int k = std::max (start, kShortest); k <= kLongest; ++k)
    {
        if (! peak (k) || height (k) < 0.94f * best) continue;
        const auto top = [&] (int j)
        {
            const double a = static_cast<double> (c (j - 1)), b = static_cast<double> (c (j)), d = static_cast<double> (c (j + 1)), bend = a - 2 * b + d;
            return j + (bend < -1e-12 ? std::clamp (0.5 * (a - d) / bend, -0.5, 0.5) : 0.0);
        };
        double p = top (k);
        for (int times = 2; times * p < kLongest - 1; times *= 2) // over many short periods
        {
            const int near = static_cast<int> (std::lround (times * p));
            int j = near;
            for (int m = near - 1; m <= near + 1; ++m) if (c (m) > c (j)) j = m;
            p = top (j) / times;
        }
        return p;
    }
    return 0;
}

double Tuner::exact (double hz) const noexcept
{
    // Three moments, as far apart as the note is old. The near two say which way the far two have turned.
    const int have = std::min (since_, static_cast<int> (0.36 * rate_));
    const int window = static_cast<int> (0.58 * have), far = have - window, near = far / 5;
    if (window * hz / rate_ < 3.2 || near < 2) return hz; // too young: what is known has to do
    struct Pointer { double re = 0, im = 0; double size() const { return re * re + im * im; } };
    const auto look = [&] (double tone, int behind)
    {
        // Turned back at `tone`, with one clock for all moments
        const double by = 2 * kPi * tone / rate_, cs = std::cos (by), sn = std::sin (by), ws = std::cos (2 * kPi / window), wn = std::sin (2 * kPi / window);
        double a = std::cos (by * behind), b = std::sin (by * behind), u = ws, v = wn;
        Pointer p;
        for (int i = 0; i < window; ++i)
        {
            const double x = static_cast<double> (at (behind + i)) * (1 - u);
            p.re += x * a;
            p.im += x * b;
            const double na = a * cs - b * sn, nu = u * ws - v * wn;
            b = a * sn + b * cs;
            a = na;
            v = u * wn + v * ws;
            u = nu;
        }
        return p;
    };
    std::array<Pointer, 3> newest;
    double most = 0;
    for (std::size_t h = 0; h < 3; ++h)
    {
        const double tone = hz * static_cast<double> (h + 1);
        if (tone > 2900) break;
        newest[h] = look (tone, 0);
        most = std::max (most, newest[h].size());
    }
    std::size_t h = 0;
    while (h < 2 && newest[h].size() < 0.0025 * most) ++h; // 26 dB under the strongest: too weak to go by
    const double tone = hz * static_cast<double> (h + 1);
    const auto turned = [] (const Pointer& now, const Pointer& then) { return std::atan2 (now.im * then.re - now.re * then.im, now.re * then.re + now.im * then.im); };
    // The pointer's angle falls with time where the tone is higher than thought: x turned by exp (+i w behind) keeps the phase of the newest.
    const double a = turned (newest[h], look (tone, near)) / near;
    double b = turned (newest[h], look (tone, far));
    b += 2 * kPi * std::round ((a * far - b) / (2 * kPi));
    const double off = b / far * rate_ / (2 * kPi);
    return std::abs (off) < 0.03 * tone ? (tone + off) / static_cast<double> (h + 1) : hz;
}

Tuner::Reading Tuner::read() const noexcept
{
    Reading r;
    r.hz = hz_.load (std::memory_order_relaxed);
    r.confidence = sure_.load (std::memory_order_relaxed);
    if (r.hz <= 0) return { 0, 0, 0, 0 };
    const double midi = 69 + 12 * std::log2 (static_cast<double> (r.hz) / 440);
    r.note = static_cast<int> (std::lround (midi));
    r.cents = static_cast<float> (100 * (midi - r.note));
    return r;
}

} // namespace poljin
