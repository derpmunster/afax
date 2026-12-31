// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Revontuli.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

/** Two slow waves that never meet twice in the same way move a row of notches, a quarter of a turn apart on
    the two sides. Phaser: three uneven notches. Flanger: an even comb. What lies under the notches, the low
    string's bottom, stays where it is, and the feedback makes the peaks narrower and not louder. */
class Revontuli final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Revontuli&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        share_.prepare (sampleRate);
        tape_.prepare (static_cast<int> (0.025 * sampleRate));
        above_.set (220, sampleRate);
        given_.set (180, sampleRate);
        dull_.set (6500, sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        share_.snap (knobs_.mode());
        tape_.clear();
        above_.clear();
        given_.clear();
        dull_.clear();
        stage_.fill (D2 (0.0));
        back_ = D2 (0.0);
        grid_ = {};
        turn_ = 0;
        slowTurn_ = 0.17;
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            share_.next (knobs_.mode());
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), high = above_.high (x);
            const double feedback = 0.85 * knobs_[Feedback];
            const D2 g = corner_.next(), late = late_.next();
            const D2 lift (lift_.next());
            D2 moved (0.0);
            if (share_[Phaser] > 0) moved = moved + (phaser (x, g, feedback) * lift - x) * D2 (share_[Phaser]);
            if (share_[Flanger] > 0) moved = moved + (flanger (high, late, feedback) * lift - high) * D2 (share_[Flanger]);
            else tape_.push (high);
            D2 y = x + moved * D2 (knobs_[Blend]);
            y = y + given_.high (y) * D2 (give_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Speed, Depth, Feedback, Colour, Blend };
    enum { Phaser, Flanger };

    /** Six stages that turn the phase, with the feedback solved within the sample, so that it sounds the same
        at every rate. */
    D2 phaser (D2 x, D2 g, double feedback) noexcept
    {
        const D2 through = D2 (2) * g - D2 (1), keep = D2 (2) * (D2 (1) - g);
        D2 all (1.0), rest (0.0);
        for (const D2& s : stage_) { rest = through * rest + keep * s; all = all * through; }
        const D2 out = (all * x + rest) / (D2 (1) - D2 (feedback) * all);
        D2 y = x + D2 (feedback) * out;
        for (D2& s : stage_)
        {
            const D2 v = (y - s) * g, low = v + s;
            s = low + v;
            y = D2 (2) * low - y;
        }
        return out * D2 (1 - feedback);
    }
    D2 flanger (D2 x, D2 late, double feedback) noexcept
    {
        tape_.push (x + back_ * D2 (feedback * share_[Flanger])); // while it comes in, its echoes come in too
        const D2 out = tape_.before (late.left(), late.right());
        back_ = dull_.low (out);
        return out * D2 (1 - feedback);
    }

    void tune (int samples) noexcept
    {
        const double hz = 0.04 * std::exp2 (7.3 * knobs_[Speed]), seconds = Grid::kStep / rate_;
        turn_ += hz * seconds;
        turn_ -= std::floor (turn_);
        slowTurn_ += 0.618 * hz * seconds;
        slowTurn_ -= std::floor (slowTurn_);
        const auto place = [&] (double quarter) { return knobs_[Depth] * (0.75 * std::sin (2 * kPi * (turn_ + quarter)) + 0.25 * std::sin (2 * kPi * (slowTurn_ + quarter))); };
        const double left = place (0), right = place (0.25), colour = knobs_[Colour];

        const auto corner = [&] (double octaves) { const double g = std::tan (kPi * std::min (1000 * std::exp2 (2.8 * colour + 1.4 * octaves), 0.45 * rate_) / rate_); return g / (1 + g); };
        corner_.go (D2 (corner (left), corner (right)), samples);
        const auto late = [&] (double octaves) { return 0.001 * rate_ * 0.7 * std::exp2 (3 * colour + 1.3 * octaves); };
        late_.go (D2 (late (left), late (right)), samples);
        const double feedback = 0.85 * knobs_[Feedback];
        lift_.go (std::pow ((1 + feedback) / (1 - feedback), 0.22), samples); // half of what the narrower peaks lose
        give_.go ((0.6 + 0.3 * share_[Phaser]) * std::min (knobs_[Blend], 1 - knobs_[Blend]), samples); // the notches take from everything over the bottom
    }

    Knobs knobs_ { PedalType::Revontuli };
    Shares<2> share_;
    double rate_ = 48000, turn_ = 0, slowTurn_ = 0;
    Grid grid_;
    Ramp2 corner_, late_;
    Ramp lift_, give_;
    Pole above_, given_, dull_;
    std::array<D2, 6> stage_;
    D2 back_;
    Tape tape_;
};

} // namespace

std::unique_ptr<Processor> makeRevontuli() { return std::make_unique<Revontuli>(); }

} // namespace tkt
