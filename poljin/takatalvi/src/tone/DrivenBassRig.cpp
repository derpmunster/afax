// Copied from github.com/derpmunster/takatalvi, core/src/tone/DrivenBassRig.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "StringGate.h"
#include <tkt/Models.h>

namespace tkt {
using namespace tone;

namespace {

/** Under 130 Hz the string goes past the distortion, evened out and otherwise clean. What lies over it
    is driven hard and heard through a bass speaker. The idea of the clean bottom that stays in step is
    from TapparSAW's BassRig. The rig has its own gate, because nothing else in the bass's chain has one. */
class DrivenBassRig final : public Processor
{
public:
    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        fine_.prepare (sampleRate);
        const double fs = fine_.rate();
        for (auto& p : slide_) p.prepare (sampleRate);
        gate_.prepare (sampleRate);
        low_.low (kSplitHz, fs);
        high_.high (kSplitHz, fs);
        level_.set (0.012, 0.110, fs);
        touch_.set (0.0010, 0.090, fs);
        tight_.high (kSplitHz, fs);
        push_.c = bell (1200, 13, 0.45, fs);
        smooth_.c = lowPass (6000, 0.7, fs);
        bias_.set (0.002, 0.060, fs);
        couple_.set (30, fs);
        top_.c = lowPass (5000, 0.6, fs);
        body_.c = bell (420, 2.5, 0.7, fs);
        horn_.c = bell (2300, 7, 0.8, fs);
        turn_.c = bilinear (1, -std::numbers::sqrt2, 1, 1, std::numbers::sqrt2, 1, kSplitHz, fs);
        front_.prepare (fs);
        reset();
    }
    void reset() noexcept override
    {
        for (std::size_t i = 0; i < slide_.size(); ++i) { slide_[i].aim (param_[i]); slide_[i].snap(); }
        used_.fill (-1);
        grid_ = {};
        fine_.clear(); gate_.reset(); low_.clear(); high_.clear(); tight_.clear();
        for (auto* b : { &turn_, &top_, &push_, &smooth_, &body_, &horn_, &end1_, &end2_ }) b->clear();
        for (auto* f : { &level_, &touch_, &bias_ }) f->clear();
        couple_.clear(); clip1_.clear(); clip2_.clear(); front_.clear();
        tune (0);
    }
    void hurry (bool on) noexcept override { front_.hurry (on); for (auto* f : { &level_, &touch_, &bias_ }) f->hurry (on); }
    void setParam (int index, float normalised) noexcept override
    {
        if (index < 0 || index >= static_cast<int> (param_.size())) return;
        const auto i = static_cast<std::size_t> (index);
        if (readParam (normalised, param_[i])) slide_[i].aim (param_[i]);
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            for (auto& p : slide_) p.next();
            if (grid_()) tune (Grid::kStep * fine_.times());
            const double open = gate_ (context.clean[i]);
            const D2 y = fine_ (D2 (tame (l[i]), tame (r[i])) * D2 (open), [this] (D2 x) { return step (x); });
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return fine_.latency(); }

private:
    enum { Drive, LowLevel, HighLevel, Tone };
    static constexpr double kSplitHz = 130;

    double knob (int i, double span) const noexcept { return span * (2 * slide_[static_cast<std::size_t> (i)].now() - 1); }
    /** Filters and gains reach the knobs' places in `samples` steps of the fine rate. */
    void tune (int samples) noexcept
    {
        std::array<double, 4> now {};
        for (std::size_t i = 0; i < now.size(); ++i) now[i] = slide_[i].now();
        if (now == used_) return;
        used_ = now;
        const double fs = fine_.rate();
        gain_.go (fromDb (12 + 16 * now[Drive]), samples);
        lowGain_.go (12.0 * fromDb (knob (LowLevel, 12)), samples);
        highGain_.go (0.115 * fromDb (knob (HighLevel, 12)), samples);
        const double end = 4200 * std::exp2 (knob (Tone, 0.8));
        end1_.go (lowPass (end, 0.9, fs), samples);
        end2_.go (lowPass (end * 1.2, 0.6, fs), samples);
    }
    D2 step (D2 in) noexcept
    {
        // The bottom. Its compressor is slow next to the string's swing, so that it doesn't bend the wave.
        // The driven part passes one more high-pass than the crossing has, in front of the clipping. turn_
        // turns the bottom by the same angle, so that the two still meet in step.
        const D2 deep = turn_ (low_ (in));
        const D2 over = level_ (abs (deep)) * D2 (1 / 0.012);
        const D2 r = root (root (D2 (1.0) + over * over)), low = deep / (r * r);

        const double gain = gain_.next();
        const D2 level = abs (in);
        const D2 swing = root (root (root (min (touch_ (level) * D2 (1 / 0.12), D2 (4))))) * front_ (level, 1.4);
        D2 x = smooth_ (push_ (tight_ (in))) * D2 (gain);
        const D2 off = D2 (0.3) * bias_ (min (abs (x), D2 (2)));
        x = lopsided (clip1_ (x + off) - settled (off), 0.2);
        x = clip2_ (top_ (couple_.high (x)) * D2 (gain));
        x = high_ (end2_ (end1_ (horn_ (body_ (x)))));

        return low * D2 (lowGain_.next()) + x * swing * D2 (highGain_.next());
    }

    double rate_ = 48000;
    Fine fine_;
    Grid grid_;
    StringGate gate_;
    std::array<double, 4> param_ { 0.6, 0.5, 0.5, 0.5 }, used_ {};
    std::array<Slide, 4> slide_;
    Crossing low_, high_, tight_;
    Biquad turn_, top_, push_, smooth_, body_, horn_, end1_, end2_;
    Pole couple_;
    Clip clip1_, clip2_;
    Front front_;
    Follower level_, touch_, bias_;
    Ramp gain_, lowGain_, highGain_;
};

} // namespace

std::unique_ptr<Processor> makeDrivenBassRig() { return std::make_unique<DrivenBassRig>(); }

} // namespace tkt
