// Copied from github.com/derpmunster/takatalvi, core/src/tone/StringGate.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "Filters.h"

namespace tkt::tone {

/** The noise gate's ear and hand: listens to the clean string, returns a gain for each sample.

    It shuts for either of two reasons: the string is under the threshold, or it falls faster than any
    string does by itself, which means that a hand stopped it. The second is what makes a gap silent at
    once: with 60 dB of gain behind it, a string that is 40 dB down still sounds at full level. */
class StringGate
{
public:
    void prepare (double rate) noexcept
    {
        rate_ = rate;
        // The key is the string without rumble and without most of the hiss.
        rumble_.c = highPass (18, 0.7, rate);
        hiss_.c = lowPass (1800, 0.7, rate);
        fall_ = std::exp (-1.0 / (0.006 * rate));
        slowFall_ = fromDb (-150.0 / rate); // faster than any palm mute dies away
        open_ = 1.0 / (0.0005 * rate);
        setThreshold (0.5);
        setRelease (0.5);
        reset();
    }
    void reset() noexcept
    {
        rumble_.clear(); hiss_.clear();
        peak_ = slow_ = low_ = place_ = 0;
        held_ = 0;
        isOpen_ = false;
    }
    /** 0 to 1: -75 to -35 dBFS. */
    void setThreshold (double x) noexcept { on_ = fromDb (-75 + 40 * x); off_ = 0.5 * on_; }
    /** 0 to 1: holds for 7 to 24 ms and fades for 1.5 to 96 ms; 13 and 12 ms in the middle. */
    void setRelease (double x) noexcept
    {
        hold_ = static_cast<int> ((0.007 * std::exp2 (1.8 * x)) * rate_);
        close_ = 1.0 / (0.0015 * std::exp2 (6 * x) * rate_);
    }
    double operator() (float clean) noexcept
    {
        const double a = std::abs (hiss_ (rumble_ (D2 (tame (clean)))).left());

        // The peak of the last half swing of the string, then a quick fall.
        if (a >= peak_) { peak_ = a; held_ = hold_; }
        else if (held_ > 0) --held_;
        else peak_ *= fall_;

        if (isOpen_)
        {
            slow_ = std::max (peak_, slow_ * slowFall_);
            if (peak_ < off_ || peak_ < 0.16 * slow_) { isOpen_ = false; low_ = peak_; }
        }
        else
        {
            low_ = std::min (low_, peak_);
            if (a > on_ && a > 3.5 * low_) { isOpen_ = true; slow_ = a; }
        }

        place_ = std::clamp (place_ + (isOpen_ ? open_ : -close_), 0.0, 1.0);
        return place_ * place_ * (3 - 2 * place_);
    }

private:
    Biquad rumble_, hiss_;
    double rate_ = 48000, fall_ = 0, slowFall_ = 1, open_ = 1, close_ = 1, on_ = 0.003, off_ = 0.0015;
    double peak_ = 0, slow_ = 0, low_ = 0, place_ = 0;
    int hold_ = 700, held_ = 0;
    bool isOpen_ = false;
};

} // namespace tkt::tone
