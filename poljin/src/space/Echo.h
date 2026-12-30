// The motor whose speed is the delay, and the heads that stand at parts of the way, are ideas from ÄfÄX's src/dsp/EchoMachine.h.
// Clock, knobs, duck and blend are Takatalvi's (pedals/SpaceKit.h), and mean here what they mean in its Kaiku.
#pragma once
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"

namespace poljin::echo {
using namespace tkt::space;

/** An echo from something that moves past heads which stand still: tape, a drum, or the charges in a chip that a clock
    pushes on. The delay is how long the motor takes to pull it from the first head to the last. Nothing else sets it: a new time is a
    new speed, which takes a moment to reach, and until what was recorded at the old one has gone past, it plays
    at another pitch. Unsteadiness is the same thing in small. So a delay can neither jump nor click.

    Every time round the echo goes through the Machine again, which says what is lost and holds a loop that sings: the last tenth of
    Repeats gives back more than was lost. A Machine has
      kAt: where its playback heads stand, as parts of the way, the last at 1. kSettle, kPull: seconds of the motor, and at most so
        many octaves in a second. kTilt: seconds that the two sides may part while it wanders,
      prepare (rate), clear(), latency() in samples, uneven (seconds) for Drift 1, tune (tone, octaves of the delay over a second, samples),
      pass (x, again, read, heard): what is recorded of x and of what goes round, read (k) being what head k plays. */
template <typename Machine>
class Echo final : public tkt::Processor, public SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Echo&> (other); return true; }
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
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        touch_.reset();
        tape_.clear();
        machine_ = {};
        machine_.prepare (rate_);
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
            std::array<D2, kHeads> late;
            for (std::size_t k = 0; k < kHeads; ++k) late[k] = late_[k].next();
            const D2 loud = abs (x);
            if (idle_ > longest_ && std::max (loud.left(), loud.right()) < kNothing)
            {
                l[i] = static_cast<float> (x.left() * dry);
                r[i] = static_cast<float> (x.right() * dry);
                continue;
            }
            if (idle_ > longest_) idle_ = 0; // the tape is as good as empty, and starts to run
            D2 heard;
            const D2 kept = machine_.pass (x, again_.next(), [&] (std::size_t k) { return D2 (before<Careful> (0, late[k].left()), before<Careful> (1, late[k].right())); }, heard);
            const std::array<float, 2> both { static_cast<float> (kept.left()), static_cast<float> (kept.right()) };
            tape_.push (both.data());
            peak_ = max (peak_, max (loud, abs (kept)));
            const D2 y = x * D2 (dry) + heard * D2 (wet);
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
        const auto at = [&] (std::int64_t back) { return static_cast<double> (tape_.template at<Careful> (side, back + 1)); };
        const double a = at (whole - 1), b = at (whole), c = at (whole + 1), d = at (whole + 2);
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }

    enum { Time, Repeats, Tone, Drift, Duck, Blend };
    static constexpr std::array<double, 13> kDivisions { 0.125, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 4.0 / 3, 1.5, 2, 3, 4 }; // as in Kaiku
    static constexpr double kLongest = 2.7;     // seconds
    static constexpr std::size_t kHeads = Machine::kAt.size();
    static constexpr double kNothing = 1.0e-7;  // -140 dBFS

    double wayAt (std::int64_t tick) const noexcept { return way_.template at<true> (0, ticks_ - tick + 1); }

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
        ticks_ = 0;
        behind_.fill (0);
        way_.clear();
        const double here = 0;
        way_.push (&here);
        const double delay = std::exp2 (time_) * rate_;
        tune (0);
        for (std::size_t k = 0; k < kHeads; ++k) late_[k].go (sides (Machine::kAt[k] * delay), 0);
    }

    D2 sides (double delay) const noexcept
    {
        // One head reads two tracks, and it never stands quite straight on tape that moves sideways.
        const double tilt = weave_ * rate_;
        return D2 (std::max (1.0, delay - machine_.latency() - 1 - tilt), std::max (1.0, delay - machine_.latency() - 1 + tilt));
    }

    /** The motor's next 16 samples, and how long ago the tape that will then be at the playback head was recorded. */
    void turn() noexcept
    {
        const double to = wantedTime();
        if (time_ != to)
        {
            const double by = std::clamp ((to - time_) * (1 - std::exp (-tick_ / Machine::kSettle)), -Machine::kPull * tick_, Machine::kPull * tick_);
            time_ = std::abs (to - time_) < 1.0e-7 ? to : time_ + by;
        }
        const double uneven = machine_.uneven (tick_) * knobs_[Drift];
        weave_ += (Machine::kTilt * uneven / 0.005 - weave_) * tick_ / 0.3;

        const double here = wayAt (ticks_) + tick_ * std::exp2 (-time_) * (1 + uneven);
        way_.push (&here);
        ++ticks_;
        for (std::size_t k = 0; k < kHeads; ++k)
        {
            auto& behind = behind_[k];
            const double goal = here - Machine::kAt[k];
            double delay;
            if (goal < 0) delay = static_cast<double> (ticks_) - goal / firstSpeed_; // before the start
            else
            {
                while (behind + 1 < ticks_ && wayAt (behind + 1) <= goal) ++behind;
                const double a = wayAt (behind), b = wayAt (behind + 1);
                delay = static_cast<double> (ticks_ - behind) - (goal - a) / (b - a);
            }
            late_[k].go (sides (std::min (delay * Grid::kStep, longest_)), Grid::kStep);
        }
    }

    void tune (int samples) noexcept
    {
        if (samples > 0)
        {
            idle_ = std::max (peak_.left(), peak_.right()) < kNothing ? idle_ + samples : 0;
            peak_ = D2 (0.0);
            if (idle_ > longest_ && idle_ <= longest_ + samples) machine_.clear();
        }
        again_.go (tapeGivesBack (knobs_[Repeats]), samples);
        machine_.tune (knobs_[Tone], time_, samples);
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Kaiku };
    SongClock clock_;
    Touch touch_;
    Machine machine_;
    double rate_ = 48000, longest_ = 1, tick_ = 1, time_ = 0, firstSpeed_ = 1, weave_ = 0;
    Grid grid_;
    Ramp again_, dry_, wet_, duck_;
    std::array<Ramp2, kHeads> late_;
    Memory<float, 2> tape_;
    Memory<double, 1> way_; // how far the motor had pulled at each step of the grid. 1 is from the first head to the last
    std::int64_t ticks_ = 0;
    std::array<std::int64_t, kHeads> behind_ {};
    double idle_ = 0;         // samples since there was anything at all
    D2 peak_;
    bool fresh_ = true;
};

} // namespace poljin::echo
