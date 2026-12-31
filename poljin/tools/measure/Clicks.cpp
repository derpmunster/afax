#include "Measure.h"
#include <algorithm>
#include <cmath>

namespace tkt::measure {

// A jump in a wave has energy up to the highest frequency and lasts one sample. The fourth difference
// makes it 1000 times louder against a 1 kHz wave, and then two questions decide:
//   1. Does it stand alone? The noise of a hard pick is as sharp, but goes on for milliseconds.
//   2. Is it a jump, or only a corner? When a pick lets go, the string sets off at full speed from one
//      sample to the next. The value goes on smoothly and only the slope breaks. That is how a pluck
//      sounds. The second difference tells them apart: a corner gives one spike in it, and a jump gives
//      two of opposite sign.
//
// What it cannot hear: a jump much smaller than the hiss or distortion around it, or than a corner at
// the same place, and one within 4 ms of a hard pick attack, before or after. An ear hardly hears
// those either.
std::vector<Click> clicks (Signal x, double rate)
{
    constexpr double threshold = 9.0;     // times the RMS of the sharper side, 19 dB
    const auto n = static_cast<std::ptrdiff_t> (x.size());
    if (n < 16) return {};

    const auto at = [&] (std::ptrdiff_t i) { return i >= 0 && i < n ? static_cast<double> (x[static_cast<std::size_t> (i)]) : 0.0; };
    std::vector<double> d (x.size()), sum (x.size() + 1, 0.0);
    for (std::ptrdiff_t i = 0; i < n; ++i)
    {
        // Centred, so that a break and its answer lie at the same place. The very start and end of
        // the signal are not breaks in it.
        d[static_cast<std::size_t> (i)] = i < 2 || i >= n - 2 ? 0.0 : at (i - 2) - 4 * at (i - 1) + 6 * at (i) - 4 * at (i + 1) + at (i + 2);
        sum[static_cast<std::size_t> (i) + 1] = sum[static_cast<std::size_t> (i)] + d[static_cast<std::size_t> (i)] * d[static_cast<std::size_t> (i)];
    }

    const auto rms = [&] (std::ptrdiff_t from, std::ptrdiff_t to)
    {
        from = std::clamp<std::ptrdiff_t> (from, 0, n);
        to = std::clamp<std::ptrdiff_t> (to, 0, n);
        return to > from ? std::sqrt (std::max (0.0, sum[static_cast<std::size_t> (to)] - sum[static_cast<std::size_t> (from)]) / static_cast<double> (to - from)) : 0.0;
    };

    // Not worth reporting: 60 dB under the loudest sample, or under -80 dBFS.
    double peak = 0;
    for (const double v : x) peak = std::max (peak, std::abs (v));
    const double smallest = std::max (1.0e-4, 1.0e-3 * peak);

    const auto near = static_cast<std::ptrdiff_t> (0.001 * rate), far = static_cast<std::ptrdiff_t> (0.004 * rate);
    std::vector<Click> out;
    for (std::ptrdiff_t i = 2; i < n - 2; ++i)
    {
        const double size = std::abs (d[static_cast<std::size_t> (i)]);
        if (size < 3 * smallest) continue;       // a jump of h gives a fourth difference of 3 h
        constexpr std::ptrdiff_t own = 5;        // samples that belong to the break itself
        const double around = std::max ({ rms (i - own - near, i - own), rms (i + own, i + own + near), rms (i - own - far, i - own), rms (i + own, i + own + far) });
        if (size < threshold * around) continue;

        // The second difference around i, without the slow part that the wave itself has there.
        const auto second = [&] (std::ptrdiff_t k) { return at (k - 1) - 2 * at (k) + at (k + 1); };
        const double slowBefore = second (i - 4), slowAfter = second (i + 4);
        double jump = 0, last = 0;
        for (std::ptrdiff_t k = -3; k <= 3; ++k)
        {
            const double v = second (i + k) - (slowBefore + (slowAfter - slowBefore) * static_cast<double> (k + 4) / 8);
            if (v * last < 0) jump = std::max (jump, std::min (std::abs (v), std::abs (last)));
            last = v;
        }
        if (jump < smallest || jump < size / 5) continue; // a jump reaches size / 3, a stray sample size / 4, corners stay under size / 7

        const Click click { static_cast<double> (i) / rate, toDb (size / std::max (around, 1e-9)), toDb (jump) };
        if (! out.empty() && click.seconds - out.back().seconds < 0.002)
        {
            if (click.stepDb > out.back().stepDb) out.back() = click; // two sides of the same break
        }
        else
            out.push_back (click);
    }
    return out;
}

} // namespace tkt::measure
