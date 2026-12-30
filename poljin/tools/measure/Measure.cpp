#include "Measure.h"
#include "Fft.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace tkt::measure {

using std::numbers::pi;

double powerToDb (double p) noexcept { return p > 0 ? std::max (kFloorDb, 10.0 * std::log10 (p)) : kFloorDb; }
double toDb (double a) noexcept { return powerToDb (a * a); }
double cents (double hz, double reference) noexcept { return 1200.0 * std::log2 (hz / reference); }

double rmsDb (Signal x) noexcept
{
    double sum = 0;
    for (const double v : x) sum += v * v;
    return x.empty() ? kFloorDb : powerToDb (sum / static_cast<double> (x.size()));
}

double samplePeakDb (Signal x) noexcept
{
    double peak = 0;
    for (const double v : x) peak = std::max (peak, std::abs (v));
    return toDb (peak);
}

//==============================================================================
struct Biquad
{
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    double operator() (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// BS.1770 gives coefficients for 48 kHz only. These are the analogue filters behind them, so any
// sample rate works; at 48 kHz they give the numbers in the standard.
static Biquad kShelf (double rate)
{
    const double k = std::tan (pi * 1681.974450955533 / rate), q = 0.7071752369554196;
    const double vh = std::pow (10.0, 3.999843853973347 / 20.0), vb = std::pow (vh, 0.4996667741545416);
    const double a0 = 1 + k / q + k * k;
    return { (vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0,
             2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0 };
}

static Biquad kHighpass (double rate)
{
    const double k = std::tan (pi * 38.13547087602444 / rate), q = 0.5003270373238773;
    const double a0 = 1 + k / q + k * k;
    return { 1, -2, 1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0 };
}

std::optional<double> loudness (std::span<const Signal> channels, double rate)
{
    if (channels.empty()) return {};
    const auto step = static_cast<std::size_t> (std::lround (0.1 * rate));
    const auto steps = channels[0].size() / step;
    if (steps < 4) return {};

    std::vector<double> power (steps, 0.0); // mean square per 100 ms, channels summed
    for (const auto& channel : channels)
    {
        auto shelf = kShelf (rate), highpass = kHighpass (rate);
        for (std::size_t s = 0; s < steps; ++s)
        {
            double sum = 0;
            for (std::size_t i = 0; i < step; ++i)
            {
                const double y = highpass (shelf (channel[s * step + i]));
                sum += y * y;
            }
            power[s] += sum / static_cast<double> (step);
        }
    }

    std::vector<double> blocks;
    for (std::size_t s = 0; s + 4 <= steps; ++s)
        blocks.push_back ((power[s] + power[s + 1] + power[s + 2] + power[s + 3]) / 4);

    const auto level = [] (double p) { return -0.691 + 10.0 * std::log10 (std::max (p, 1e-30)); };
    const auto meanAbove = [&] (double gate) -> std::optional<double>
    {
        double sum = 0;
        int count = 0;
        for (const double p : blocks)
            if (level (p) > gate) { sum += p; ++count; }
        if (count == 0) return {};
        return sum / count;
    };

    const auto first = meanAbove (-70.0);
    if (! first) return {};
    const auto second = meanAbove (std::max (-70.0, level (*first) - 10.0));
    if (! second) return {};
    return level (*second);
}

//==============================================================================
double truePeakDb (Signal x)
{
    // Three interpolated points between every two samples: windowed sinc, 64 taps each.
    constexpr int half = 32;
    static const auto taps = []
    {
        const auto bessel = [] (double v)
        {
            double sum = 1, term = 1;
            for (int k = 1; k < 40; ++k) { term *= (v / (2 * k)) * (v / (2 * k)); sum += term; }
            return sum;
        };
        std::array<std::array<double, 2 * half>, 3> t {};
        for (int phase = 0; phase < 3; ++phase)
        {
            auto& row = t[static_cast<std::size_t> (phase)];
            double sum = 0;
            for (int i = 0; i < 2 * half; ++i)
            {
                const double d = i - (half - 1) - (phase + 1) / 4.0;
                const double w = bessel (8.0 * std::sqrt (std::max (0.0, 1 - (d / half) * (d / half)))) / bessel (8.0);
                row[static_cast<std::size_t> (i)] = std::sin (pi * d) / (pi * d) * w;
                sum += row[static_cast<std::size_t> (i)];
            }
            for (auto& v : row) v /= sum;
        }
        return t;
    }();

    const auto n = static_cast<std::ptrdiff_t> (x.size());
    double peak = 0;
    for (const double v : x) peak = std::max (peak, std::abs (v));

    // Between samples the wave is at most `most` times the largest of the samples around it, so most
    // of a recording cannot hold the peak and is skipped. This changes the time, not the result.
    double most = 0;
    for (const auto& row : taps)
    {
        double sum = 0;
        for (const double v : row) sum += std::abs (v);
        most = std::max (most, sum);
    }
    constexpr std::ptrdiff_t stretch = 64;
    for (std::ptrdiff_t i = -half; i < n + half; ++i)
    {
        if ((i + half) % stretch == 0)
        {
            double around = 0;
            for (auto k = std::max<std::ptrdiff_t> (0, i - half); k < std::min (n, i + stretch + half); ++k)
                around = std::max (around, std::abs (static_cast<double> (x[static_cast<std::size_t> (k)])));
            if (around * most <= peak)
            {
                i += stretch - 1;
                continue;
            }
        }
        const auto from = std::max<std::ptrdiff_t> (0, half - 1 - i), to = std::min<std::ptrdiff_t> (2 * half, n + half - 1 - i);
        for (const auto& row : taps)
        {
            double sum = 0;
            for (auto k = from; k < to; ++k)
                sum += row[static_cast<std::size_t> (k)] * static_cast<double> (x[static_cast<std::size_t> (i - (half - 1) + k)]);
            peak = std::max (peak, std::abs (sum));
        }
    }
    return toDb (peak);
}

//==============================================================================
struct Spectrum { std::vector<double> power; double binHz = 1; };

/** Mean power per bin, so that the sum over all bins is the mean square of the signal. */
static Spectrum powerSpectrum (Signal x, double rate)
{
    // Averaged with a Hann window and half overlap, bins about 0.7 Hz wide so that the lowest bands
    // still hold several.
    const auto n = nextPowerOfTwo (static_cast<std::size_t> (rate * 1.3));
    const auto hop = n / 2;
    std::vector<double> power (n / 2 + 1, 0.0);
    std::vector<std::complex<double>> frame (n);

    // Starting half a window early gives every sample the same total weight.
    for (auto start = -static_cast<std::ptrdiff_t> (hop); start < static_cast<std::ptrdiff_t> (x.size()); start += static_cast<std::ptrdiff_t> (hop))
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto at = start + static_cast<std::ptrdiff_t> (i);
            const double v = at >= 0 && at < static_cast<std::ptrdiff_t> (x.size()) ? static_cast<double> (x[static_cast<std::size_t> (at)]) : 0.0;
            // The square root of a Hann window: its square sums to exactly 1 at half overlap.
            frame[i] = v * std::sin (pi * static_cast<double> (i) / static_cast<double> (n));
        }
        fft (frame);
        for (std::size_t k = 0; k <= n / 2; ++k)
            power[k] += std::norm (frame[k]) * (k == 0 || k == n / 2 ? 1.0 : 2.0);
    }

    const double scale = 1.0 / (static_cast<double> (n) * std::max<double> (1.0, static_cast<double> (x.size())));
    for (auto& p : power) p *= scale;
    return { std::move (power), rate / static_cast<double> (n) };
}

static double powerBetween (const Spectrum& s, double low, double high)
{
    double sum = 0;
    for (auto k = static_cast<std::size_t> (low / s.binHz); k < s.power.size() && (static_cast<double> (k) - 0.5) * s.binHz < high; ++k)
    {
        const double from = std::max (low, (static_cast<double> (k) - 0.5) * s.binHz), to = std::min (high, (static_cast<double> (k) + 0.5) * s.binHz);
        if (to > from) sum += s.power[k] * (to - from) / s.binHz; // a bin on the edge is shared
    }
    return sum;
}

double levelBelow (Signal x, double rate, double hz) { return powerToDb (powerBetween (powerSpectrum (x, rate), 0, hz)); }

std::vector<Band> thirdOctaves (Signal x, double rate)
{
    const auto spectrum = powerSpectrum (x, rate);
    constexpr double nominal[] = { 16, 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250,
                                   1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000 };
    std::vector<Band> out;
    int index = -18;
    for (const double name : nominal)
    {
        const double centre = 1000.0 * std::pow (10.0, index++ / 10.0);
        const double low = centre * std::pow (10.0, -0.05), high = centre * std::pow (10.0, 0.05);
        if (high > rate / 2) break;
        out.push_back ({ name, powerToDb (powerBetween (spectrum, low, high)) });
    }
    return out;
}

double correlation (Signal a, Signal b) { return bestCorrelation (a, b, 0); }

double bestCorrelation (Signal a, Signal b, int reach)
{
    // Both at once through one transform: a is the real part and b the imaginary part.
    const auto n = nextPowerOfTwo (std::max (a.size(), b.size()) + static_cast<std::size_t> (reach) + 1);
    std::vector<std::complex<double>> f (n);
    double aa = 0, bb = 0;
    for (std::size_t i = 0; i < a.size(); ++i) { f[i] += static_cast<double> (a[i]); aa += static_cast<double> (a[i]) * static_cast<double> (a[i]); }
    for (std::size_t i = 0; i < b.size(); ++i) { f[i] += std::complex<double> (0, static_cast<double> (b[i])); bb += static_cast<double> (b[i]) * static_cast<double> (b[i]); }
    if (aa <= 0 || bb <= 0) return 0;

    fft (f);
    std::vector<std::complex<double>> cross (n);
    for (std::size_t k = 0; k < n; ++k)
    {
        const auto u = f[k], v = std::conj (f[(n - k) % n]);
        const auto left = 0.5 * (u + v), right = std::complex<double> (0, -0.5) * (u - v);
        cross[k] = std::conj (left) * right;
    }
    fft (cross, true);

    double best = -1e300;
    for (int lag = -reach; lag <= reach; ++lag)
        best = std::max (best, cross[(n + static_cast<std::size_t> (lag + reach) - static_cast<std::size_t> (reach)) % n].real());
    return best / static_cast<double> (n) / std::sqrt (aa * bb);
}

//==============================================================================
Decay decay (Signal x, double rate, double hz)
{
    Decay d;
    const auto window = static_cast<std::size_t> (std::lround (std::ceil (0.02 * hz - 1e-9) / hz * rate));
    if (window == 0 || x.size() < window) return d;

    std::vector<double> sum (x.size() + 1, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i)
        sum[i + 1] = sum[i] + static_cast<double> (x[i]) * static_cast<double> (x[i]);
    const auto level = [&] (std::size_t start) { return powerToDb ((sum[start + window] - sum[start]) / static_cast<double> (window)); };

    std::size_t best = 0;
    for (std::size_t i = 0; i + window <= x.size(); ++i)
        if (sum[i + window] - sum[i] > sum[best + window] - sum[best])
            best = i;
    d.peakDb = level (best);

    // On a fast decay the level ripples with the phase of the wave, by up to 0.3 dB. So it is only
    // compared at whole periods after the peak, where the phase is the same, and read off between
    // two of those (or just past the last one, if the note ends there).
    const double period = rate / hz;
    const auto after = [&] (double seconds) -> std::optional<double>
    {
        const double wanted = seconds * rate;
        if (d.peakDb <= kFloorDb || static_cast<double> (best) + wanted + 0.5 * static_cast<double> (window) > static_cast<double> (x.size())) return {};
        const auto startAt = [&] (double periods) { return best + static_cast<std::size_t> (std::lround (periods * period)); };
        double k = std::floor (wanted / period);
        if (startAt (k + 1) + window > x.size()) k -= 1;
        if (k < 0 || startAt (k + 1) + window > x.size()) return {};
        const double here = level (startAt (k)), next = level (startAt (k + 1));
        return here + (next - here) * (wanted / period - k) - d.peakDb;
    };
    d.at100ms = after (0.1);
    d.at300ms = after (0.3);
    return d;
}

//==============================================================================
double aliasTestFrequency (double hz, double rate) noexcept
{
    // An odd bin number has no common factor with the length, so every harmonic folds to a bin of its own.
    const auto bin = static_cast<std::size_t> (hz * static_cast<double> (kAliasLength) / rate) | 1u;
    return static_cast<double> (bin) * rate / static_cast<double> (kAliasLength);
}

Aliasing aliasing (Signal x, double rate, double hz)
{
    constexpr auto n = kAliasLength;
    constexpr std::ptrdiff_t guard = 5; // half the width of the window's main lobe, and one more
    std::vector<std::complex<double>> f (n);
    for (std::size_t i = 0; i < n && i < x.size(); ++i)
    {
        const double p = 2 * pi * static_cast<double> (i) / n; // Blackman-Harris, side lobes at -92 dB
        f[i] = static_cast<double> (x[i]) * (0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p)) / 0.35875;
    }
    fft (f);

