// Copied from github.com/derpmunster/takatalvi, core/src/tone/IndustrialAmp.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Filters.h"
#include <tkt/Models.h>

namespace tkt {
using namespace tone;

namespace {

/** Meant to sound broken, but in tune. The lowest octave goes round the clipping: 35 Hz in front of
    60 dB of gain would only chop everything above it. Three uneven stages clip what is left, the second
    one starved, and a supply that gives way after the pick keeps each stroke's front. */
class IndustrialAmp final : public Processor
{
public:
    void prepare (double sampleRate, int) override
    {
        fine_.prepare (sampleRate);
        const double fs = fine_.rate();
        for (auto& p : slide_) p.prepare (sampleRate);
        lowSplit_.low (kSplitHz, fs);
        highSplit_.high (kSplitHz, fs);
        lowLevel_.set (0.010, 0.120, fs);
        push_.c = bell (1300, 13, 0.45, fs);
        smooth_.c = lowPass (7500, 0.7, fs);
        bias_.set (0.002, 0.060, fs);
        starve_.set (0.0015, 0.030, fs);
        couple1_.set (110, fs); top1_.set (7000, fs);
        top2_.c = lowPass (8000, 0.6, fs);
        couple2_.set (90, fs); top3_.set (9000, fs);
        front_.prepare (fs);
        tornLow_.set (300, fs);
        sag_.set (0.012, 0.140, fs);
        touch_.set (0.0010, 0.070, fs);
        transformer_.c = lowPass (9500, 0.65, fs);
        reset();
    }

    void reset() noexcept override
    {
        for (std::size_t i = 0; i < slide_.size(); ++i) { slide_[i].aim (param_[i]); slide_[i].snap(); }
        used_.fill (-1);
        grid_ = {};
        fine_.clear();
        lowSplit_.clear(); highSplit_.clear(); lowLevel_.clear();
        for (auto* b : { &tight_, &push_, &smooth_, &top2_, &bass_, &body_, &edge_, &transformer_ }) b->clear();
        for (auto* p : { &couple1_, &top1_, &couple2_, &top3_, &tornLow_ }) p->clear();
        for (auto* c : { &lowWarm_, &clip1_, &clip2_, &clip3_, &clip4_ }) c->clear();
        front_.clear();
        tune (0);
        for (auto* f : { &bias_, &starve_, &sag_, &touch_ }) f->clear();
    }

    void hurry (bool on) noexcept override { front_.hurry (on); for (auto* f : { &lowLevel_, &bias_, &starve_, &sag_, &touch_ }) f->hurry (on); }
    void setParam (int index, float normalised) noexcept override
    {
        if (index < 0 || index >= static_cast<int> (param_.size())) return;
        const auto i = static_cast<std::size_t> (index);
        if (readParam (normalised, param_[i])) slide_[i].aim (param_[i]);
    }

    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            for (auto& p : slide_) p.next();
            if (grid_()) tune (Grid::kStep * fine_.times());
            const D2 y = fine_ (D2 (tame (l[i]), tame (r[i])), [this] (D2 x) { return step (x); });
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

    int latencySamples() const noexcept override { return fine_.latency(); }

private:
    enum { Drive, Low, Mid, High, Tight, Level };
    static constexpr double kSplitHz = 105;

    bool turned (int i) noexcept
    {
        const auto k = static_cast<std::size_t> (i);
        if (used_[k] == slide_[k].now()) return false;
        used_[k] = slide_[k].now();
        return true;
    }
    double knob (int i, double span) const noexcept { return span * (2 * slide_[static_cast<std::size_t> (i)].now() - 1); }

    /** Filters and gains reach the knobs' places in `samples` steps of the fine rate. */
    void tune (int samples) noexcept
    {
        const double fs = fine_.rate();
        if (turned (Drive)) gain_.go (fromDb (12 + 16 * slide_[Drive].now()), samples);
        if (turned (Low)) { bass_.go (lowShelf (240, -5 + knob (Low, 9), fs), samples); lowGain_.go (kLowGain * fromDb (knob (Low, 9)), samples); }
        if (turned (Mid)) body_.go (bell (460, 2.5 + knob (Mid, 9), 0.6, fs), samples);
        if (turned (High)) edge_.go (highShelf (1700, 10 + knob (High, 10), fs), samples);
        if (turned (Tight)) tight_.go (highPass (85 * std::exp2 (2.4 * slide_[Tight].now()), 0.75, fs), samples);
        if (turned (Level)) level_.go (kOut * fromDb (knob (Level, 12)), samples);
    }

    D2 step (D2 in) noexcept
    {
        // The bottom: evened out, a little warm, otherwise left alone.
        D2 low = lowSplit_ (in);
        const D2 over = lowLevel_ (abs (low)) * D2 (1 / 0.03);
        low = lowWarm_ (low / root (root (D2 (1.0) + over * over)) * D2 (6));

        // How hard the string swings, and whether it was just struck.
        const D2 level = abs (in);
        const D2 t = min (touch_ (level) * D2 (1 / 0.12), D2 (4)), t4 = root (root (t));
        const D2 swing = root (t4) * front_ (level, 2.1);

        const double gain = gain_.next();

        // Into the first stage: no mud, more middle. Its gain is shared between two curves.
        D2 x = smooth_ (push_ (tight_ (in))) * D2 (gain);
        const D2 off = D2 (0.35) * bias_ (min (abs (x), D2 (2)));
        x = lopsided (clip1_ (x + off) - settled (off), 0.2);
        x = clip2_ (top1_.low (couple1_.high (x)) * D2 (gain));

        // The next is starved: a loud note pulls its working point down until one half all but closes,
        // and folding the wave over adds the torn octave above.
        x = top2_ (x);
        x = (x + D2 (kTorn) * tornLow_.high (x * x)) * D2 (3);
        const D2 sink = D2 (0.45) * starve_ (max (x, D2 (0)));
        x = lopsided (clip3_ (x - sink) + settled (sink), 0.15);
        x = top3_.low (couple2_.high (x));

        x = edge_ (body_ (bass_ (x)));

        // The power stage. Its supply holds for the first hundredth of a second, then gives way.
        const D2 load = sag_ (abs (x));
        x = clip4_ (x * D2 (1.4) / (D2 (1) + D2 (0.9) * load));
        x = highSplit_ (transformer_ (x));

        // The clipped part is turned over: that way round the two add up where they meet.
        return (low * D2 (lowGain_.next()) - x) * swing * D2 (level_.next());
    }

    static constexpr double kLowGain = 1.2, kOut = 0.2, kTorn = 0.35;

    Fine fine_;
    Grid grid_;
    std::array<double, 6> param_ { 0.6, 0.5, 0.5, 0.5, 0.5, 0.5 }, used_ {};
    std::array<Slide, 6> slide_;
    Crossing lowSplit_, highSplit_;
    Biquad tight_, push_, smooth_, top2_, bass_, body_, edge_, transformer_;
    Pole couple1_, top1_, couple2_, top3_, tornLow_;
    Clip lowWarm_, clip1_, clip2_, clip3_, clip4_;
    Front front_;
    Follower lowLevel_, bias_, starve_, sag_, touch_;
    Ramp gain_, lowGain_, level_;
};

} // namespace

std::unique_ptr<Processor> makeIndustrialAmp() { return std::make_unique<IndustrialAmp>(); }

} // namespace tkt
