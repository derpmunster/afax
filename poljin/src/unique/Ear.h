#pragma once
#include "Few.h"
#include <algorithm>
#include <cstdint>

/** What Kaamos and Kantele hear: the tones that a chord is made of, and which notes were played. */
namespace poljin::ear {

/** One tone in the sound. */
struct Peak
{
    double hz = 0;
    float size = 0;     ///< of its wave, not rms
    double phase = 0;   ///< turns of the cosine in the middle of the frame
};
struct Note { int midi = 0; float size = 0; double hz = 0; };

/** Which notes make these tones, lowest first, without those that are only another one's overtones. A fifth or a third that
    could be an overtone counts if it is much louder than its neighbors in that row. */
template <std::size_t Most>
int notesOf (const Peak* peaks, int count, std::array<Note, Most>& notes) noexcept
{
    float most = 0;
    for (int i = 0; i < count; ++i) if (peaks[i].hz > 70 && peaks[i].hz < 1400) most = std::max (most, peaks[i].size);
    const auto sizeAt = [&] (double hz)
    {
        float best = 0;
        for (int i = 0; i < count; ++i) if (std::abs (peaks[i].hz / hz - 1) < 0.02) best = std::max (best, peaks[i].size);
        return best;
    };
    int found = 0;
    std::array<double, Most> ground {};
    for (int i = 0; i < count && found < static_cast<int> (Most); ++i) // rising
    {
        const auto& p = peaks[i];
        if (p.hz <= 70 || p.hz >= 1400 || p.size < 0.06f * most) continue;
        bool own = true;
        for (int n = 0; n < found && own; ++n)
        {
            const double base = ground[static_cast<std::size_t> (n)], times = std::round (p.hz / base);
            if (std::abs (p.hz / (times * base) - 1) > 0.02) continue;
            if (times < 2 || times == 2 || times == 4 || times == 8) own = false;
            else own = p.size > 2 * std::max (sizeAt ((times - 1) * base), sizeAt ((times + 1) * base));
        }
        if (! own) continue;
        ground[static_cast<std::size_t> (found)] = p.hz;
        notes[static_cast<std::size_t> (found++)] = { static_cast<int> (std::lround (69 + 12 * std::log2 (p.hz / 440))), p.size, p.hz };
    }
    return found;
}

/** Looks at the last third of a second of two sounds, twelve times a second, and finds their tones. A step of the work is done
    at every call of work(), so that no block has to pay for all of it: an answer is 25 ms old when it is there. */
class Spectrum
{
public:
    static constexpr int kSize = 4096, kMost = 64;
    static constexpr double kSeconds = 1024 / 12000.0; ///< from one answer to the next
    struct Tones
    {
        std::array<Peak, kMost> peaks {};
        int count = 0;
        double power = 0;               ///< of all of them, rms squared
    };

