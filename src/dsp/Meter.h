#pragma once

#include <algorithm>
#include <cmath>

namespace afax::dsp
{

/** How the song counts, all in quarter notes, and whether it plays. */
struct Meter
{
    double bar = 4.0;     // how long a bar is
    double beat = 1.0;    // what people nod to: a dotted quarter in 6/8
    double shift = 0.0;   // how far the bar lines lie from where they would be if the song had never changed its time signature
    bool playing = true;  // also when the host doesn't say

    /** `lastBarStart`: where the host says that the bar began, or 0. */
    static Meter from (int numerator, int denominator, double lastBarStart, bool isPlaying) noexcept
    {
        Meter m;
        m.playing = isPlaying;
        if (numerator > 0 && denominator > 0)
        {
            m.beat = 4.0 / denominator * (denominator >= 8 && numerator > 3 && numerator % 3 == 0 ? 3.0 : 1.0);
            m.bar = 4.0 * numerator / denominator;
        }
        m.shift = std::isfinite (lastBarStart) ? lastBarStart - m.bar * std::round (lastBarStart / m.bar) : 0.0;
        return m;
    }

    /** Half a bar in whole beats: two of three or four. */
    double halfBar() const noexcept { return beat * std::max (1.0, std::ceil (0.5 * bar / beat - 1.0e-6)); }
};

} // namespace afax::dsp
