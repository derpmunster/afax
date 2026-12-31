#pragma once
#include "Listener.h"

namespace poljin::ear {

/** Strokes on strings that may ring already. steam::Hand hears a single line well, but a string that is plucked under others
    makes the sound no louder. What it always makes is the short noise of the pick over 3 kHz, where ringing strings have little. */
class Strokes
{
public:
    void prepare (double rate) noexcept
    {
        rate_ = rate;
        hand_.prepare (rate);
        high_[0].c = tkt::tone::highPass (3000, 0.54, rate);
        high_[1].c = tkt::tone::highPass (3000, 1.31, rate);
        band_.c = tkt::tone::matchedLowPass (8000, 0.7, rate); // the same band at every rate
        fall_ = std::exp (-1 / (0.005 * rate));
        moment_ = tkt::tone::perSample (0.0012, rate);
        slowly_ = tkt::tone::perSample (0.030, rate);
        veryslowly_ = tkt::tone::perSample (1.5, rate);
        reset();
    }
    void reset() noexcept { hand_.reset(); for (auto& f : high_) f.clear(); band_.clear(); power_ = quick_ = slow_ = floor_ = 0; since_ = apart_ = 1 << 28; struck_ = false; }

    void write (float x) noexcept
    {
        const double y = band_ (tkt::tone::D2 (static_cast<double> (x))).left(), noise = high_[1] (high_[0] (tkt::tone::D2 (y))).left();
        hand_.write (static_cast<float> (y));
        // Its loudness over a moment, not its highest sample: that one hangs on where the samples fall.
        power_ += (noise * noise - power_) * moment_;
        if (power_ < 1e-20) power_ = 0;
        quick_ = std::max (1.6 * std::sqrt (power_), quick_ * fall_);
        // Right after a stroke its own strings still beat.
        const bool pick = quick_ > (since_ < 0.090 * rate_ ? 2.2 : 1.5) * (slow_ + 0.35 * floor_ + 3e-4) && hand_.level() > 2 * steam::Hand::kFloor;
        slow_ += (quick_ - slow_) * slowly_;
        floor_ = std::min (slow_, floor_ + (slow_ - floor_) * veryslowly_); // the hiss of the guitar itself
        if (slow_ < 1e-9) slow_ = quick_ = 0;
        if (since_ < (1 << 28)) ++since_;
        // Once for a strum, however long the pick needs across the strings.
        const bool fresh = pick && apart_ > 0.010 * rate_;
        apart_ = pick ? 0 : std::min (apart_ + 1, 1 << 28);
        if ((hand_.takeStruck() || fresh) && since_ > 0.045 * rate_) { struck_ = true; since_ = 0; }
    }
    bool takeStruck() noexcept { return std::exchange (struck_, false); }
    bool takeLet() noexcept { return hand_.takeLet(); }
    double level() const noexcept { return hand_.level(); }
    /** Somebody plays, and nobody has stopped the strings. */
    bool ringing() const noexcept { return hand_.ringing() || (hand_.level() > 2 * steam::Hand::kFloor && since_ < 0.12 * rate_); }

private:
    steam::Hand hand_;
    std::array<tkt::tone::Biquad, 2> high_;
    tkt::tone::Biquad band_;
    double rate_ = 48000, fall_ = 0, moment_ = 1, slowly_ = 1, veryslowly_ = 1, power_ = 0, quick_ = 0, slow_ = 0, floor_ = 0;
    int since_ = 0, apart_ = 0;
    bool struck_ = false;
};

} // namespace poljin::ear