    void prepare (double rate) noexcept { rate_ = rate; hop_ = static_cast<int> (std::lround (kSeconds * rate)); tables_ = &tables(); clear(); }
    void clear() noexcept
    {
        line_.fill ({});
        written_ = 0;
        step_ = kDone;
        answers_ = {};
        middle_ = asked_ = -1;
    }
    void push (float a, float b) noexcept
    {
        line_[static_cast<std::size_t> (written_ & (kLine - 1))] = { a, b };
        if (++written_ == asked_) { end_ = written_; step_ = 0; }
        else if (written_ % hop_ == 0 && (step_ == kDone || end_ != asked_)) { end_ = written_; step_ = 0; }
    }
    /** An answer about the third of a second that ends there, whatever is due then. */
    void ask (std::int64_t end) noexcept { asked_ = end; }
    /** Is the newest answer the one that was asked for? */
    bool answersAsked() const noexcept { return middle_ >= 0 && middle_ == asked_ - kSize / 2; }
    /** How large a tone of the second sound is around a sample, in some 80 ms. It has to be in the last half second. */
    float sizeAt (double hz, std::int64_t middle) const noexcept
    {
        constexpr int n = 960;
        const auto from = middle - n / 2;
        const double w = 2 * tkt::tone::kPi * hz / rate_, slow = 2 * tkt::tone::kPi / n;
        double re = 0, im = 0, c = 1, s = 0, hc = std::cos (0.5 * slow), hs = std::sin (0.5 * slow);
        const double wc = std::cos (w), ws = std::sin (w), sc = std::cos (slow), ss = std::sin (slow);
        for (int i = 0; i < n; ++i)
        {
            const auto at = from + i;
            if (at >= 0 && at < written_ && at >= written_ - kLine)
            {
                const double x = static_cast<double> (line_[static_cast<std::size_t> (at & (kLine - 1))].b) * (0.5 - 0.5 * hc);
                re += x * c;
                im += x * s;
            }
            const double a = c * wc - s * ws, b = hc * sc - hs * ss;
            s = s * wc + c * ws;
            hs = hs * sc + hc * ss;
            c = a;
            hc = b;
        }
        return static_cast<float> (4 * std::sqrt (re * re + im * im) / n);
    }
    std::int64_t written() const noexcept { return written_; }
    /** True when there is a new answer. */
    bool work() noexcept
    {
        if (step_ == kDone) return false;
        const int s = step_++;
        if (s < kLoads) load (s);
        else if (s < kLoads + kStages * kParts) turn ((s - kLoads) / kParts, (s - kLoads) % kParts);
        else if (s < kLoads + kStages * kParts + kSizes) sizes (s - kLoads - kStages * kParts);
        else if (s < kDone - 1) find (static_cast<std::size_t> (s - (kDone - 3)));
        else { answers_ = found_; middle_ = end_ - kSize / 2; return true; }
        return false;
    }
    const Tones& first() const noexcept { return answers_[0]; }
    const Tones& second() const noexcept { return answers_[1]; }
    /** The sample in the middle of what was looked at, counted as written() does. -1 before the first answer. */
    std::int64_t middle() const noexcept { return middle_; }

private:
    struct Two { float a = 0, b = 0; };
    static constexpr int kLine = 8192, kStages = 12, kParts = 4, kLoads = 8, kSizes = 8, kBins = 1640, kDone = kLoads + kStages * kParts + kSizes + 3;
    struct Tables
    {
        std::array<float, kSize> window {};
        std::array<float, kSize / 2> c {}, s {};
        std::array<std::uint16_t, kSize> back {};
    };
    static const Tables& tables()
    {
        static const Tables all = []
        {
            Tables t;
            for (std::size_t i = 0; i < kSize; ++i)
            {
                t.window[i] = static_cast<float> (0.5 - 0.5 * std::cos (2 * tkt::tone::kPi * static_cast<double> (i) / kSize));
                std::size_t r = 0;
                for (int b = 0; b < kStages; ++b) r |= (i >> b & 1u) << (kStages - 1 - b);
                t.back[i] = static_cast<std::uint16_t> (r);
            }
            for (std::size_t i = 0; i < kSize / 2; ++i)
            {
                t.c[i] = static_cast<float> (std::cos (2 * tkt::tone::kPi * static_cast<double> (i) / kSize));
                t.s[i] = static_cast<float> (-std::sin (2 * tkt::tone::kPi * static_cast<double> (i) / kSize));
            }
            return t;
        }();
        return all;
    }