    const auto toneBin = static_cast<std::size_t> (std::lround (hz * n / rate));
    std::vector<bool> allowed (n / 2 + 1, false);
    for (std::size_t bin = 0; bin <= n / 2; bin += toneBin)
        for (auto k = static_cast<std::ptrdiff_t> (bin) - guard; k <= static_cast<std::ptrdiff_t> (bin) + guard; ++k)
            if (k >= 0 && k <= static_cast<std::ptrdiff_t> (n / 2))
                allowed[static_cast<std::size_t> (k)] = true;

    Aliasing a;
    a.toneHz = hz;
    const auto amplitude = [&] (std::size_t k) { return std::abs (f[k]) * 2 / static_cast<double> (n); };
    const double tone = amplitude (toneBin);
    a.toneDb = toDb (tone);
    if (tone <= 0) return a;

    double total = 0, worst = 0;
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        if (allowed[k]) continue;
        const double v = amplitude (k);
        total += v * v;
        if (v > worst) { worst = v; a.worstHz = static_cast<double> (k) * rate / n; }
    }
    // One sine spreads over several bins; dividing by the window's noise bandwidth undoes that.
    a.totalDb = powerToDb (total / 2.0044 / (tone * tone));
    a.worstDb = toDb (worst / tone);
    return a;
}

} // namespace tkt::measure
