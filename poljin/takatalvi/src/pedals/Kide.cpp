// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Kide.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

/** Measures the sound at a low rate, in coarse steps, and holds each value until the next.

    What folds over because of the low rate is the point. What would fold over a second time because the
    host has a rate of its own is not: the held steps are rounded off where they fall between two samples,
    so the pedal sounds the same at every host rate. The steps grow and shrink with the sound, so a note
    stays as rough while it dies, and falls silent in the end. */
class Kide final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Kide&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        lag_ = std::max (1.0, sampleRate / 44100); // the rounding looks one sample of 44.1 kHz ahead, at every rate
        up_ = perSample (0.0004, sampleRate);
        down_ = perSample (0.180, sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        grid_ = {};
        size_ = D2 (0.0);
        past_.fill (D2 (0.0));
        held_ = after_ = bright_ = D2 (0.0);
        until_ = 1;
        dull_.clear();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), wet = dull_ (crush (x));
            // A held value comes half a step late on the whole. The untouched sound waits for it, at most a
            // millisecond, or the two would cancel each other's highs.
            const double blend = blend_.next();
            const D2 dry = x + (between (lag_ + 0.5 * period_.now) - x) * D2 (std::min (1.0, 20 * blend));
            const D2 y = (dry + (wet - dry) * D2 (blend)) * D2 (level_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Bits, Rate, Tone, Blend, Level };

    void tune (int samples) noexcept
    {
        steps_.go (std::exp2 (0.35 + 11 * std::pow (knobs_[Bits], 1.55)), samples);
        const double hz = 500 * std::exp2 (6.4 * std::pow (knobs_[Rate], 0.64));
        period_.go (std::max (1.0, rate_ / hz), samples);
        dull_.go (matchedLowPass (800 * std::exp2 (5 * knobs_[Tone]), 0.7, rate_), samples);
        blend_.go (knobs_[Blend], samples);
        level_.go (fromDb (24 * knobs_[Level] - 12), samples);
    }

    D2 crush (D2 x) noexcept
    {
        at_ = (at_ - 1) & kPast;
        past_[static_cast<std::size_t> (at_)] = x;
        const D2 a = abs (x);
        size_ = size_ + (a - size_) * pick (a, size_, D2 (up_), D2 (down_));
        const double steps = steps_.next(), period = period_.next();

        // A step from one held value to the next is spread over the two samples around it.
        until_ -= 1;
        D2 y = held_ + after_;
        after_ = D2 (0.0);
        while (until_ <= 1)
        {
            const double f = std::max (0.0, until_);
            const D2 value = rounded (between (lag_ - f), steps), step = value - held_;
            y = y + step * D2 (0.5 * (1 - f) * (1 - f));
            after_ = after_ - step * D2 (0.5 * f * f);
            held_ = value;
            until_ += period;
        }
        // and this gives back the highs that the spreading took
        bright_ = y * D2 (1 + kBright) - bright_ * D2 (kBright);
        return bright_;
    }
    /** The sound `age` samples ago. */
    D2 between (double age) const noexcept
    {
        const int k = std::min (static_cast<int> (age), kPast - 2);
        const double t = age - k;
        const auto past = [this] (int back) { return past_[static_cast<std::size_t> ((at_ + back) & kPast)]; };
        return past (k) * D2 (0.5 * (1 - t) * (2 - t)) + past (k + 1) * D2 (t * (2 - t)) - past (k + 2) * D2 (0.5 * t * (1 - t));
    }
    D2 rounded (D2 x, double steps) const noexcept
    {
        const D2 size = max (size_, D2 (kQuietest)), v = x / size * D2 (steps);
        return D2 (std::floor (v.left() + 0.5), std::floor (v.right() + 0.5)) * size * D2 (1 / steps);
    }

    static constexpr double kBright = 0.2679, kQuietest = 0.002;
    static constexpr int kPast = 511;

    Knobs knobs_ { PedalType::Kide };
    double rate_ = 48000, lag_ = 1, up_ = 1, down_ = 1, until_ = 1;
    Grid grid_;
    Ramp steps_, period_, blend_, level_;
    std::array<D2, kPast + 1> past_;
    int at_ = 0;
    D2 size_, held_, after_, bright_;
    Biquad dull_;
};

} // namespace

std::unique_ptr<Processor> makeKide() { return std::make_unique<Kide>(); }

} // namespace tkt
