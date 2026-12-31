// Copied from github.com/derpmunster/takatalvi, core/src/pedals/SpaceKit.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "../tone/Filters.h"
#include <tkt/Pedals.h>
#include <cstdint>
#include <limits>

/** Building blocks shared by the pedals that move the sound about: in time, in colour and in space. */
namespace tkt::space {
using namespace tone;

/** A knob on its way to where it was turned, over about 20 ms and without a corner at either end: the corner
    of a simple slide can be heard as a tick when a knob jumps and a filter follows. */
class Glide
{
public:
    void prepare (double rate) noexcept { k_ = perSample (0.005, rate); }
    void aim (double x) noexcept { target_ = x; }
    void snap() noexcept { now_ = first_ = target_; }
    double next() noexcept
    {
        if (now_ == target_) return now_;
        first_ += (target_ - first_) * k_;
        now_ += (first_ - now_) * k_;
        if (std::abs (target_ - now_) < 1.0e-5 && std::abs (target_ - first_) < 1.0e-5) snap();
        return now_;
    }
    double now() const noexcept { return now_; }

private:
    double now_ = 0, first_ = 0, target_ = 0, k_ = 1;
};

/** One pedal's knobs and its switch. They start at the defaults in the pedal table. */
class Knobs
{
public:
    explicit Knobs (PedalType type) noexcept : count_ (pedalInfo (type).numKnobs), modes_ (pedalInfo (type).numModes)
    {
        for (std::size_t k = 0; k < target_.size(); ++k) target_[k] = pedalInfo (type).knobs[k].def;
    }
    void prepare (double rate) noexcept { for (auto& s : slide_) s.prepare (rate); snap(); }
    void snap() noexcept { for (std::size_t k = 0; k < target_.size(); ++k) { slide_[k].aim (target_[k]); slide_[k].snap(); } }
    void set (int index, float normalised) noexcept
    {
        double mode = 0;
        if (index >= 0 && index < count_)
        {
            const auto k = static_cast<std::size_t> (index);
            if (readParam (normalised, target_[k])) slide_[k].aim (target_[k]);
        }
        else if (index == count_ && modes_ > 1 && readParam (normalised, mode))
            mode_ = static_cast<int> (std::lround (mode * (modes_ - 1)));
    }
    void next() noexcept { for (int k = 0; k < count_; ++k) slide_[static_cast<std::size_t> (k)].next(); }
    /** Where a knob is on its way. */
    double operator[] (int k) const noexcept { return slide_[static_cast<std::size_t> (k)].now(); }
    /** Where it was turned to. */
    double target (int k) const noexcept { return target_[static_cast<std::size_t> (k)]; }
    int mode() const noexcept { return mode_; }

private:
    int count_, modes_, mode_ = 0;
    std::array<double, kMaxKnobs> target_ {};
    std::array<Glide, kMaxKnobs> slide_;
};

/** The song's position at every sample. It follows the host while that plays and runs on by itself at the
    last tempo while it does not. It counts samples from the last place it was told, so the size of the
    blocks does not matter. */
class SongClock
{
public:
    void prepare (double rate) noexcept { minutes_ = 1.0 / (60.0 * rate); bpm_ = 120; step_ = bpm_ * minutes_; reset(); }
    void reset() noexcept { anchor_ = 0; count_ = 0; told_ = std::numeric_limits<double>::quiet_NaN(); }
    /** At the start of a block that is not empty. */
    void begin (const Context& c) noexcept
    {
        const double bpm = std::isfinite (c.bpm) && c.bpm > 0 ? std::clamp (c.bpm, 10.0, 1000.0) : bpm_;
        if (bpm != bpm_)
        {
            anchor_ = now();
            count_ = 0;
            bpm_ = bpm;
            step_ = bpm * minutes_;
        }
        // A host that says it plays while its position stands still is not believed.
        const bool believable = c.playing && std::isfinite (c.beat) && std::abs (c.beat) < 1.0e7 && c.beat != told_;
        told_ = c.playing ? c.beat : std::numeric_limits<double>::quiet_NaN();
        if (! believable || std::abs (c.beat - now()) < 1.0e-6) return; // a fiftieth of a sample is only rounding
        anchor_ = c.beat;
        count_ = 0;
    }
    void next() noexcept { ++count_; }
    double now() const noexcept { return anchor_ + static_cast<double> (count_) * step_; }
    double bpm() const noexcept { return bpm_; }
    /** Beats in one sample. */
    double step() const noexcept { return step_; }

private:
    double minutes_ = 0, bpm_ = 120, step_ = 0, anchor_ = 0, told_ = 0;
    std::int64_t count_ = 0;
};

/** How hard the strings are being played, 0 to 1, against the hardest of the last seconds, so that it needs
    no setting for a quiet guitar. Holds for half a swing of the lowest string, or its waves would show. */
class Touch
{
public:
    void prepare (double rate, double upSeconds, double downSeconds) noexcept
    {
        rate_ = rate;
        hold_ = static_cast<int> (0.016 * rate);
        forget_ = fromDb (-3.0 / rate);
        up_ = perSample (upSeconds, rate);
        release (downSeconds);
        reset();
    }
    void reset() noexcept { peak_ = most_ = now_ = 0; held_ = 0; }
    void release (double seconds) noexcept { fall_ = std::exp (-1.0 / (seconds * rate_)); down_ = perSample (0.3 * seconds, rate_); }
    double operator() (float clean) noexcept
    {
        const double a = std::abs (tame (clean));
        if (a >= peak_) { peak_ = a; held_ = hold_; }
        else if (held_ > 0) --held_;
        else peak_ *= fall_;
        most_ = std::max (peak_, most_ * forget_);
        const double to = peak_ / std::max (most_, 0.005); // under -46 dBFS nobody is playing
        now_ += (to - now_) * (to > now_ ? up_ : down_);
        return now_;
    }

private:
    double rate_ = 48000, forget_ = 1, fall_ = 0, up_ = 1, down_ = 1, peak_ = 0, most_ = 0, now_ = 0;
    int hold_ = 1, held_ = 0;
};

/** A value for each side that goes to a new place in a straight line. */
struct Ramp2
{
    D2 now { 0.0 }, to { 0.0 }, step { 0.0 };
    int left = 0;
    void go (D2 target, int samples) noexcept
    {
        to = target;
        left = samples;
        step = samples > 0 ? (to - now) * D2 (1.0 / samples) : D2 (0.0);
        if (samples <= 0) now = to;
    }
    D2 next() noexcept
    {
        if (left > 0) { now = now + step; if (--left == 0) now = to; }
        return now;
    }
};

/** How much each position of the switch is heard: a new one takes over within about 15 ms. */
template <int N>
class Shares
{
public:
    void prepare (double rate) noexcept { step_ = 1 / (0.015 * rate); }
    void snap (int mode) noexcept { for (int m = 0; m < N; ++m) raw_[static_cast<std::size_t> (m)] = m == mode ? 1.0 : 0.0; next (mode); }
    void next (int mode) noexcept
    {
        double all = 0;
        for (int m = 0; m < N; ++m)
        {
            auto& x = raw_[static_cast<std::size_t> (m)];
            x = std::clamp (x + (m == mode ? step_ : -step_), 0.0, 1.0);
            all += share_[static_cast<std::size_t> (m)] = x * x * (3 - 2 * x); // flat ends, so what a mode still holds from its last turn is not heard
        }
        for (auto& s : share_) s /= all;
    }
    double operator[] (int m) const noexcept { return share_[static_cast<std::size_t> (m)]; }

private:
    std::array<double, static_cast<std::size_t> (N)> raw_ {}, share_ {};
    double step_ = 1;
};

/** The last seconds of a stereo sound. */
class Tape
{
public:
    /** Allocates. */
    void prepare (int samples)
    {
        std::size_t size = 16;
        while (size < static_cast<std::size_t> (samples) + 8) size *= 2;
        if (data_.size() != 2 * size) data_.assign (2 * size, 0.0f);
        mask_ = static_cast<std::int64_t> (size) - 1;
        written_ = mask_ + 1; // so that the first clear() reaches all of it
        clear();
    }
    /** Costs only as much as was recorded. */
    void clear() noexcept
    {
        std::fill_n (data_.begin(), static_cast<std::ptrdiff_t> (2 * std::min (written_, mask_ + 1)), 0.0f);
        written_ = 0;
    }
    void push (D2 x) noexcept
    {
        const auto i = static_cast<std::size_t> (2 * (written_ & mask_));
        data_[i] = static_cast<float> (x.left());
        data_[i + 1] = static_cast<float> (x.right());
        ++written_;
    }
    std::int64_t written() const noexcept { return written_; }
    /** Sample number `i` since clear(). */
    D2 at (std::int64_t i) const noexcept
    {
        const auto k = static_cast<std::size_t> (2 * (i & mask_));
        return D2 (data_[k], data_[k + 1]);
    }
    /** What came `delay` samples before the newest, for each side its own. At least 1. */
    D2 before (double left, double right) const noexcept { return D2 (side (0, left), side (1, right)); }

private:
    double side (std::size_t which, double delay) const noexcept
    {
        const auto whole = static_cast<std::int64_t> (delay);
        const double t = delay - static_cast<double> (whole);
        const auto at = [&] (std::int64_t back) { return static_cast<double> (data_[static_cast<std::size_t> (2 * ((written_ - 1 - back) & mask_)) + which]); };
        const double a = at (whole - 1), b = at (whole), c = at (whole + 1), d = at (whole + 2);
        // The cubic through the two samples around it, with the slopes of their neighbours
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }
    std::vector<float> data_;
    std::int64_t mask_ = 0, written_ = 0;
};

/** For echoes and rooms: up to the middle the blend only adds to the untouched sound, after it the
    untouched sound goes. */
inline double addedDry (double blend) noexcept { return std::min (1.0, 2 - 2 * blend); }
inline double addedWet (double blend) noexcept { const double x = std::min (1.0, 2 * blend); return x * root (D2 (x)).left(); }

/** Steps that a song divides into, in quarter notes, from slow to fast. */
template <std::size_t N>
double division (const std::array<double, N>& steps, double knob) noexcept
{
    return steps[static_cast<std::size_t> (std::lround (std::clamp (knob, 0.0, 1.0) * static_cast<double> (N - 1)))];
}

/** 0 to 1 with flat ends. */
inline double eased (double x) noexcept { return x * x * (3 - 2 * x); }

} // namespace tkt::space
