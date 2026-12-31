#include "Fft.h"
#include "Measure.h"
#include <algorithm>
#include <cmath>

namespace tkt::measure {

// Normalised autocorrelation (McLeod and Wyvill's NSDF). It is exactly 1 at every multiple of the
// period of a repeating signal, whatever its harmonics, so two or three periods of a 23 Hz note are
// enough. A short decaying note would pull the peak off by a few cents, so the decay is undone first.
std::optional<double> pitch (Signal input, double rate)
{
    constexpr double lowest = 20.0, highest = 1500.0;
    const auto n = input.size();
    if (static_cast<double> (n) < 2.5 * rate / highest || n < 32) return {};

    double mean = 0;
    for (const double v : input) mean += v;
    mean /= static_cast<double> (n);

    std::vector<double> x (n);
    double first = 0, second = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        x[i] = static_cast<double> (input[i]) - mean;
        (i < n / 2 ? first : second) += x[i] * x[i];
    }
    if (first <= 1e-18 * static_cast<double> (n) || second <= 0) return {};

    const double perSample = std::clamp (std::log (first / second) / static_cast<double> (n), -20.0 / static_cast<double> (n), 20.0 / static_cast<double> (n));
    for (std::size_t i = 0; i < n; ++i)
        x[i] *= std::exp (perSample * static_cast<double> (i));

    std::vector<std::complex<double>> f (nextPowerOfTwo (2 * n));
    std::copy (x.begin(), x.end(), f.begin());
    fft (f);
    for (auto& v : f) v = std::norm (v);
    fft (f, true);

    const auto maxLag = std::min (n - 2, static_cast<std::size_t> (static_cast<double> (n) * 0.8));
    std::vector<double> nsdf (maxLag + 1);
    double energy = 0;
    for (const double v : x) energy += 2 * v * v;
    for (std::size_t lag = 0; lag <= maxLag; ++lag)
    {
        nsdf[lag] = energy > 0 ? 2 * f[lag].real() / static_cast<double> (f.size()) / energy : 0;
        energy -= x[lag] * x[lag] + x[n - 1 - lag] * x[n - 1 - lag];
    }

    // Highest point of every hump above zero, after the first dip below it.
    std::vector<std::size_t> humps;
    std::size_t lag = 0;
    const auto longest = std::min (maxLag, static_cast<std::size_t> (rate / lowest) + 1);
    while (lag < longest && nsdf[lag] > 0) ++lag;
    for (bool inside = false; lag < longest; ++lag)
    {
        if (nsdf[lag] <= 0) { inside = false; continue; }
        if (! inside) { humps.push_back (lag); inside = true; }
        else if (nsdf[lag] > nsdf[humps.back()]) humps.back() = lag;
    }

    double best = 0;
    for (const auto h : humps)
        if (h < longest - 1) best = std::max (best, nsdf[h]);
    if (best < 0.5) return {}; // noise, or several notes at once

    std::size_t period = 0;
    for (const auto h : humps)
        if (nsdf[h] >= 0.93 * best && static_cast<double> (h) >= rate / highest && h < longest - 1) { period = h; break; }
    if (period == 0 || static_cast<double> (n) < 2.5 * static_cast<double> (period)) return {};

    const auto refine = [&] (std::size_t centre)
    {
        const double a = nsdf[centre - 1], b = nsdf[centre], c = nsdf[centre + 1], bend = a - 2 * b + c;
        return static_cast<double> (centre) + (bend < 0 ? std::clamp (0.5 * (a - c) / bend, -0.5, 0.5) : 0.0);
    };
    const auto climb = [&] (std::size_t at, std::size_t reach)
    {
        const auto from = std::max<std::size_t> (1, at - std::min (at, reach)), to = std::min (maxLag - 1, at + reach);
        for (auto k = from; k <= to; ++k)
            if (nsdf[k] > nsdf[at]) at = k;
        return at;
    };

    // The same peak several periods later gives a finer answer, as long as it is still as clear.
    double estimate = refine (climb (period, 2));
    for (int multiple = 2;; multiple *= 2)
    {
        const double target = estimate * multiple;
        if (target > 0.6 * static_cast<double> (n) || target + 4 > static_cast<double> (maxLag)) break;
        const auto at = climb (static_cast<std::size_t> (std::lround (target)), std::max<std::size_t> (2, static_cast<std::size_t> (estimate * 0.02)));
        if (nsdf[at] < 0.9 * best) break;
        estimate = refine (at) / multiple;
    }

    const double hz = rate / estimate;
    if (hz < lowest || hz > highest) return {};
    return hz;
}

} // namespace tkt::measure
