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
        fall_ = std::exp (-1 / (0.005 * rate));
        slowly_ = tkt::tone::perSample (0.030, rate);
        veryslowly_ = tkt::tone::perSample (1.5, rate);
        reset();
    }
    void reset() noexcept { hand_.reset(); for (auto& f : high_) f.clear(); quick_ = slow_ = floor_ = 0; since_ = 1 << 28; struck_ = false; }

    void write (float x) noexcept
    {
        hand_.write (x);
        const double noise = std::abs (high_[1] (high_[0] (tkt::tone::D2 (static_cast<double> (x)))).left());
        quick_ = std::max (noise, quick_ * fall_);
        const bool pick = quick_ > 2 * (slow_ + 0.35 * floor_ + 3e-4) && hand_.level() > 2 * steam::Hand::kFloor;
        slow_ += (quick_ - slow_) * slowly_;
        floor_ = std::min (slow_, floor_ + (slow_ - floor_) * veryslowly_); // the hiss of the guitar itself
        if (slow_ < 1e-9) slow_ = quick_ = 0;
        if (since_ < (1 << 28)) ++since_;
        if ((hand_.takeStruck() || pick) && since_ > 0.045 * rate_) { struck_ = true; since_ = 0; }
    }
    bool takeStruck() noexcept { return std::exchange (struck_, false); }
    bool takeLet() noexcept { return hand_.takeLet(); }
    double level() const noexcept { return hand_.level(); }
    /** Somebody plays, and nobody has stopped the strings. */
    bool ringing() const noexcept { return hand_.ringing() || (hand_.level() > 2 * steam::Hand::kFloor && since_ < 0.12 * rate_); }

private:
    steam::Hand hand_;
    std::array<tkt::tone::Biquad, 2> high_;
    double rate_ = 48000, fall_ = 0, slowly_ = 1, veryslowly_ = 1, quick_ = 0, slow_ = 0, floor_ = 0;
    int since_ = 0;
    bool struck_ = false;
};

} // namespace poljin::ear
