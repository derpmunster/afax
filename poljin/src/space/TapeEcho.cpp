// The motor whose speed is the delay, and the emphasis around the saturation, are ideas from ÄfÄX's src/dsp/EchoMachine.h.
// Clock, knobs, duck and blend are Takatalvi's (pedals/SpaceKit.h), and mean here what they mean in its Kaiku.
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"
#include <tkt/Rng.h>

namespace poljin {
using namespace tkt::space;

namespace {

/** How far the speed of a worn machine is from even: a slow turn and a quicker one of its wheels, and between them
    a wandering that is stronger the slower it is. 1 is about 0.5 % rms. */
class Unsteady
{
public:
    void reset() noexcept { *this = {}; }
    double next (double seconds) noexcept
    {
        wheel_ = turned (wheel_, 0.73 * seconds);
        roller_ = turned (roller_, 6.3 * seconds);
        toDraw_ += seconds / kDraw;
        while (toDraw_ >= 1)
        {
            toDraw_ -= 1;
            slow_.draw (rng_.bipolar(), 0.6);
            quick_.draw (rng_.bipolar(), 8.0);
        }
        return 0.0032 * std::sin (2 * kPi * wheel_) + 0.0016 * std::sin (2 * kPi * roller_) + 0.0045 * slow_.at (toDraw_) + 0.0014 * quick_.at (toDraw_);
    }

private:
    static constexpr double kDraw = 0.020; // seconds between two random numbers, the same at every sample rate
    static double turned (double phase, double by) noexcept { phase += by; return phase - std::floor (phase); }
    struct Wander
    {
        double was = 0, now = 0;
        void draw (double random, double hz) noexcept
        {
            const double a = 1 - std::exp (-2 * kPi * hz * kDraw);
            was = now;
            now += (random * std::sqrt (3 * (2 - a) / a) - now) * a; // 1 rms
        }
        double at (double part) const noexcept { return was + (now - was) * part; }
    };
    tkt::Rng rng_ { 1974 };
    double wheel_ = 0, roller_ = 0.3, toDraw_ = 0;
    Wander slow_, quick_;
};

/** What the tape keeps of a sound. A recording with bias follows the tape's anhysteretic curve: no dead zone and no
    loop around zero, only a smooth bend to where the tape is full. So there is no hysteresis here, and the bend has
    even no memory. Highs are recorded louder and played back softer, as machines do it against hiss, so they
    fill the tape first: a hard stroke comes back duller than a soft one. */
class Recording
{
public:
    void prepare (double rate) noexcept
    {
        twice_ = rate < 70000;
        up_.c = highShelf (3200, kEmphasis, rate);
        down_.c = highShelf (3200, -kEmphasis, rate);
        clear();
    }
    void clear() noexcept { up_.clear(); down_.clear(); fine_.clear(); bend_.clear(); }
    double latency() const noexcept { return twice_ ? decltype (fine_)::kDelay + 0.25 : 0.5; }
    D2 operator() (D2 x) noexcept
    {
        x = up_ (x) * D2 (kDrive);
        if (twice_)
        {
            D2 a, b;
            fine_.up (x, a, b);
            a = bend_ (a);
            b = bend_ (b);
            x = fine_.down (a, b);
        }
        else x = bend_ (x);
        return down_ (x * D2 (1 / kDrive));
    }

private:
    static constexpr double kDrive = 1.5, kEmphasis = 10;
    Biquad up_, down_;
    Twice<8> fine_;
    Clip bend_;
    bool twice_ = true;
};

/** An echo from a loop of tape. The heads stand still, and the delay is how long the motor takes to pull the tape from
    one to the other. Nothing else sets it: a new time is a new speed, which takes a moment to reach, and
    until the tape that was recorded at the old one has gone past, it plays at another pitch. Unsteadiness is the same
    thing in small. So a delay can neither jump nor click.

    Every time round the echo goes through the record and the playback head again: it loses lows and highs and is
    squeezed. The last tenth of Repeats gives back more than was lost, and the loop sings, held by the tape. */
class TapeEcho final : public tkt::Processor, public SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const TapeEcho&> (other); return true; }
    bool startCopyFrom (const Processor& other) noexcept override
    {
        tape_.copySlowly();
        way_.copySlowly();
        return copyStateFrom (other);
    }
    void finishCopy() noexcept override { tape_.finishCopy(); way_.finishCopy(); }

