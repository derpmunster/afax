// Copied from github.com/derpmunster/takatalvi, core/src/KindSwitch.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <tkt/Processor.h>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tkt {

/** One place in a chain that several models can take: the amp, the cabinet. One of them runs. During the 20 ms of a
    change two do, and a wish that comes meanwhile waits until it is over, so that the last one wins.

    A model that has not run knows nothing of the notes that ring. It starts from silence and runs for 8 ms before
    it is let in, so that its filters have settled. What an amp remembers for longer, how hard it was played, it
    finds in a hurry meanwhile, or a ringing note would come out louder at first, as after a stroke. It must not
    start from where it stopped, because a gate inside it may have shut then, and would stay shut.
    nullptr is a model too: it leaves the sound alone. */
class KindSwitch
{
public:
    static constexpr double kSeconds = 0.020, kUnheard = 0.008;

    void prepare (double sampleRate) noexcept
    {
        length_ = std::max (2, static_cast<int> (std::lround (kSeconds * sampleRate)));
        unheard_ = static_cast<int> (std::lround (kUnheard * sampleRate));
    }
    /** Fades from the next process() on. */
    void choose (Processor* p) noexcept { wanted_ = p; }
    /** At once. For when nobody listens. */
    void snap() noexcept
    {
        if (next_ != nullptr) next_->hurry (false);
        now_ = next_ = wanted_;
        at_ = -1;
    }
    /** At once, and from silence. */
    void reset() noexcept
    {
        snap();
        if (now_ != nullptr) { now_->hurry (false); now_->reset(); }
    }
    bool isChanging() const noexcept { return at_ >= 0 || wanted_ != now_; }
    bool uses (const Processor* p) const noexcept { return p != nullptr && (p == now_ || p == next_ || p == wanted_); }

    /** `spareL` and `spareR` have room for n samples. */
    void process (float* l, float* r, int n, const Context& context, float* spareL, float* spareR) noexcept
    {
        auto c = context;
        for (int done = 0; done < n;)
        {
            if (at_ < 0 && wanted_ != now_)
            {
                next_ = wanted_;
                if (next_ != nullptr) { next_->reset(); next_->hurry (true); }
                at_ = 0;
                ab_ = aa_ = bb_ = 0;
            }
            const int run = at_ < 0 ? n - done : std::min (n - done, (at_ < unheard_ ? unheard_ : length_) - at_);
            c.clean = context.clean + done;
            if (context.playing) c.beat = context.beat + done * context.bpm / (60.0 * context.sampleRate);
            if (at_ < 0)
            {
                if (now_ != nullptr) now_->process (l + done, r + done, run, c);
                return;
            }
            std::copy_n (l + done, run, spareL);
            std::copy_n (r + done, run, spareR);
            if (now_ != nullptr) now_->process (l + done, r + done, run, c);
            if (next_ != nullptr) next_->process (spareL, spareR, run, c);
            fade (l + done, r + done, spareL, spareR, run);
            done += run;
            if ((at_ += run) == unheard_ && next_ != nullptr) next_->hurry (false);
            if (at_ >= length_)
            {
                now_ = next_;
                at_ = -1;
            }
        }
    }

private:
    void fade (float* l, float* r, const float* newL, const float* newR, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = static_cast<double> (l[i]) + static_cast<double> (r[i]), b = static_cast<double> (newL[i]) + static_cast<double> (newR[i]);
            ab_ += a * b;
            aa_ += a * a;
            bb_ += b * b;
            // Two models of one amp add up to more than two that sound apart. How alike they are is seen on the
            // way, and says how much to add so that the power stays level.
            const auto alike = aa_ * bb_ > 1e-16 ? static_cast<float> (std::clamp (ab_ / std::sqrt (aa_ * bb_), -0.5, 1.0)) : 1.0f;
            const int along = at_ + i + 1 - unheard_;
            if (along <= 0) continue;
            const float in = 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * static_cast<float> (along) / static_cast<float> (length_ + 1 - unheard_));
            const float out = 1.0f - in;
            const float even = 1.0f / std::sqrt (in * in + out * out + 2.0f * alike * in * out);
            l[i] = even * (out * l[i] + in * newL[i]);
            r[i] = even * (out * r[i] + in * newR[i]);
        }
    }

    Processor *now_ = nullptr, *next_ = nullptr, *wanted_ = nullptr;
    int at_ = -1;                       ///< samples into the change, or -1
    int length_ = 960, unheard_ = 384;
    double ab_ = 0, aa_ = 0, bb_ = 0;
};

} // namespace tkt
