// Copied from github.com/derpmunster/takatalvi, core/src/tone/GuitarCabinet.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Filters.h"
#include <tkt/Models.h>

namespace tkt {
using namespace tone;

namespace {

struct Peak { double hz, db, q; };
constexpr std::size_t kEchoes = 5;

/** A cabinet with one microphone in front, in numbers. */
struct Box
{
    double floorHz, floorQ;                 ///< under this it gives nothing
    Peak thump;
    std::array<Peak, 6> cone;               ///< where the paper breaks up
    double close;                           ///< dB in the lows with the microphone at the cloth
    double beamHz, beam;                    ///< dB in front of the middle of the cone
    double endHz;
    double dullHz;                          ///< the reflections have nothing over this
    std::array<double, kEchoes> ms, echo;   ///< the first two are the box's own, the rest the room's
    double gain;                            ///< dB, so that a riff is as loud through all of them
};

/** Drawn by hand from what such boxes do. No recorded impulse responses. */
constexpr std::array<Box, 3> kBoxes { {
    // Closed, four 12-inch speakers: tuned near 80 Hz, a thump above that, uneven peaks from 1 to 5 kHz and a steep
    // end near 5 kHz.
    { 72, 1.1, { 118, 3, 1.1 },
      { { { 420, 1.5, 0.9 }, { 1150, -1.0, 1.6 }, { 1720, 2.0, 3.0 }, { 2450, 4.5, 2.2 }, { 3150, -3.0, 4.0 }, { 3900, 5.0, 2.6 } } },
      2.5, 3300, 3.5, 7400, 2500, { 0.37, 1.31, 3.9, 7.3, 11.7 }, { 0.16, -0.14, -0.20, 0.15, -0.11 }, 0 },
    // Open at the back, two 12-inch speakers: the wave from behind takes the lowest lows away and comes back off the
    // wall. Lighter paper, more air.
    { 98, 0.7, { 210, 2.5, 0.8 },
      { { { 520, -2.5, 0.8 }, { 1050, 1.0, 1.4 }, { 1600, -1.5, 2.5 }, { 2250, 3.0, 1.6 }, { 3600, 2.5, 2.4 }, { 5200, 3.5, 2.0 } } },
      1.5, 3600, 3.0, 9200, 3800, { 0.46, 1.90, 3.1, 6.1, 9.7 }, { 0.10, -0.20, 0.16, -0.12, 0.08 }, 1.8 },
    // One 8-inch speaker in a small box: no lows, a hollow honk, and an early end.
    { 165, 1.3, { 270, 5.0, 1.2 },
      { { { 560, 3.5, 1.3 }, { 1000, 4.5, 1.6 }, { 1550, -1.5, 2.2 }, { 2150, 6.0, 2.0 }, { 3100, -5.0, 2.6 }, { 4100, 3.0, 3.0 } } },
      1.0, 2600, 2.5, 5000, 2200, { 0.21, 0.63, 1.15, 2.4, 4.3 }, { 0.20, -0.20, 0.17, -0.10, 0.06 }, -1.5 },
} };

/** One of the boxes at work. */
class Speaker
{
public:
    void prepare (double rate, const Box& box)
    {
        rate_ = rate;
        c_ = &box;
        line_.assign (static_cast<std::size_t> (0.02 * rate) + 2, D2 (0.0));
        for (std::size_t i = 0; i < kEchoes; ++i) tap_[i] = box.ms[i] * 0.001 * rate;
        floor_.c = highPass (box.floorHz, box.floorQ, rate);
        thump_.c = bell (box.thump.hz, box.thump.db, box.thump.q, rate);
        for (std::size_t i = 0; i < cone_.size(); ++i) cone_[i].c = matchedBell (box.cone[i].hz, box.cone[i].db, box.cone[i].q, rate);
        dull_.set (box.dullHz, rate);
    }
    /** Silence, with the microphone in its place. */
    void clear (double edge, double far) noexcept
    {
        for (auto* b : { &floor_, &thump_, &near_, &presence_, &end1_, &end2_ }) b->clear();
        for (auto& b : cone_) b.clear();
        dull_.clear();
        std::fill (line_.begin(), line_.end(), D2 (0.0));
        at_ = 0;
        used_.fill (-1);
        tune (edge, far, 0);
    }
    void tune (double edge, double far, int samples) noexcept
    {
        if (edge == used_[0] && far == used_[1]) return;
        used_ = { edge, far };
        near_.go (lowShelf (150, c_->close - 6 * far, rate_), samples);                                 // a close microphone lifts the lows
        presence_.go (matchedBell (c_->beamHz, c_->beam - 9 * edge - 1.5 * far, 0.8, rate_), samples);  // the cone's centre is brighter than its edge
        const double end = c_->endHz * std::exp2 (-0.9 * edge - 0.25 * far);
        end1_.go (matchedLowPass (end, 1.05, rate_), samples);
        end2_.go (matchedLowPass (end * 1.12, 0.6, rate_), samples);
        gain_.go (fromDb (1.5 * edge + 1.5 * far + c_->gain), samples);
    }
    D2 operator() (D2 in, double far) noexcept
    {
        D2 x = thump_ (floor_ (in));
        for (auto& b : cone_) x = b (x);
        x = end2_ (end1_ (presence_ (near_ (x))));

        // The other speakers, the back of the box, the floor and the wall answer a little later and duller.
        line_[at_] = dull_.low (x);
        for (std::size_t k = 0; k < kEchoes; ++k)
            x = x + echo (tap_[k]) * D2 (c_->echo[k] * (k < 2 ? 1.0 : 0.15 + 0.85 * far));
        at_ = at_ + 1 == line_.size() ? 0 : at_ + 1;
        return x * D2 (gain_.next());
    }

private:
    /** Between two samples, so that a reflection comes at the same time at every rate. */
    D2 echo (double delay) const noexcept
    {
        const auto whole = static_cast<std::size_t> (delay);
        const double part = delay - static_cast<double> (whole);
        const auto a = at_ >= whole ? at_ - whole : at_ + line_.size() - whole;
        const auto b = a == 0 ? line_.size() - 1 : a - 1;
        return line_[a] * D2 (1 - part) + line_[b] * D2 (part);
    }

