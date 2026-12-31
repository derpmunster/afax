// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Routa.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** Noise gate. It shuts for either of two reasons, like the one built in before the amp: the string is
    under the threshold, or it falls faster than any string does by itself, so a hand has stopped it.
    Between shut and open lies a rise of 11 dB over the quietest moment since it shut, and a note that only
    dies away never has that. So it does not chatter. */
class Routa final : public DrivePedal<4, 2>
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Routa&> (other); return true; }

    Routa() noexcept : DrivePedal (PedalType::Routa) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        rumble_.c = highPass (18, 0.7, rate_);
        hiss_.c = lowPass (1800, 0.7, rate_);
        fall_ = std::exp (-1.0 / (0.003 * rate_));
        slowFall_ = fromDb (-150.0 / rate_); // faster than any palm mute dies away
        open_ = 1.0 / (0.0005 * rate_);
        each_ = std::max (1, static_cast<int> (0.0045 * rate_));
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        rumble_.clear(); hiss_.clear();
        last_.fill (0);
        peak_ = slow_ = low_ = place_ = 0;
        slot_ = waited_ = 0;
        isOpen_ = false;
        tune();
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune();
            const D2 x (tame (l[i]), tame (r[i]));
            const double g = floor_ + (1 - floor_) * gain (own_ ? x : D2 (tame (context.clean[i])));
            l[i] = static_cast<float> (x.left() * g);
            r[i] = static_cast<float> (x.right() * g);
        }
    }

private:
    enum { Threshold, Hold, Release, Depth };

    void tune() noexcept
    {
        own_ = target (kMode) > 0.5;
        // The clean string: -75 to -35 dBFS. What arrives here may be driven, with its noise lifted: -75 to -15.
        on_ = fromDb (-75 + (own_ ? 60 : 40) * knob (Threshold));
        off_ = 0.5 * on_;
        hold_ = static_cast<int> ((0.004 + 0.15 * knob (Hold) * knob (Hold)) * rate_); // 4 to 154 ms, 10 at the default
        close_ = 1.0 / (0.001 * std::exp2 (7 * knob (Release)) * rate_); // 1 to 128 ms, 4 at the default
        const double open = 1 - knob (Depth);
        floor_ = open * open * open; // the middle is 18 dB down, and the end is silence
    }

    double gain (D2 key) noexcept
    {
        const D2 y = abs (hiss_ (rumble_ (key)));
        const double a = std::max (y.left(), y.right());
        // The highest of the last 18 to 22 ms, which is more than half a swing of the lowest string, then a quick fall.
        if (++slot_ >= 5 * each_) slot_ = 0;
        auto& now = last_[static_cast<std::size_t> (slot_ / each_)];
        now = slot_ % each_ == 0 ? a : std::max (now, a);
        peak_ = std::max (*std::max_element (last_.begin(), last_.end()), peak_ * fall_);

        if (isOpen_)
        {
            slow_ = std::max (peak_, slow_ * slowFall_);
            waited_ = peak_ < off_ || peak_ < 0.22 * slow_ ? waited_ + 1 : 0;
            if (waited_ > hold_) { isOpen_ = false; low_ = peak_; }
        }
        else
        {
            low_ = std::min (low_, peak_);
            if (a > on_ && a > 3.5 * low_) { isOpen_ = true; slow_ = a; waited_ = 0; }
        }
        place_ = std::clamp (place_ + (isOpen_ ? open_ : -close_), 0.0, 1.0);
        return place_ * place_ * (3 - 2 * place_);
    }

    Biquad rumble_, hiss_;
    double rate_ = 48000, fall_ = 0, slowFall_ = 1, open_ = 1, close_ = 1, on_ = 0.003, off_ = 0.0015, floor_ = 0;
    double peak_ = 0, slow_ = 0, low_ = 0, place_ = 0;
    std::array<double, 5> last_ {};
    int each_ = 192, slot_ = 0, hold_ = 0, waited_ = 0;
    bool isOpen_ = false, own_ = false;
};

} // namespace

std::unique_ptr<Processor> makeRouta() { return std::make_unique<Routa>(); }

} // namespace tkt
