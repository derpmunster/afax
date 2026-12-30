// Copied from github.com/derpmunster/takatalvi, core/src/pedals/DriveTools.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "../tone/Filters.h"
#include <tkt/Pedals.h>

/** What Routa, Paine, Isku, Pakkanen, Ahjo, Halla and Railo share. */
namespace tkt::drive {
using namespace tone;

/** Halves and doubles the rate without latency. The filter is an elliptic half-band one, made of two
    chains of allpasses (Valenzuela and Constantinides, 1983). All of its zeros lie on the unit circle,
    so it is minimum phase: a few samples of phase shift near the top and no ringing ahead of a stroke. */
template <int Sections>
class DriveTwice
{
public:
    /** `gap` is the width between what is kept and what is stopped, as a share of the higher rate. */
    void prepare (double gap) noexcept
    {
        const double t = std::tan (kPi * (1 - 2 * gap) / 4), k = t * t, r = std::sqrt (std::sqrt (1 - k * k));
        const double e = 0.5 * (1 - r) / (1 + r), q = e * (1 + 2 * std::pow (e, 4) + 15 * std::pow (e, 8) + 150 * std::pow (e, 12));
        for (int i = 0; i < Sections; ++i)
        {
            const double turn = (i + 1) * kPi / (2 * Sections + 1);
            double top = 0, under = 0.5;
            for (int j = 0; j < 6; ++j)
            {
                const double sign = j % 2 ? -1 : 1;
                top += sign * std::pow (q, j * (j + 1)) * std::sin ((2 * j + 1) * turn);
                under -= sign * std::pow (q, (j + 1) * (j + 1)) * std::cos (2 * (j + 1) * turn);
            }
            const double w = std::sqrt (std::sqrt (q)) * top / under, ww = w * w;
            const double x = std::sqrt ((1 - ww * k) * (1 - ww / k)) / (1 + ww);
            a_[static_cast<std::size_t> (i)] = (1 - x) / (1 + x);
        }
        clear();
    }
    void clear() noexcept { up_.fill (D2 (0.0)); down_.fill (D2 (0.0)); }
    void up (D2 x, D2& first, D2& second) noexcept { first = second = x; both (up_, first, second); }
    D2 down (D2 first, D2 second) noexcept { both (down_, second, first); return (first + second) * D2 (0.5); }

private:
    using Memory = std::array<D2, static_cast<std::size_t> (Sections + 2)>;
    /** Each allpass remembers its last input, which is the last output of the one before it on its side. */
    void both (Memory& m, D2& even, D2& odd) noexcept
    {
        for (std::size_t i = 0; i < static_cast<std::size_t> (Sections); ++i)
        {
            D2& side = i % 2 ? odd : even;
            const D2 y = m[i] + D2 (a_[i]) * (side - m[i + 2]);
            m[i] = side;
            side = y;
        }
        m[Sections % 2 ? Sections + 1 : Sections] = even;
        m[Sections % 2 ? Sections : Sections + 1] = odd;
    }
    std::array<double, static_cast<std::size_t> (Sections)> a_ {};
    Memory up_ {}, down_ {};
};

/** Runs a function at 176.4 kHz or more, like tone::Fine, but without latency. */
class DriveFine
{
public:
    void prepare (double rate) noexcept
    {
        times_ = rate < 70000 ? 4 : rate < 140000 ? 2 : 1;
        rate_ = rate * times_;
        outer_.prepare (0.045); // keeps up to 20 kHz at 44.1
        inner_.prepare (0.24);
        clear();
    }
    void clear() noexcept { outer_.clear(); inner_.clear(); }
    double rate() const noexcept { return rate_; }
    int times() const noexcept { return times_; }
    template <typename Step>
    D2 operator() (D2 x, Step&& step) noexcept
    {
        if (times_ == 1) return step (x);
        if (times_ == 2) return through (x, step);
        D2 p, q;
        outer_.up (x, p, q);
        p = through (p, step);
        q = through (q, step);
        return outer_.down (p, q);
    }

private:
    template <typename Step>
    D2 through (D2 x, Step& step) noexcept
    {
        D2 p, q;
        inner_.up (x, p, q);
        p = step (p);
        q = step (q);
        return inner_.down (p, q);
    }
    DriveTwice<8> outer_;
    DriveTwice<3> inner_;
    double rate_ = 192000;
    int times_ = 4;
};

/** A value that sets off softly and arrives softly, in about 30 ms. A straight or exponential slide has a corner
    where it sets off, and on a low, quiet note that corner can be heard when a knob jumps. */
class DriveGlide
{
public:
    void prepare (double rate) noexcept { k_ = perSample (0.005, rate); }
    void aim (double x) noexcept { target_ = x; }
    void snap() noexcept { now_ = half_ = target_; }
    double next() noexcept
    {
        half_ += (target_ - half_) * k_;
        now_ += (half_ - now_) * k_;
        if (std::abs (target_ - now_) + std::abs (target_ - half_) < 1.0e-6) now_ = half_ = target_;
        return now_;
    }
    double now() const noexcept { return now_; }

private:
    double now_ = 0, half_ = 0, target_ = 0, k_ = 1;
};

/** How loud the playing is, remembered through rests. Clipping has one loudness, whatever goes in. This
    gives it the loudness of what came in, so a pedal can stand before the amp or 10 dB louder after it,
    and strokes still come out evened. */
class DriveLoudness
{
public:
    void prepare (double rate) noexcept
    {
        quick_ = perSample (0.015, rate);
        up_ = perSample (0.030, rate);
        down_ = perSample (1.2, rate);
        reset();
    }
    void reset() noexcept { now_ = 0; memory_ = kStart * kStart; }
    /** Power of the louder parts, whichever channel is louder, and never over 0 dBFS. */
    double operator() (D2 x) noexcept
    {
        const D2 p = x * x;
        now_ += (std::min (1.0, std::max (p.left(), p.right())) - now_) * quick_;
        if (now_ > memory_) memory_ += (now_ - memory_) * up_;
        else if (! resting()) memory_ += (now_ - memory_) * down_;
        return memory_;
    }
    /** 25 dB down is a rest, in which nothing is learned. */
    bool resting() const noexcept { return now_ <= 0.003 * memory_ || now_ < 1.0e-10; }
    double power() const noexcept { return std::max (memory_, 1.0e-10); }
    double level() const noexcept { return std::sqrt (std::max (memory_, 1.0e-10)); }
    static constexpr double kStart = 0.063; ///< -24 dBFS, between a guitar and an amp

private:
    double quick_ = 1, up_ = 1, down_ = 1, now_ = 0, memory_ = 1;
};

/** Finds the gain that makes what comes out as loud as what came in, over the last seconds of playing. */
class DriveMatch
{
public:
    void prepare (double rate) noexcept { learn_ = perSample (2.0, rate); reset(); }
    void reset() noexcept { in_ = out_ = DriveLoudness::kStart * DriveLoudness::kStart; }
    /** `out` is the pedal's sound without this gain. Don't call it in rests, or it learns from noise. */
    void operator() (D2 in, D2 out) noexcept
    {
        in_ += (power (in) - in_) * learn_;
        out_ += (power (out) - out_) * learn_;
    }
    /** Never more than 12 dB either way. */
    double gain() const noexcept { return std::clamp (std::sqrt (std::max (in_, 1.0e-12) / std::max (out_, 1.0e-12)), 0.25, 4.0); }

private:
    static double power (D2 x) noexcept { return x.left() * x.left() + x.right() * x.right(); }
    double learn_ = 1, in_ = 1, out_ = 1;
};

/** Keeps a boost from making new peaks. Loud samples are lifted less the nearer they come to the highest one of
    the last second, on the curve g u / (1 + (g - 1) u): slope g at the bottom, 1 at the top, and a straight line
    without a boost, so a pedal that boosts nothing changes nothing.
    The curve lets go of a peak over 0.6 ms, and the gain glides: a gain that follows every sample squares the
    wave off where it crosses zero, and behind the cabinet that is a digital tick on every hard stroke. Slower than
    this, new strokes come out over the highest peak before the curve has them. */
struct DriveCeiling
{
    void prepare (double rate) noexcept
    {
        fall_ = std::exp (-1.0 / rate);
        letGo_ = std::exp (-1.0 / (0.0006 * rate));
        glide_ = 1 - std::exp (-1.0 / (0.00004 * rate));
    }
    void reset() noexcept { peak_ = top_ = 0; now_ = 1; }
    /** `size`: the louder channel of what comes in, and `shaped` the same after filters with a gain of 1 or less,
        if there are any. Returns the gain to use in the place of `gain`. `room` is how far over the highest
        peak it may go, 1 or more. */
    double operator() (double size, double shaped, double gain, double room) noexcept
    {
        peak_ = std::max (size, peak_ * fall_);
        top_ = std::max (std::max (size, shaped), top_ * letGo_);
        const double wanted = gain <= 1 || peak_ < 1.0e-9 ? gain : gain / (1 + (gain - 1) * top_ / (room * peak_));
        return now_ += (wanted - now_) * glide_;
    }
    double operator() (double size, double gain, double room) noexcept { return (*this) (size, size, gain, room); }

private:
    double fall_ = 1, letGo_ = 0, glide_ = 1, peak_ = 0, top_ = 0, now_ = 1;
};

/** The knobs and the mode of one pedal: checked, smoothed, and at the defaults of the table. */
template <int Knobs, int Modes = 0>
class DrivePedal : public Processor
{
public:
    /** `level`: the knob for how loud it is, at most `span` dB up or down and 0 dB in the middle; -1 for none. */
    explicit DrivePedal (PedalType type, int level = -1, double span = 12) noexcept : levelKnob_ (level), span_ (span)
    {
        for (std::size_t i = 0; i < static_cast<std::size_t> (Knobs); ++i) param_[i] = static_cast<double> (pedalInfo (type).knobs[i].def);
    }
    void setParam (int index, float normalised) noexcept final
    {
        if (index < 0 || index >= kAll) return;
        const auto i = static_cast<std::size_t> (index);
        if (! readParam (normalised, param_[i])) return;
        if (index == Knobs) param_[i] = std::round (param_[i] * (Modes - 1)) / std::max (1, Modes - 1);
        slide_[i].aim (param_[i]);
        if (index == levelKnob_) level_.aim (levelGain());
    }
    int latencySamples() const noexcept final { return 0; }

protected:
    static constexpr int kAll = Knobs + (Modes > 0 ? 1 : 0);
    static constexpr int kMode = Knobs;