    void prepare (double sampleRate, int maxBlock) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        clock_.prepare (sampleRate);
        touch_.prepare (sampleRate, 0.006, 0.30);
        longest_ = 1.05 * kLongest * sampleRate;
        tape_.prepare (static_cast<int> (longest_) + 8, maxBlock, sampleRate);
        way_.prepare (static_cast<int> (longest_) / Grid::kStep + 8, maxBlock / Grid::kStep + 1, sampleRate);
        tick_ = Grid::kStep / sampleRate;
        thin_.c = highPass (95, 0.6, sampleRate);
        bump_.c = bell (105, 2.0, 0.7, sampleRate);
        recording_.prepare (sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        touch_.reset();
        tape_.clear();
        clearFilters();
        unsteady_.reset();
        grid_ = {};
        duck_.go (1, 0);
        idle_ = 0;
        peak_ = D2 (0.0);
        weave_ = 0;
        fresh_ = true;
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const tkt::Context& context) noexcept override
    {
        if (n <= 0) return;
        const double before = clock_.bpm();
        clock_.begin (context);
        if (fresh_) start();
        // The motor follows a tempo that moves; one that jumps it has to catch up with.
        else if (knobs_.mode() == 0 && std::abs (clock_.bpm() / before - 1) < 0.06) time_ += std::log2 (before / clock_.bpm());

        way_.goOnCopying (n);
        tape_.goOnCopying (n);
        if (tape_.plain()) play<false> (l, r, n, context.clean);
        else               play<true> (l, r, n, context.clean);
    }
    int latencySamples() const noexcept override { return 0; }

private:
    template <bool Careful>
    void play (float* l, float* r, int n, const float* clean) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            const double played = touch_ (clean[i]);
            if (grid_())
            {
                duck_.go (std::exp2 (-4 * knobs_[Duck] * played), Grid::kStep);
                turn();
                tune (Grid::kStep);
            }
            const D2 x (tame (l[i]), tame (r[i]));
            const double dry = dry_.next(), wet = wet_.next() * duck_.next();
            const D2 late = late_.next();
            const D2 loud = abs (x);
            if (idle_ > longest_ && std::max (loud.left(), loud.right()) < kNothing)
            {
                l[i] = static_cast<float> (x.left() * dry);
                r[i] = static_cast<float> (x.right() * dry);
                continue;
            }
            if (idle_ > longest_) idle_ = 0; // the tape is as good as empty, and starts to run
            const D2 echo = head_ (D2 (before<Careful> (0, late.left()), before<Careful> (1, late.right())));
            const D2 kept = recording_ (thin_ (x + echo * D2 (again_.next())));
            const std::array<float, 2> both { static_cast<float> (kept.left()), static_cast<float> (kept.right()) };
            tape_.push (both.data());
            peak_ = max (peak_, max (loud, abs (kept)));
            const D2 y = x * D2 (dry) + bump_ (echo) * D2 (wet);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

    /** What came `delay` samples before the newest, at least 1: the cubic of Takatalvi's Tape. */
    template <bool Careful>
    double before (int side, double delay) const noexcept
    {
        const auto whole = static_cast<std::int64_t> (delay);
        const double t = delay - static_cast<double> (whole);
        const auto at = [&] (std::int64_t back) { return static_cast<double> (tape_.at<Careful> (side, back + 1)); };
        const double a = at (whole - 1), b = at (whole), c = at (whole + 1), d = at (whole + 2);
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }

    enum { Time, Repeats, Tone, Drift, Duck, Blend };
    static constexpr std::array<double, 13> kDivisions { 0.125, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 4.0 / 3, 1.5, 2, 3, 4 }; // as in Kaiku
    static constexpr double kLongest = 2.7;     // seconds
    static constexpr double kSettle = 0.12;     // seconds of the motor
    static constexpr double kPull = 2.0;        // and at most so many octaves in a second
    static constexpr double kNothing = 1.0e-7;  // -140 dBFS

    double wayAt (std::int64_t tick) const noexcept { return way_.at<true> (0, ticks_ - tick + 1); }
    void clearFilters() noexcept { thin_.clear(); head_.clear(); bump_.clear(); recording_.clear(); }