    void load (int part) noexcept
    {
        constexpr int each = kSize / kLoads;
        for (int i = part * each; i < (part + 1) * each; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            const auto& x = line_[static_cast<std::size_t> ((end_ - kSize + i) & (kLine - 1))];
            re_[tables_->back[k]] = x.a * tables_->window[k];
            im_[tables_->back[k]] = x.b * tables_->window[k];
        }
    }
    /** A quarter of a stage of the Fourier transform, radix 2. */
    void turn (int stage, int part) noexcept
    {
        const int half = 1 << stage, stride = kSize / 2 / half, each = kSize / 2 / kParts;
        for (int b = part * each; b < (part + 1) * each;)
        {
            const int k = b & (half - 1), run = std::min (half - k, (part + 1) * each - b);
            const auto top = static_cast<std::size_t> ((b >> stage << (stage + 1)) + k), low = top + static_cast<std::size_t> (half);
            for (int i = 0; i < run; ++i)
            {
                const auto t = static_cast<std::size_t> ((k + i) * stride), p = top + static_cast<std::size_t> (i), q = low + static_cast<std::size_t> (i);
                const float x = re_[q] * tables_->c[t] - im_[q] * tables_->s[t], y = re_[q] * tables_->s[t] + im_[q] * tables_->c[t];
                re_[q] = re_[p] - x;
                im_[q] = im_[p] - y;
                re_[p] += x;
                im_[p] += y;
            }
            b += run;
        }
    }
    /** Of the first sound or the second: both went through one transform. Times two. */
    Two bin (std::size_t which, int k) const noexcept
    {
        const auto p = static_cast<std::size_t> (k), q = static_cast<std::size_t> (kSize - k);
        return which == 0 ? Two { re_[p] + re_[q], im_[p] - im_[q] } : Two { im_[p] + im_[q], re_[q] - re_[p] };
    }
    void sizes (int part) noexcept
    {
        constexpr int each = kBins / kSizes;
        for (int k = std::max (1, part * each); k < (part + 1) * each; ++k)
            for (std::size_t w = 0; w < 2; ++w) { const auto z = bin (w, k); size_[w][static_cast<std::size_t> (k)] = std::sqrt (z.a * z.a + z.b * z.b); }
    }
    void find (std::size_t w) noexcept
    {
        const auto& m = size_[w];
        auto& out = found_[w];
        out.count = 0;
        out.power = 0;
        const int from = std::max (9, static_cast<int> (55 * kSize / rate_)), to = std::min (kBins - 9, static_cast<int> (4350 * kSize / rate_));
        float most = 0;
        for (int k = from; k < to; ++k) most = std::max (most, m[static_cast<std::size_t> (k)]);
        if (! (most > 1e-3f)) return; // -120 dBFS
        const float least = 0.0012f * most;
        std::array<int, 256> at;
        std::size_t count = 0;
        for (int k = from; k < to && count < at.size(); ++k)
        {
            const float* x = &m[static_cast<std::size_t> (k)];
            if (x[0] < least || x[0] < x[-1] || x[0] <= x[1]) continue;
            // The window's own ripples around a louder tone
            static constexpr std::array<float, 7> ripple { 0, 0.5f, 0.045f, 0.018f, 0.009f, 0.005f, 0.003f };
            bool true_ = true;
            for (int d = 2; d < 7 && true_; ++d) true_ = x[0] > ripple[static_cast<std::size_t> (d)] * std::max (x[-d], x[d]);
            if (true_) at[count++] = k;
        }
        if (count > kMost)
        {
            std::nth_element (at.begin(), at.begin() + kMost, at.begin() + static_cast<std::ptrdiff_t> (count), [&] (int a, int b) { const float x = m[static_cast<std::size_t> (a)], y = m[static_cast<std::size_t> (b)]; return x != y ? x > y : a < b; });
            count = kMost;
            std::sort (at.begin(), at.begin() + kMost);
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            // For a steady tone the two highest bins under this window say exactly where between them it is.
            const int k = at[i];
            const float* x = &m[static_cast<std::size_t> (k)];
            const int side = x[1] > x[-1] ? 1 : -1;
            const double r = static_cast<double> (x[side] / x[0]), by = std::clamp ((2 * r - 1) / (r + 1), 0.0, 0.5);
            const double u = tkt::tone::kPi * by, shape = by < 1e-6 ? 1 : std::sin (u) / u / (1 - by * by);
            const auto z = bin (w, k);
            auto& p = out.peaks[i];
            p.hz = (k + side * by) * rate_ / kSize;
            p.size = static_cast<float> (static_cast<double> (x[0]) * 2 / kSize / shape); // the sum of the window is half its length, a wave is two halves, and bin() gives twice
            p.phase = std::atan2 (static_cast<double> (z.b), static_cast<double> (z.a)) / (2 * tkt::tone::kPi) + (k % 2 == 0 ? 0.0 : 0.5);
            out.power += 0.5 * static_cast<double> (p.size) * static_cast<double> (p.size);
        }
        out.count = static_cast<int> (count);
    }

    const Tables* tables_ = &tables();
    std::array<Two, kLine> line_ {};
    std::array<float, kSize> re_ {}, im_ {};
    std::array<std::array<float, kBins + 8>, 2> size_ {};
    std::array<Tones, 2> found_ {}, answers_ {};
    std::int64_t written_ = 0, end_ = 0, middle_ = -1, asked_ = -1;
    double rate_ = 12000;
    int step_ = kDone, hop_ = 1024;
};

} // namespace poljin::ear