    const Box* c_ = nullptr;
    double rate_ = 48000;
    std::array<double, 2> used_ {};
    std::array<double, kEchoes> tap_ {};
    std::array<Biquad, 6> cone_;
    Biquad floor_, thump_, near_, presence_, end1_, end2_;
    Pole dull_;
    Ramp gain_;
    std::vector<D2> line_;
    std::size_t at_ = 0;
};

/** Three cabinets, of which one is heard. A new model starts from silence, unheard at first, and the two change
    places in 30 ms. */
class GuitarCabinet final : public Processor
{
public:
    void prepare (double sampleRate, int) override
    {
        for (auto& p : slide_) p.prepare (sampleRate);
        for (std::size_t i = 0; i < speaker_.size(); ++i) speaker_[i].prepare (sampleRate, kBoxes[i]);
        fadeStep_ = 1 / (0.03 * sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        for (std::size_t i = 0; i < slide_.size(); ++i) { slide_[i].aim (param_[i]); slide_[i].snap(); }
        grid_ = {};
        now_ = next_ = wanted_;
        fade_ = 0;
        speaker_[now_].clear (slide_[0].now(), slide_[1].now());
    }
    void setParam (int index, float normalised) noexcept override
    {
        if (index < 0 || index > 2) return;
        double x = 0;
        if (! readParam (normalised, x)) return;
        if (index == 2) { wanted_ = static_cast<std::size_t> (std::lround (2 * x)); return; }
        const auto i = static_cast<std::size_t> (index);
        param_[i] = x;
        slide_[i].aim (x);
    }
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const double edge = slide_[0].next(), far = slide_[1].next();
            if (now_ == next_ && next_ != wanted_)
            {
                next_ = wanted_;
                speaker_[next_].clear (edge, far);
            }
            if (grid_())
            {
                speaker_[now_].tune (edge, far, Grid::kStep);
                if (next_ != now_) speaker_[next_].tune (edge, far, Grid::kStep);
            }

            const D2 x (tame (l[i]), tame (r[i]));
            D2 y = speaker_[now_] (x, far);
            if (next_ != now_)
            {
                fade_ += fadeStep_;
                const double t = std::min (1.0, fade_);
                y = y + (speaker_[next_] (x, far) - y) * D2 (t * t * (3 - 2 * t));
                if (t >= 1) { now_ = next_; fade_ = 0; }
            }
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    std::array<double, 2> param_ { 0.3, 0.25 };
    std::array<Slide, 2> slide_;
    std::array<Speaker, kBoxes.size()> speaker_;
    Grid grid_;
    std::size_t now_ = 0, next_ = 0, wanted_ = 0;
    double fade_ = 0, fadeStep_ = 1;
};

} // namespace

std::unique_ptr<Processor> makeGuitarCabinet() { return std::make_unique<GuitarCabinet>(); }

} // namespace tkt
