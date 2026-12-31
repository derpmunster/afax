#include "OwnAmp.h"
#include "CaptureData.h"
#include "Resampler.h"
#include "../drive/Rest.h"
#include <NAM/dsp.h>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace poljin {

namespace {

class Loaded final : public OwnAmp
{
public:
    explicit Loaded (std::shared_ptr<const Capture> c) : capture_ (std::move (c)) { for (int k = 0; k < kNumAmpKnobs; ++k) setParam (k, 0.5f); }

    void setLate (int samples) noexcept override { late_ = samples; }
    double extraLate() const noexcept override { return rate_.extra(); }
    bool works() const noexcept override { return model_ != nullptr; }
    int latencySamples() const noexcept override { return late_; }

    void prepare (double sampleRate, int) override
    {
        const int there = rate_.prepare (sampleRate, capture_->rate, late_, kBlock);
        scratch_.assign (static_cast<std::size_t> (there), 0.0f);
        silence_ = unheard_ = scratch_;
        if (model_ == nullptr || there != modelBlock_)
        {
            model_.reset(); // first, since it may be large
            model_ = capture_->make (modelBlock_ = there);
            left_ = 0;
        }
        memory_ = static_cast<int> (std::ceil (capture_->memory / rate_.ratio())) + kBlock;
        const auto step = [sampleRate] (double hz) { return 1 - std::exp (-2 * std::numbers::pi * std::min (hz, 0.45 * sampleRate) / sampleRate); };
        bassStep_ = step (180);
        trebleStep_ = step (2200);
        presenceStep_ = step (5000);
        still_ = step (6);
        const double w = 2 * std::numbers::pi * 650 / sampleRate, alpha = std::sin (w) / (2 * 0.7);
        middle_ = { alpha / (1 + alpha), -2 * std::cos (w) / (1 + alpha), (1 - alpha) / (1 + alpha) };
        slide_ = 1 - std::exp (-1 / (0.008 * sampleRate));
        rest_.prepare (sampleRate);
        reset();
    }

    void reset() noexcept override
    {
        rate_.clear();
        bass_ = treble_ = presence_ = offset_ = 0;
        band_ = {};
        gains_ = wanted_;
        slides_ = false;
        rest_.wake();
    }

    bool rinse (int n) noexcept override
    {
        if (left_ <= 0 || model_ == nullptr) return true;
        for (int done = std::min (n, left_); done > 0;)
        {
            const int m = std::min (done, modelBlock_);
            float *in = silence_.data(), *out = unheard_.data();
            model_->process (&in, &out, m);
            done -= m;
            left_ -= m;
        }
        return left_ <= 0;
    }

    void setParam (int index, float v) noexcept override
    {
        // How far each goes to either side of the middle, in dB. Sag has nothing to turn here.
        static constexpr std::array<double, static_cast<std::size_t> (kNumAmpKnobs)> kRange { 20, 12, 10, 12, 12, 15, 0 };
        const auto k = static_cast<std::size_t> (index);
        if (k >= kRange.size()) return;
        rest_.turned (index, v);
        wanted_[k] = std::pow (10.0, kRange[k] * (2 * static_cast<double> (v) - 1) / 20);
        slides_ = true;
    }

    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        if (model_ == nullptr) return;
        rest_ (l, r, n, c, [this] (float* a, float* b, int m, const tkt::Context&)
        {
            for (int at = 0; at < m; at += kBlock) run (a + at, b + at, std::min (kBlock, m - at));
        });
    }

private:
    static constexpr int kBlock = 64;

    void run (float* l, float* r, int n) noexcept
    {
        left_ = memory_;
        std::array<float, kBlock> x;
        std::array<std::array<double, kNumAmpKnobs>, kBlock> slid;
        for (int i = 0; i < n; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            if (slides_) slide();
            slid[k] = gains_;
            const double in = std::clamp (0.5 * (static_cast<double> (l[i]) + static_cast<double> (r[i])) * gains_[AmpGain], -64.0, 64.0);
            x[k] = static_cast<float> (std::isfinite (in) ? in : 0.0);
        }
        rate_ (x.data(), n, scratch_.data(), [this] (const float* in, float* out, int m)
        {
            auto* from = const_cast<float*> (in); // it only reads
            model_->process (&from, &out, m);
            for (int i = 0; i < m; ++i) out[i] -= capture_->still; // or it would begin with a thump
        });
        for (int i = 0; i < n; ++i)
        {
            const auto& g = slid[static_cast<std::size_t> (i)];
            double y = static_cast<double> (x[static_cast<std::size_t> (i)]) * capture_->gain;
            if (! std::isfinite (y)) y = 0;
            offset_ += still_ * (y - offset_);
            y -= offset_;
            // Turned down, each shelf's corner moves too, so that it is the mirror image of the same turned up.
            bass_ += std::min (0.5, bassStep_ * std::max (1.0, 1 / g[AmpBass])) * (y - bass_);
            y += (g[AmpBass] - 1) * bass_;
            const double band = middle_[0] * (y - band_[1]) - middle_[1] * band_[2] - middle_[2] * band_[3];
            band_ = { y, band_[0], band, band_[2] };
            y += (g[AmpMiddle] - 1) * band;
            treble_ += trebleStep_ * std::min (1.0, g[AmpTreble]) * (y - treble_);
            y += (g[AmpTreble] - 1) * (y - treble_);
            presence_ += presenceStep_ * std::min (1.0, g[AmpPresence]) * (y - presence_);
            y += (g[AmpPresence] - 1) * (y - presence_);
            l[i] = r[i] = static_cast<float> (std::clamp (y * g[AmpMaster], -64.0, 64.0));
        }
    }

    void slide() noexcept
    {
        slides_ = false;
        for (std::size_t k = 0; k < gains_.size(); ++k)
        {
            gains_[k] += slide_ * (wanted_[k] - gains_[k]);
            if (std::abs (gains_[k] - wanted_[k]) < 1e-5 * wanted_[k]) gains_[k] = wanted_[k];
            else slides_ = true;
        }
    }

    std::shared_ptr<const Capture> capture_;
    std::unique_ptr<nam::DSP> model_;
    int modelBlock_ = 0, late_ = 0;
    int memory_ = 0, left_ = 0;                 ///< of silence that it has to hear to forget, and how much of it is still to come
    own::OtherRate rate_;
    std::vector<float> scratch_, silence_, unheard_;
    drive::Rest rest_;
    std::array<double, kNumAmpKnobs> gains_ {}, wanted_ {};
    bool slides_ = false;
    double slide_ = 1, bassStep_ = 1, trebleStep_ = 1, presenceStep_ = 1, still_ = 1;
    std::array<double, 3> middle_ {};
    double bass_ = 0, treble_ = 0, presence_ = 0, offset_ = 0;
    std::array<double, 4> band_ {};             ///< y[n-1], y[n-2], band[n-1], band[n-2]
};

} // namespace

std::unique_ptr<OwnAmp> makeOwnAmp (std::shared_ptr<const Capture> c) { return c != nullptr ? std::make_unique<Loaded> (std::move (c)) : nullptr; }

} // namespace poljin
