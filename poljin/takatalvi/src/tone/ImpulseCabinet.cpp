// Copied from github.com/derpmunster/takatalvi, core/src/tone/ImpulseCabinet.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Convolver.h"
#include "Filters.h"
#include <tkt/Models.h>
#include <limits>

namespace tkt {
using namespace tone;

namespace {

using Channel = std::vector<double>;

constexpr double kLongestSeconds = 0.2;

/** What the driven guitar amps give, as the ear weighs it (ITU-R BS.1770), dB per hertz in third octaves from 40 Hz
    up: measured over four riffs at the defaults, the industrial amp counted four times and the crunch and the modern
    one once. */
constexpr std::array<double, 25> kRiff { -11.7, -9.6, -5.1, -8.5, -4.2, -3.0, -1.0, 0.0, -0.6, -2.9, -5.7, -5.8, -7.2,
                                         -9.7, -9.0, -12.4, -13.5, -11.9, -13.0, -13.9, -19.5, -23.9, -28.5, -32.8, -37.8 };
/** Loudness of such a riff through the modelled closed cabinet against the riff itself, dB. */
constexpr double kModelled = 4.33;

/** What a file or a broken program may hold: no NaN, and nothing so large that no recording has it. */
double clean (float x) noexcept { return std::isfinite (x) && std::abs (x) < 1.0e8f ? static_cast<double> (x) : 0.0; }

/** Turned to another rate with a Kaiser-windowed sinc. The sum of all taps stays as it is. */
Channel turned (const Channel& in, double from, double to)
{
    if (from == to || in.empty()) return in;
    const auto bessel = [] (double x) { double sum = 1, term = 1; for (int k = 1; k < 40; ++k) { term *= x / (2 * k) * x / (2 * k); sum += term; } return sum; };
    const double cut = std::min (1.0, to / from), reach = 24 / cut, beta = 9, top = bessel (beta);
    Channel out (static_cast<std::size_t> (std::ceil (static_cast<double> (in.size()) * to / from)), 0.0);
    for (std::size_t m = 0; m < out.size(); ++m)
    {
        const double t = static_cast<double> (m) * from / to;
        const auto first = static_cast<std::size_t> (std::max (0.0, std::ceil (t - reach)));
        const auto last = std::min (in.size(), static_cast<std::size_t> (t + reach) + 1);
        double sum = 0;
        for (auto i = first; i < last; ++i)
        {
            const double d = t - static_cast<double> (i), u = d / reach, a = kPi * cut * d;
            sum += in[i] * (std::abs (a) < 1.0e-9 ? 1.0 : std::sin (a) / a) * bessel (beta * std::sqrt (std::max (0.0, 1 - u * u))) / top;
        }
        out[m] = sum * cut * from / to;
    }
    return out;
}

/** How loud a riff is through this impulse against the riff itself, as a gain. */
double loudness (const Channel& l, const Channel& r, double rate)
{
    std::size_t n = 1024;
    while (n < 2 * l.size() || static_cast<double> (n) < rate / 8) n *= 2;
    Fourier fourier;
    fourier.prepare (n);
    Spectrum s;
    s.resize (n);
    for (std::size_t i = 0; i < l.size(); ++i) { s.re()[i] = static_cast<float> (l[i]); s.im()[i] = static_cast<float> (r.empty() ? l[i] : r[i]); }
    fourier.there (s);

    double sum = 0, all = 0;
    for (std::size_t k = 1; k < n; ++k)
    {
        const double hz = static_cast<double> (std::min (k, n - k)) * rate / static_cast<double> (n), place = 3 * std::log2 (hz / 40);
        if (place < 0 || place >= static_cast<double> (kRiff.size() - 1)) continue;
        const auto i = static_cast<std::size_t> (place);
        const double part = place - static_cast<double> (i), weight = std::pow (10.0, (kRiff[i] + (kRiff[i + 1] - kRiff[i]) * part) / 10);
        const auto at = fourier.place (k);
        const double re = static_cast<double> (s.re()[at]), im = static_cast<double> (s.im()[at]);
        sum += weight * (re * re + im * im) / 2; // over both signs of k this is the mean of left and right
        all += weight;
    }
    return std::sqrt (sum / all);
}

/** The user's own cabinet. A silent recording is a wire. */
class ImpulseCabinet final : public Processor
{
public:
    explicit ImpulseCabinet (const Impulse& from)
    {
        rate_ = std::isfinite (from.rate) && from.rate >= 1000 && from.rate <= 1.0e6 ? from.rate : 48000.0;
        const auto length = std::max (from.l.size(), from.r.size());
        const auto read = [&] (const std::vector<float>& x)
        {
            Channel y (length, 0.0);
            std::transform (x.begin(), x.end(), y.begin(), clean);
            return y;
        };
        const bool two = ! from.l.empty() && ! from.r.empty();
        l_ = read (from.l.empty() ? from.r : from.l);
        if (two) r_ = read (from.r);
        trim();
        if (l_.empty()) return;
        const double gain = fromDb (kModelled) / std::max (loudness (l_, r_, rate_), 0.01);
        for (auto* side : { &l_, &r_ }) for (auto& x : *side) x *= gain;
    }

    void prepare (double sampleRate, int) override { convolver_.prepare (turned (l_, rate_, sampleRate), turned (r_, rate_, sampleRate)); }
    void reset() noexcept override { convolver_.clear(); }
    void setParam (int, float) noexcept override {}
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const D2 x (tame (l[i]), tame (r[i])), y = l_.empty() ? x : convolver_ (x);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    double size (std::size_t i) const noexcept { return std::max (std::abs (l_[i]), r_.empty() ? 0.0 : std::abs (r_[i])); }

    /** The highest sample becomes 1. Off goes what lies in front of the first sample over -50 dB, what comes after
        200 ms, softly, and the end that is 100 dB under the whole. */
    void trim()
    {
        double top = 0;
        for (std::size_t i = 0; i < l_.size(); ++i) top = std::max (top, size (i));
        if (top <= 0) { l_.clear(); r_.clear(); return; }

        std::size_t first = 0;
        while (size (first) < 0.00316 * top) ++first;
        const auto longest = static_cast<std::size_t> (kLongestSeconds * rate_);
        const bool cut = l_.size() - first > longest;
        const auto count = std::min (longest, l_.size() - first), soft = count / 10;

        double all = 0;
        for (auto* side : { &l_, &r_ })
        {
            if (side->empty()) continue;
            side->erase (side->begin(), side->begin() + static_cast<std::ptrdiff_t> (first));
            side->resize (count);
            for (std::size_t i = 0; i < count; ++i)
            {
                auto& x = (*side)[i];
                x /= top;
                if (cut && i + soft > count) x *= 0.5 - 0.5 * std::cos (kPi * static_cast<double> (count - i) / static_cast<double> (soft));
                all += x * x;
            }
        }
        double end = 0;
        auto last = count;
        for (; last > 1; --last)
        {
            const double x = l_[last - 1], y = r_.empty() ? 0.0 : r_[last - 1];
            end += x * x + y * y;
            if (end > 1.0e-10 * all) break;
        }
        l_.resize (last);
        if (! r_.empty()) r_.resize (last);
    }

    double rate_ = 48000;
    Channel l_, r_;
    Convolver convolver_;
};

} // namespace

std::unique_ptr<Processor> makeImpulseCabinet (const Impulse& i) { return std::make_unique<ImpulseCabinet> (i); }

} // namespace tkt
