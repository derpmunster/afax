// A copy of Takatalvi's pedals/Kaiku.cpp and of the reading in its Tape (pedals/SpaceKit.h), with Poljin's Memory in place of both buffers.
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"

namespace poljin {
using namespace tkt::space;
using tkt::Context;

namespace {

/** Takatalvi's Kaiku once more, the same to the last bit (tests/SpaceTests.cpp), but its two memories are of the kind that becomes a twin little by
    little. Nothing here is Poljin's idea, and nothing may be changed that can be heard: Kaiku's first places are Takatalvi's own.

    In time, an echo is late by a number of beats and not of seconds: the beats that have passed are written down, and the
    tape is read where they were fewer. A small change of the time bends the pitch, and a large one fades over to the new place. */
class CleanEcho final : public Processor, public poljin::SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const CleanEcho&> (other); return true; }

    bool startCopyFrom (const Processor& other) noexcept override
    {
        tape_.copySlowly();
        beats_.copySlowly();
        return copyStateFrom (other);
    }
    void finishCopy() noexcept override { tape_.finishCopy(); beats_.finishCopy(); }

    void prepare (double sampleRate, int maxBlock) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        clock_.prepare (sampleRate);
        touch_.prepare (sampleRate, 0.006, 0.30);
        longest_ = kLongest * sampleRate;
        tape_.prepare (static_cast<int> (longest_ + 0.003 * sampleRate) + 8, maxBlock, sampleRate);
        remembered_ = 16;
        while (remembered_ < static_cast<std::int64_t> (longest_) / Grid::kStep + 4) remembered_ *= 2;
        beats_.prepare (static_cast<int> (remembered_), maxBlock / Grid::kStep + 1, sampleRate / Grid::kStep);
        fade_ = 1 / (0.030 * sampleRate);
        thin_.c = highPass (110, 0.6, sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        touch_.reset();
        tape_.clear();
        dull_.clear();
        thin_.clear();
        grid_ = {};
        ticks_ = 0;
        turn_ = 0;
        fresh_ = true;
        duck_.go (1, 0);
        startAnew();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        if (n <= 0) return;
        const double before = clock_.bpm();
        clock_.begin (context);
        if (fresh_ || std::abs (clock_.bpm() / before - 1) > 0.06) startAnew(); // another tempo, not one that is moving
        fresh_ = false;
        beats_.goOnCopying (n / Grid::kStep + 1);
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
                ++ticks_;
                beats_.push (&passed_);
                duck_.go (std::exp2 (-4 * knobs_[Duck] * played), Grid::kStep);
                tune (Grid::kStep);
            }
            passed_ += clock_.step();

            const D2 x (tame (l[i]), tame (r[i]));
            const D2 drift = drift_.next();
            const double late = late_.next() - 1; // the tape does not hold this sample yet
            D2 echo = before<Careful> (late + drift.left(), late + drift.right());
            if (fading_ < 1)
            {
                fading_ = std::min (1.0, fading_ + fade_);
                const double turn = 0.5 * kPi * eased (fading_);
                echo = echo * D2 (std::sin (turn)) + before<Careful> (was_ - 1 + drift.left(), was_ - 1 + drift.right()) * D2 (std::cos (turn));
            }

            // What both sides share leans to the left, and every time round the sides change places.
            const double middle = 0.5 * (x.left() + x.right()), side = 0.5 * (x.left() - x.right());
            D2 in = D2 (1.25 * middle + side, 0.66 * middle - side) + D2 (echo.right(), echo.left()) * D2 (again_.next());
            in = thin_ (dull_ (in));
            const D2 kept = in / root (D2 (1) + in * in * D2 (0.25)); // where a wall of echoes would grow without end
            const std::array<float, 2> both { static_cast<float> (kept.left()), static_cast<float> (kept.right()) };
            tape_.push (both.data());

