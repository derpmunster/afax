// Reading heads on a tape that jump by whole waves are Takatalvi's idea (pedals/Railo.cpp), and so is the hand that stops the
// string. Looking for the place that is most alike instead of for a period, which also works for chords, is as in ÄfÄX's src/dsp/Splicer.h.
#pragma once
#include "tone/Filters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace poljin::pitch {
using namespace tkt::tone;

/** Compilers may not reorder a sum of floats, so it is written as eight of them. */
inline float dot (const float* a, const float* b, int n) noexcept
{
    std::array<float, 8> s {};
    int i = 0;
    for (; i + 8 <= n; i += 8)
        for (std::size_t k = 0; k < 8; ++k) s[k] += a[i + static_cast<int> (k)] * b[i + static_cast<int> (k)];
    for (; i < n; ++i) s[0] += a[i] * b[i];
    return ((s[0] + s[4]) + (s[1] + s[5])) + ((s[2] + s[6]) + (s[3] + s[7]));
}

/** What is over 9 kHz would fold back when it is read at double speed. Goes in front of a tape. */
class Top
{
public:
    void prepare (double rate) noexcept
    {
        for (std::size_t k = 0; k < 3; ++k) f_[k].c = lowPass (9000, 0.5 / std::cos (kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate);
        clear();
    }
    void clear() noexcept { for (auto& f : f_) f.clear(); }
    double operator() (double x) noexcept { return f_[2] (f_[1] (f_[0] (D2 (x)))).left(); }
private:
    std::array<Biquad, 3> f_;
};

/** The last 0.17 s of sound, or more, to be read from anywhere between the samples. */
class Tape
{
public:
    static constexpr int kTaps = 12, kPhases = 256;
    static constexpr double kLeast = kTaps / 2; ///< nearer to the newest sample it can't be read

    void prepare (double rate)
    {
        rate_ = rate;
        const auto power = [] (double least) { std::size_t size = 1; while (static_cast<double> (size) < least) size *= 2; return size; };
        size_ = power (0.17 * rate);
        line_.assign (size_ + kSpare, 0.0f);
        every_ = std::max (1, static_cast<int> (std::lround (rate / 6000)));
        keySize_ = power (0.17 * rate / every_);
        key_.assign (keySize_ + kSpare, 0.0f);
        level_.assign (keySize_, 0.0f);
        slot_ = std::max (1, static_cast<int> (0.0045 * rate / every_));
        cut_.c = highPass (25, 0.7, rate);
        low_.c = lowPass (1300, 0.7, rate);
        sinc_.assign (static_cast<std::size_t> ((kPhases + 1) * kTaps), 0.0f);
        for (int p = 0; p <= kPhases; ++p)
        {
            double sum = 0;
            std::array<double, kTaps> w {};
            for (int t = 0; t < kTaps; ++t)
            {
                const double x = t - (kTaps / 2 - 1) - static_cast<double> (p) / kPhases, u = x / (kTaps / 2);
                const double window = std::abs (u) >= 1 ? 0 : 0.42 + 0.5 * std::cos (kPi * u) + 0.08 * std::cos (2 * kPi * u);
                sum += w[static_cast<std::size_t> (t)] = window * (std::abs (x) < 1e-9 ? 1 : std::sin (kPi * x) / (kPi * x));
            }
            for (int t = 0; t < kTaps; ++t) sinc_[static_cast<std::size_t> (p * kTaps + t)] = static_cast<float> (w[static_cast<std::size_t> (t)] / sum);
        }
        reset();
    }
    void reset() noexcept
    {
        for (auto* v : { &line_, &key_, &level_ }) std::fill (v->begin(), v->end(), 0.0f);
        rest();
        last_.fill (0);
        at_ = keyAt_ = 0;
        tick_ = count_ = 0;
        most_ = 0;
    }
    /** While nothing is written, what is on the tape stays: it must have faded away before. */
    void rest() noexcept { cut_.clear(); low_.clear(); }
    void write (double x) noexcept
    {
        const auto v = static_cast<float> (x);
        at_ = (at_ + 1) & (size_ - 1);
        line_[at_] = v;
        if (at_ < kSpare) line_[at_ + size_] = v;
        const auto k = static_cast<float> (low_ (cut_ (D2 (x))).left());
        most_ = std::max (most_, std::abs (v));
        if (++tick_ < every_) return;
        tick_ = 0;
        keyAt_ = (keyAt_ + 1) & (keySize_ - 1);
        key_[keyAt_] = k;
        if (keyAt_ < kSpare) key_[keyAt_ + keySize_] = k;
        // The highest of the last 18 to 22 ms, which is more than half a swing of the lowest string.
        if (++count_ >= 5 * slot_) count_ = 0;
        auto& now = last_[static_cast<std::size_t> (count_ / slot_)];
        now = count_ % slot_ == 0 ? most_ : std::max (now, most_);
        most_ = 0;
        level_[keyAt_] = *std::max_element (last_.begin(), last_.end());
    }
    double read (double behind) const noexcept
    {
        const double whole = std::floor (behind), part = (1 - (behind - whole)) * kPhases; // from the older sample on
        const int phase = std::min (kPhases - 1, static_cast<int> (part));
        const auto u = static_cast<float> (part - phase);
        const float* x = &line_[(at_ - static_cast<std::size_t> (whole) - kTaps / 2) & (size_ - 1)]; // the oldest of twelve
        const float* a = &sinc_[static_cast<std::size_t> (phase * kTaps)];
        std::array<float, 4> s {};
        for (std::size_t t = 0; t < kTaps; t += 4)
            for (std::size_t k = 0; k < 4; ++k) s[k] += x[t + k] * (a[t + k] + u * (a[t + k + kTaps] - a[t + k]));
        return static_cast<double> ((s[0] + s[1]) + (s[2] + s[3]));
    }
    /** What is read may be older than the hand that has stopped the string since. A fall of 6 dB is still a note. */
    double ringing (double behind) const noexcept
    {
        const auto then = static_cast<double> (level_[(keyAt_ - static_cast<std::size_t> (behind / every_)) & (keySize_ - 1)]);
        const double ratio = 2 * static_cast<double> (level_[keyAt_]) / (then + 1.0e-9);
        return std::min (1.0, ratio * ratio);
    }