    /** Where the motor is to go: octaves of the delay over a second. */
    double wantedTime() const noexcept
    {
        if (knobs_.mode() == 1) return std::log2 (0.025 * std::pow (80.0, knobs_.target (Time)));
        double seconds = division (kDivisions, knobs_.target (Time)) / (clock_.step() * rate_);
        while (seconds > 0.98 * kLongest) seconds *= 0.5; // too long for the tape, but still in time
        return std::log2 (std::max (seconds, 0.006));
    }

    /** At full speed at once, as if it had always run. */
    void start() noexcept
    {
        fresh_ = false;
        time_ = wantedTime();
        firstSpeed_ = tick_ * std::exp2 (-time_);
        ticks_ = behind_ = 0;
        way_.clear();
        const double here = 0;
        way_.push (&here);
        const double delay = std::exp2 (time_) * rate_;
        late_.go (heads (delay), 0);
        tune (0);
    }

    D2 heads (double delay) const noexcept
    {
        // One head reads two tracks, and it never stands quite straight on tape that moves sideways.
        const double tilt = weave_ * rate_;
        return D2 (std::max (1.0, delay - recording_.latency() - 1 - tilt), std::max (1.0, delay - recording_.latency() - 1 + tilt));
    }

    /** The motor's next 16 samples, and how long ago the tape that will then be at the playback head was recorded. */
    void turn() noexcept
    {
        const double to = wantedTime();
        if (time_ != to)
        {
            const double by = std::clamp ((to - time_) * (1 - std::exp (-tick_ / kSettle)), -kPull * tick_, kPull * tick_);
            time_ = std::abs (to - time_) < 1.0e-7 ? to : time_ + by;
        }
        const double uneven = unsteady_.next (tick_) * knobs_[Drift];
        weave_ += (12.0e-6 * uneven / 0.005 - weave_) * tick_ / 0.3;

        const double here = wayAt (ticks_) + tick_ * std::exp2 (-time_) * (1 + uneven);
        way_.push (&here);
        ++ticks_;
        const double goal = here - 1;
        double delay;
        if (goal < 0) delay = static_cast<double> (ticks_) - goal / firstSpeed_; // before the start
        else
        {
            while (behind_ + 1 < ticks_ && wayAt (behind_ + 1) <= goal) ++behind_;
            const double a = wayAt (behind_), b = wayAt (behind_ + 1);
            delay = static_cast<double> (ticks_ - behind_) - (goal - a) / (b - a);
        }
        late_.go (heads (std::min (delay * Grid::kStep, longest_)), Grid::kStep);
    }

    void tune (int samples) noexcept
    {
        if (samples > 0)
        {
            idle_ = std::max (peak_.left(), peak_.right()) < kNothing ? idle_ + samples : 0;
            peak_ = D2 (0.0);
            if (idle_ > longest_ && idle_ <= longest_ + samples) clearFilters();
        }
        again_.go (tapeGivesBack (knobs_[Repeats]), samples);
        // The slower the tape, the shorter its waves against the gap of the head. 400 ms is where Tone means the same as in Clean.
        const double hz = 1000 * std::exp2 (3.7 * knobs_[Tone] - 0.2 * std::clamp (time_ + 1.32, -2.0, 2.0));
        if (samples == 0 || hz != dull_)
        {
            head_.go (matchedLowPass (hz, 0.6, rate_), samples);
            dull_ = hz;
        }
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Kaiku };
    SongClock clock_;
    Touch touch_;
    Unsteady unsteady_;
    Recording recording_;
    double rate_ = 48000, longest_ = 1, tick_ = 1, time_ = 0, firstSpeed_ = 1, weave_ = 0, dull_ = 0;
    Grid grid_;
    Ramp again_, dry_, wet_, duck_;
    Ramp2 late_;
    Biquad thin_, head_, bump_;
    Memory<float, 2> tape_;
    Memory<double, 1> way_; // how far the motor had pulled at each step of the grid. 1 is from head to head
    std::int64_t ticks_ = 0, behind_ = 0;
    double idle_ = 0;         // samples since there was anything at all
    D2 peak_;
    bool fresh_ = true;
};

} // namespace

std::unique_ptr<tkt::Processor> makeTapeEcho() { return std::make_unique<TapeEcho>(); }

} // namespace poljin