            const D2 y = x * D2 (dry_.next()) + echo * D2 (wet_.next() * duck_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

    template <bool Careful>
    D2 before (double left, double right) const noexcept { return D2 (side<Careful> (0, left), side<Careful> (1, right)); }
    /** Takatalvi's Tape::side(). */
    template <bool Careful>
    double side (int which, double delay) const noexcept
    {
        const auto whole = static_cast<std::int64_t> (delay);
        const double t = delay - static_cast<double> (whole);
        const auto at = [&] (std::int64_t back) { return static_cast<double> (tape_.template at<Careful> (which, back + 1)); };
        const double a = at (whole - 1), b = at (whole), c = at (whole + 1), d = at (whole + 2);
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }

    enum { Time, Repeats, Tone, Drift, Duck, Blend };
    static constexpr std::array<double, 13> kDivisions { 0.125, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1, 4.0 / 3, 1.5, 2, 3, 4 };
    static constexpr double kLongest = 2.7; // seconds

    /** As if the tempo had always been what it is now. */
    void startAnew() noexcept
    {
        const int since = grid_.at == 0 && ! fresh_ ? Grid::kStep : grid_.at; // samples since the last tick
        if (fresh_) ticks_ = 0;
        first_ = ticks_;
        if (! fresh_)
        {
            const double then = passed_ - since * clock_.step();
            beats_.amend (&then);
            return;
        }
        passed_ = 0;
        beats_.clear();
        const double then = -Grid::kStep * clock_.step(); // the first sample brings the next tick
        beats_.push (&then);
        fading_ = 1;
        late_.go (lateness (Grid::kStep), 0);
        was_ = late_.now;
    }

    /** How many samples late the echo is, `since` samples after the last tick. */
    double lateness (int since) const noexcept
    {
        if (knobs_.mode() == 1) return 0.025 * std::pow (80.0, knobs_.target (Time)) * rate_;
        double beats = division (kDivisions, knobs_.target (Time));
        while (beats / clock_.step() > 0.98 * longest_) beats *= 0.5; // too long for the tape, but still in time
        const double goal = passed_ - beats;
        const auto at = [this] (std::int64_t tick) { return beats_.template at<true> (0, ticks_ - tick + 1); };
        std::int64_t low = std::max (first_, ticks_ - remembered_ + 1), high = ticks_;
        double back;
        if (goal <= at (low) || low == high)
            back = static_cast<double> (ticks_ - low) * Grid::kStep + (at (low) - goal) / clock_.step(); // before anything was written down
        else
        {
            while (high - low > 1) { const auto middle = (low + high) / 2; (at (middle) <= goal ? low : high) = middle; }
            back = (static_cast<double> (ticks_ - low) - (goal - at (low)) / (at (high) - at (low))) * Grid::kStep;
        }
        return std::clamp (back + since, 0.004 * rate_, longest_);
    }

    void tune (int samples) noexcept
    {
        if (samples > 0)
        {
            const double to = lateness (0);
            if (std::abs (to - late_.to) <= 0.12 * Grid::kStep) late_.go (to, samples);
            else if (fading_ >= 1)
            {
                was_ = late_.now;
                late_.go (to, 0);
                fading_ = 0;
            }
        }

        turn_ += 0.6 * Grid::kStep / rate_;
        turn_ -= std::floor (turn_ / 8) * 8; // both waves have come round after eight turns
        const auto sway = [&] (double shift) { return 0.002 * rate_ * knobs_[Drift] * (0.75 * std::sin (2 * kPi * (turn_ + shift)) + 0.25 * std::sin (2 * kPi * (2.875 * turn_ + 2 * shift))); };
        drift_.go (D2 (sway (0), sway (0.35)), samples);

        again_.go (0.98 * knobs_[Repeats], samples);
        dull_.go (matchedLowPass (1000 * std::exp2 (3.7 * knobs_[Tone]), 0.6, rate_), samples);
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Kaiku };
    SongClock clock_;
    Touch touch_;
    double rate_ = 48000, longest_ = 1, fade_ = 1, fading_ = 1, was_ = 0, passed_ = 0, turn_ = 0;
    Grid grid_;
    Ramp late_, again_, dry_, wet_, duck_;
    Ramp2 drift_;
    Biquad dull_, thin_;
    Memory<float, 2> tape_;
    Memory<double, 1> beats_; // the beats that had passed at each step of the grid
    std::int64_t ticks_ = 0, first_ = 0, remembered_ = 16;
    bool fresh_ = true;
};

} // namespace

std::unique_ptr<tkt::Processor> makeCleanEcho() { return std::make_unique<CleanEcho>(); }

} // namespace poljin