    struct Like { double by = 0, likeness = 0; };
    /** Where the sound was most like what it is `behind` samples ago: `least` to `most` samples further back, or nearer for `sign` -1. */
    Like alike (double behind, int sign, double least, double most) const noexcept
    {
        const int from = std::max (2, static_cast<int> (least / every_)), to = std::min (static_cast<int> (most / every_), 511);
        if (to < from) return {};
        const int here = static_cast<int> (std::lround (behind / every_)), window = static_cast<int> (0.014 * rate_ / every_);
        const auto keyAt = [&] (int back) { return &key_[(keyAt_ - static_cast<std::size_t> (back + window)) & (keySize_ - 1)]; };
        const auto lineAt = [&] (int back, int length) { return &line_[(at_ - static_cast<std::size_t> (back + length)) & (size_ - 1)]; };
        const float* own = keyAt (here);
        const float power = dot (own, own, window) + 1e-12f;
        float best = -2;
        int found = from;
        for (int lag = from; lag <= to; ++lag)
        {
            const float* other = keyAt (here + sign * lag);
            // Of places that are equally good the one far away, or the jumps get many.
            const float like = dot (own, other, window) / std::sqrt (power * (dot (other, other, window) + 1e-12f)) + 0.03f * static_cast<float> (lag) / static_cast<float> (to);
            if (like > best) { best = like; found = lag; }
        }
        // Once more with every sample
        const int fine = std::min (kSpare, static_cast<int> (0.010 * rate_)) & ~7, base = static_cast<int> (std::lround (behind)), reach = every_ + 1;
        const float* a = lineAt (base, fine);
        const float whole = dot (a, a, fine) + 1e-12f;
        std::array<float, 2 * 34 + 3> c {};
        const auto at = [&] (int k) -> float& { return c[static_cast<std::size_t> (k + reach + 1)]; };
        int top = 0;
        for (int k = -reach - 1; k <= reach + 1; ++k)
        {
            const float* b = lineAt (base + sign * (found * every_ + k), fine);
            at (k) = dot (a, b, fine) / std::sqrt (whole * (dot (b, b, fine) + 1e-12f));
            if (std::abs (k) <= reach && at (k) > at (top)) top = k;
        }
        const double left = static_cast<double> (at (top - 1)), mid = static_cast<double> (at (top)), right = static_cast<double> (at (top + 1)), bend = left - 2 * mid + right;
        return { found * every_ + top + (bend < -1e-9 ? std::clamp (0.5 * (left - right) / bend, -0.5, 0.5) : 0.0), mid };
    }

private:
    static constexpr int kSpare = 2048; ///< the first samples stand once more after the last, so that a stretch lies in one piece