    void prepareKnobs (double rate) noexcept { for (auto& s : slide_) s.prepare (rate); level_.prepare (rate); }
    void resetKnobs() noexcept
    {
        for (std::size_t i = 0; i < slide_.size(); ++i) { slide_[i].aim (param_[i]); slide_[i].snap(); }
        level_.aim (levelGain());
        level_.snap();
        used_.fill (-1);
        grid_ = {};
    }
    void slideKnobs() noexcept { for (auto& s : slide_) s.next(); }
    /** The gain of the level knob, for this sample. */
    double level() noexcept { return level_.next(); }
    double knob (int i) const noexcept { return slide_[static_cast<std::size_t> (i)].now(); }
    /** -span to +span. */
    double around (int i, double span) const noexcept { return span * (2 * knob (i) - 1); }
    double target (int i) const noexcept { return param_[static_cast<std::size_t> (i)]; }
    /** Whether any of these knobs has moved since `mark()`. */
    template <typename... I>
    bool turned (I... i) const noexcept { return ((used_[static_cast<std::size_t> (i)] != slide_[static_cast<std::size_t> (i)].now()) || ...); }
    void mark() noexcept { for (std::size_t i = 0; i < used_.size(); ++i) used_[i] = slide_[i].now(); }

    Grid grid_;

private:
    double levelGain() const noexcept { return levelKnob_ < 0 ? 1 : fromDb (span_ * (2 * target (levelKnob_) - 1)); }

    int levelKnob_;
    double span_;
    std::array<double, static_cast<std::size_t> (kAll)> param_ {}, used_ {};
    std::array<DriveGlide, static_cast<std::size_t> (kAll)> slide_ {};
    DriveGlide level_;
};

/** Out of a pedal goes no more than the next one lets in, +24 dBFS. */
inline void give (D2 y, float& l, float& r) noexcept
{
    y = max (min (y, D2 (16.0)), D2 (-16.0));
    l = static_cast<float> (y.left());
    r = static_cast<float> (y.right());
}

/** From one value to another by a share of 0 to 1, on a scale of ratios. */
inline double between (double from, double to, double share) noexcept { return from * std::pow (to / from, share); }

} // namespace tkt::drive
