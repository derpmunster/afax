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
    step_ = Step::Rest;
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
        if (++hop_ >= each_)
        {
            hop_ = 0;
            then_ = at_;
            age_ = since_;
            step_ = Step::Power; // the one before is long done
        }
        step();
    }
}

void Tuner::step() noexcept
{
    switch (step_)
    {
        case Step::Rest: return;
        case Step::Power: power(); return;
        case Step::Copy: copy(); return;
        case Step::Alike: alike(); return;
        case Step::Look: turn(); return;
        case Step::Period: break;
    }
    const double about = period (likely_);
    if (about <= 0) { tellNothing(); return; }
    missed_ = 0;
    hears_ = rate_ / about;
    if (last_ > 0 && std::abs (std::log2 (hears_ / last_)) > 0.04) young(); // another note
    // Three moments, as far apart as the note is old. The near two say which way the far two have turned.
    const int have = std::min (age_, static_cast<int> (0.36 * rate_));
    window_ = static_cast<int> (0.58 * have);
    far_ = have - window_;
    near_ = far_ / 5;
    if (window_ * hears_ / rate_ < 3.2 || near_ < 2) { tell (hears_); return; } // too young: what is known has to do
    looks_ = 0;
    newest_.fill ({});
    look (hears_, 0);
}

void Tuner::power() noexcept
{
    double power = 0;
    for (int i = 0; i < each_; ++i) power += static_cast<double> (at (i)) * static_cast<double> (at (i));
    power /= each_;
    if (power > 8 * before_) young(); // struck again
    before_ = power;
    if (power > kLoud) step_ = Step::Copy; else tellNothing();
}

void Tuner::tellNothing() noexcept
{
    step_ = Step::Rest;
    // The last note stays for a moment, and then there is none.
    if (++missed_ > 6) { hz_.store (0, std::memory_order_relaxed); last_ = 0; since_ = hop_; }
    sure_.store (0, std::memory_order_relaxed);
}

void Tuner::tell (double hz) noexcept
{
    step_ = Step::Rest;
    // Hiss makes the answer tremble by a fraction of a cent. A peg that is turned moves it by more.
    last_ = last_ > 0 && std::abs (std::log2 (hz / last_)) < 1.0 / 400 ? last_ + 0.4 * (hz - last_) : hz;
    hz_.store (static_cast<float> (last_), std::memory_order_relaxed);
    sure_.store (likely_, std::memory_order_relaxed);
}

/** McLeod's normalised square difference. */
void Tuner::copy() noexcept
{
    float* x = flat_.data();
    const int size = static_cast<int> (flat_.size());
    for (int i = 0; i < size; ++i) x[i] = at (i);
    own_ = 0;
    for (int i = 0; i < kWindow; ++i) own_ += static_cast<double> (x[i]) * static_cast<double> (x[i]);
    other_ = own_;
    lag_ = 0;
    step_ = Step::Alike;
}

void Tuner::alike() noexcept
{
    const float* x = flat_.data();
    const int size = static_cast<int> (flat_.size()), count = static_cast<int> (like_.size());
    for (int k = 0; k < 3 && lag_ < count; ++k, ++lag_)
    {
        like_[static_cast<std::size_t> (lag_)] = static_cast<float> (2 * static_cast<double> (pitch::dot (x, x + lag_, kWindow)) / (own_ + other_ + 1e-12));
        if (lag_ + kWindow < size) other_ += static_cast<double> (x[lag_ + kWindow]) * static_cast<double> (x[lag_ + kWindow]);
        other_ -= static_cast<double> (x[lag_]) * static_cast<double> (x[lag_]);
    }
    if (lag_ == count) step_ = Step::Period;
}

double Tuner::period (float& sure) const noexcept
{
    const auto c = [this] (int k) { return like_[static_cast<std::size_t> (k)]; };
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

void Tuner::look (double tone, int behind) noexcept
{
    const double by = 2 * kPi * tone / rate_, w = 2 * kPi / window_;
    look_ = { tone, behind, 0, std::cos (by * behind), std::sin (by * behind), std::cos (w), std::sin (w), {} };
    step_ = Step::Look;
}

void Tuner::turn() noexcept
{
    const double by = 2 * kPi * look_.tone / rate_, w = 2 * kPi / window_, cs = std::cos (by), sn = std::sin (by), ws = std::cos (w), wn = std::sin (w);
    auto q = look_;
    for (const int end = std::min (window_, q.i + 96); q.i < end; ++q.i)
    {
        const double x = static_cast<double> (at (q.behind + q.i)) * (1 - q.u);
        q.sum.re += x * q.a;
        q.sum.im += x * q.b;
        const double na = q.a * cs - q.b * sn, nu = q.u * ws - q.v * wn;
        q.b = q.a * sn + q.b * cs;
        q.a = na;
        q.v = q.u * wn + q.v * ws;
        q.u = nu;
    }
    look_ = q;
    if (q.i == window_) looked();
}

/** The first three looks are at the newest moment, for the partial to go by. Then come the two older ones. */
void Tuner::looked() noexcept
{
    const auto turned = [] (const Pointer& now, const Pointer& then) { return std::atan2 (now.im * then.re - now.re * then.im, now.re * then.re + now.im * then.im); };
    if (looks_ < 3)
    {
        newest_[static_cast<std::size_t> (looks_)] = look_.sum;
        ++looks_;
        if (looks_ < 3 && hears_ * (looks_ + 1) <= 2900) { look (hears_ * (looks_ + 1), 0); return; }
        looks_ = 3;
        const double most = std::max ({ newest_[0].size(), newest_[1].size(), newest_[2].size() });
        partial_ = 0;
        while (partial_ < 2 && newest_[partial_].size() < 0.0025 * most) ++partial_; // 26 dB under the strongest: too weak to go by
        look (hears_ * static_cast<double> (partial_ + 1), near_);
        return;
    }
    // The pointer's angle falls with time where the tone is higher than thought: x turned by exp (+i w behind) keeps the phase of the newest.
    if (looks_ == 3)
    {
        ++looks_;
        turnedNear_ = turned (newest_[partial_], look_.sum) / near_;
        look (look_.tone, far_);
        return;
    }
    const double tone = look_.tone;
    double b = turned (newest_[partial_], look_.sum);
    b += 2 * kPi * std::round ((turnedNear_ * far_ - b) / (2 * kPi));
    const double off = b / far_ * rate_ / (2 * kPi);
    tell (std::abs (off) < 0.03 * tone ? (tone + off) / static_cast<double> (partial_ + 1) : hears_);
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