    std::vector<float> line_, key_, level_, sinc_;
    Biquad cut_, low_;
    std::array<float, 5> last_ {};
    std::size_t size_ = 1, keySize_ = 1, at_ = 0, keyAt_ = 0;
    double rate_ = 48000;
    float most_ = 0;
    int every_ = 8, slot_ = 27, tick_ = 0, count_ = 0;
};

/** One voice at another pitch. When its head comes too near to the newest sound, or falls too far behind, it jumps to where the
    sound was most alike and fades over, so the jump goes from one wave into a like one, or from one chord into the same one.
    A stroke doesn't wait for such a fade to end: the new head fades in over both of the others, which go on as they were. */
class Voice
{
public:
    void prepare (double rate) noexcept { rate_ = rate; stopping_ = perSample (0.002, rate); reset (1); }
    void reset (double ratio) noexcept { now_ = under_ = {}; both_ = false; now_.behind = now_.old = start (ratio); still_ = 1; age_ = 1e9; }
    /** A string was struck. From here the voice reaches the stroke within 8 ms. */
    void strike (double ratio) noexcept
    {
        both_ = now_.fade < 1;
        under_ = now_; // strokes are at least 45 ms apart, so a stroke's own fade is over by the next
        jump (start (ratio), kShort, 0.5);
        age_ = 0;
    }
    int jumps() const noexcept { return jumps_; }

    double read (const Tape& tape, double ratio) noexcept
    {
        const double drift = 1 - ratio;
        now_.behind = std::max (Tape::kLeast, now_.behind + drift);
        now_.old = follow (now_.old, drift);
        under_.behind = follow (under_.behind, drift);
        under_.old = follow (under_.old, drift);
        age_ += 1;
        if (now_.fade >= 1) both_ = false;
        if (now_.fade >= 1 && drift != 0) look (tape, ratio);
        double y = tape.read (now_.behind);
        if (now_.fade < 1) y = now_.mix (y, both_ ? under_.mix (tape.read (under_.behind), tape.read (under_.old)) : tape.read (now_.old));
        still_ += (tape.ringing (now_.behind) - still_) * stopping_;
        return y * still_;
    }

private:
    static constexpr double kFade = 0.012, kShort = 0.003, kFar = 0.042, kReach = 0.038, kNear = 0.005; // seconds

    /** One head on its way to take over from another. */
    struct Change
    {
        double behind = 0, old = 0, fade = 1, step = 0, like = 1;
        double mix (double y, double before) noexcept
        {
            fade = std::min (1.0, fade + step);
            const double in = fade * fade * (3 - 2 * fade), out = 1 - in;
            return (y * in + before * out) / std::sqrt (in * in + out * out + 2 * like * in * out);
        }
    };

    double follow (double behind, double drift) const noexcept { return std::clamp (behind + drift, Tape::kLeast, 0.12 * rate_); }
    double start (double ratio) const noexcept { return Tape::kLeast + (0.0012 + 0.011 * std::clamp (ratio - 1, 0.0, 1.0)) * rate_; }
    void jump (double to, double seconds, double like) noexcept
    {
        now_ = { to, now_.behind, 0, 1 / (seconds * rate_), std::clamp (like, 0.0, 1.0) };
        ++jumps_;
    }
    void look (const Tape& tape, double ratio) noexcept
    {
        const bool young = age_ < 0.045 * rate_;
        if (ratio > 1)
        {
            // The head that is left must not reach the newest sound before it is silent: it would stop there, and that is a corner.
            const double left = (now_.behind - Tape::kLeast - 2) / ((ratio - 1) * rate_);
            if (left > (young && age_ < 0.020 * rate_ ? kShort : kFade)) return;
            const double fade = std::clamp (left, 0.5 * kShort, kFade);
            // Not back to before the stroke, unless there is nothing yet to go back to
            const double most = young ? std::clamp (age_ - now_.behind - 0.001 * rate_, kNear * rate_, kReach * rate_) : kReach * rate_;
            const auto to = tape.alike (now_.behind, 1, std::min (kNear * rate_, 0.8 * most), most);
            jump (now_.behind + to.by, fade, to.likeness);
        }
        else
        {
            const double far = young ? 0.024 : kFar;
            if (now_.behind < far * rate_) return;
            const auto to = tape.alike (now_.behind, -1, kNear * rate_, now_.behind - start (1));
            jump (std::max (start (1), now_.behind - to.by), kFade, to.likeness);
        }
    }

    Change now_, under_; ///< what is heard, and what it was fading in when a string was struck
    double rate_ = 48000, still_ = 1, stopping_ = 1, age_ = 0;
    int jumps_ = 0;
    bool both_ = false; ///< a stroke came into a fade
};

} // namespace poljin::pitch
