#pragma once
#include "tone/Filters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

/** What Höyry hears: which note is played, or which chord, when a string is struck and when it is let go. */
namespace poljin::steam {

/** Everything slow happens on this beat, about 3000 times a second and counted from reset(), so that blocks don't matter. */
inline int tickSamples (double rate) noexcept { return rate < 70000 ? 16 : rate < 140000 ? 32 : 64; }

inline double smoothstep (double from, double to, double x) noexcept
{
    const double u = std::clamp ((x - from) / (to - from), 0.0, 1.0);
    return u * u * (3 - 2 * u);
}

/** Follows the pitch of a single note, B0 (30 Hz) to 1500 Hz at every sample rate, with McLeod's normalised square difference at 11 or 12 kHz, 250 times a
    second. The middle of what it looks at is 11 to 18 ms old. It also tells a note from a chord, and finds a chord's partials.
    Doubt is settled by likeness to the note before, like in ÄfÄX's src/dsp/WaveMarks.h. */
class Pitch
{
public:
    static constexpr int kPeaks = 8;
    struct Peak { double hz = 0, level = 0; };

    void prepare (double rate)
    {
        every_ = rate < 70000 ? 4 : rate < 140000 ? 8 : 16;
        rate_ = rate / every_;
        longest_ = std::min (kLongest, static_cast<int> (rate_ / kLowest));
        for (std::size_t k = 0; k < 2; ++k) top_[k].c = tkt::tone::lowPass (3200, k == 0 ? 0.541 : 1.307, rate);
        cut_.c = tkt::tone::highPass (25, 0.7, rate);
        for (std::size_t i = 0; i < kFrame; ++i)
        {
            const double t = 2 * tkt::tone::kPi * static_cast<double> (i) / kFrame;
            hann_[i] = static_cast<float> (0.5 - 0.5 * std::cos (t));
            cos_[i] = static_cast<float> (std::cos (t));
            sin_[i] = static_cast<float> (-std::sin (t));
        }
        for (std::size_t i = 0; i < back_.size(); ++i)
        {
            back_[i] = 0;
            for (std::size_t bit = 1, to = back_.size() / 2; to > 0; bit *= 2, to /= 2) if (i & bit) back_[i] |= to;
        }
        reset();
    }
    void reset() noexcept
    {
        cut_.clear();
        for (auto& f : top_) f.clear();
        line_.fill (0);
        at_ = skip_ = hop_ = frames_ = 0;
        forget();
        peaks_.fill ({});
    }
    void forget() noexcept { hz_ = sure_ = 0; clear_ = 0; candidate_ = 0; confirmed_ = above_ = 0; }

    /** One sample of the clean string. True when there is news. */
    bool write (float x, bool sounding) noexcept
    {
        const double y = top_[1] (top_[0] (cut_ (tkt::tone::D2 (x)))).left();
        if (++skip_ < every_) return false;
        skip_ = 0;
        at_ = (at_ + 1) & (kFrame - 1);
        line_[static_cast<std::size_t> (at_)] = static_cast<float> (y);
        if (++hop_ < kHop) return false;
        hop_ = 0;
        if (! sounding)
        {
            if (std::abs (y) < 1e-12) { cut_.clear(); for (auto& f : top_) f.clear(); }
            return false;
        }
        listen();
        if (++frames_ % 10 == 0) look();
        return true;
    }
    /** 0 as long as no note has been found. The last one is kept while a chord or a noise plays. */
    double hz() const noexcept { return hz_; }
    /** Is it one note? 0 or 1, newest answer. */
    bool single() const noexcept { return clear_ > 0; }
    /** How well it repeats itself, 0 to 1. Another string that still rings makes the wave swing about the true pitch, and
        wherever it swings far it repeats itself badly. */
    double sure() const noexcept { return sure_; }
    const std::array<Peak, kPeaks>& peaks() const noexcept { return peaks_; }
    static constexpr double seconds() noexcept { return 0.004; }

private:
    static constexpr int kFrame = 2048, kWindow = 240, kLongest = 400, kShortest = 8, kHop = 48;
    static constexpr double kLowest = 30; // Hz

    void listen() noexcept
    {
        std::array<float, kWindow + kLongest + 2> x;
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = line_[static_cast<std::size_t> ((at_ - static_cast<int> (i)) & (kFrame - 1))];
        std::array<float, kLongest + 2> c {};
        for (std::size_t j = 0; j < kWindow; ++j)
        {
            const float a = x[j];
            const float* b = x.data() + j;
            for (std::size_t lag = 0; lag < c.size(); ++lag) c[lag] += a * b[lag];
        }
        double own = 0;
        for (std::size_t j = 0; j < kWindow; ++j) own += static_cast<double> (x[j]) * static_cast<double> (x[j]);
        double other = own;
        for (std::size_t lag = 0; lag < c.size(); ++lag)
        {
            const double r = own + other;
            const auto from = static_cast<double> (x[lag]), to = static_cast<double> (lag + kWindow < x.size() ? x[lag + kWindow] : 0.0f);
            other += to * to - from * from;
            c[lag] = static_cast<float> (2 * static_cast<double> (c[lag]) / (r + 1e-9));
        }
        const auto isPeak = [&] (int k) { return k >= kShortest && k <= longest_ && c[idx (k)] >= c[idx (k - 1)] && c[idx (k)] > c[idx (k + 1)]; };

        // The first hill after the one around zero that is nearly as high as the highest.
        int start = 1;
        while (start < longest_ && c[idx (start)] > 0.2f) ++start;
        float best = 0;
        for (int k = std::max (start, kShortest); k <= longest_; ++k) if (isPeak (k)) best = std::max (best, c[idx (k)]);
        int chosen = 0;
        for (int k = std::max (start, kShortest); k <= longest_ && chosen == 0; ++k) if (isPeak (k) && c[idx (k)] >= 0.93f * best) chosen = k;
        if (hz_ > 0 && clear_ > 0 && chosen > 0)
        {
            // Stay with the note that is there, unless the shorter answer is as good for a while.
            const int last = static_cast<int> (std::lround (rate_ / hz_)), reach = std::max (1, last / 25);
            for (int k = std::max (kShortest, last - reach); k <= std::min (longest_, last + reach); ++k)
                if (isPeak (k) && c[idx (k)] > 0.88f * best && std::abs (chosen - k) > reach)
                {
                    above_ = c[idx (chosen)] > 0.985f * c[idx (k)] ? above_ + 1 : 0;
                    if (above_ < 5) chosen = k; else above_ = 0;
                    break;
                }
        }
        const double found = chosen > 0 ? rate_ / exact (c, chosen) : 0;
        const bool one = chosen > 0 && best > 0.86f && hasGround (found);
        clear_ = one ? 1 : 0;
        sure_ = one ? smoothstep (0.90, 0.985, static_cast<double> (best)) : 0;
        if (! one) { confirmed_ = 0; candidate_ = 0; return; }
        const auto near = [] (double a, double b) { return a > 0 && b > 0 && std::abs (std::log2 (a / b)) < 0.06; };
        if (near (found, hz_)) { hz_ = found; confirmed_ = 0; candidate_ = 0; return; }
        // Somewhere else: believed when it says so twice.
        confirmed_ = near (found, candidate_) ? confirmed_ + 1 : 1;
        candidate_ = found;
        if (confirmed_ >= 2) { hz_ = found; confirmed_ = 0; }
        else if (hz_ > 0) clear_ = 0;
    }

    static std::size_t idx (int k) noexcept { return static_cast<std::size_t> (k); }
    template <typename C>
    static double top (const C& c, int k) noexcept
    {
        const double a = static_cast<double> (c[idx (k - 1)]), b = static_cast<double> (c[idx (k)]), d = static_cast<double> (c[idx (k + 1)]), bend = a - 2 * b + d;
        return k + (bend < -1e-9 ? std::clamp (0.5 * (a - d) / bend, -0.5, 0.5) : 0.0);
    }
    /** Between the samples: short periods are measured over many of them, up to 9 ms. */
    template <typename C>
    static double exact (const C& c, int k) noexcept
    {
        double period = top (c, k);
        for (int times = 2; times * period < 108; times *= 2)
        {
            const int about = static_cast<int> (std::lround (times * period));
            int best = about;
            for (int j = about - 1; j <= about + 1; ++j) if (c[idx (j)] > c[idx (best)]) best = j;
            period = top (c, best) / times;
        }
        return period;
    }
    /** Two notes repeat after a time that belongs to neither, a ground note that nobody plays. A true one is heard. */
    bool hasGround (double hz) const noexcept
    {
        // Two swings of it, or it can't be told from the partial over it
        constexpr std::size_t harmonics = 6;
        const std::size_t n = static_cast<std::size_t> (std::clamp (2 * rate_ / hz, 440.0, 800.0));
        std::array<float, harmonics> twice, a {}, b {};
        for (std::size_t h = 0; h < harmonics; ++h) twice[h] = static_cast<float> (2 * std::cos (2 * tkt::tone::kPi * static_cast<double> (h + 1) * hz / rate_));
        for (std::size_t i = 0; i < n; ++i)
        {
            const float in = line_[static_cast<std::size_t> ((at_ - static_cast<int> (i)) & (kFrame - 1))] * hann_[i * kFrame / n];
            for (std::size_t h = 0; h < harmonics; ++h)
            {
                const float y = in + twice[h] * a[h] - b[h];
                b[h] = a[h];
                a[h] = y;
            }
        }
        float ground = 0, most = 0;
        for (std::size_t h = 0; h < harmonics; ++h)
        {
            if (static_cast<double> (h + 1) * hz >= 3200) break;
            const float power = a[h] * a[h] + b[h] * b[h] - twice[h] * a[h] * b[h];
            if (h == 0) ground = power;
            most = std::max (most, power);
        }
        return ground > 0.0035f * most; // -24.5 dB
    }

    /** The strongest partials of a chord, from 170 ms, so that two neighbours on the fretboard are told apart. */
    void look() noexcept
    {
        // Two real samples make one complex number, which halves the work.
        constexpr std::size_t half = kFrame / 2;
        std::array<float, half> re, im;
        for (std::size_t i = 0; i < half; ++i)
        {
            const std::size_t to = back_[i], from = static_cast<std::size_t> (at_) + 1 + 2 * i;
            re[to] = line_[from & (kFrame - 1)] * hann_[2 * i];
            im[to] = line_[(from + 1) & (kFrame - 1)] * hann_[2 * i + 1];
        }
        for (std::size_t size = 1; size < half; size *= 2)
            for (std::size_t from = 0; from < half; from += 2 * size)
                for (std::size_t k = 0; k < size; ++k)
                {
                    const std::size_t i = from + k, j = i + size, t = k * (half / size);
                    const float c = cos_[t], d = sin_[t], a = re[j] * c - im[j] * d, b = re[j] * d + im[j] * c;
                    re[j] = re[i] - a;
                    im[j] = im[i] - b;
                    re[i] += a;
                    im[i] += b;
                }
        std::array<float, 560> p;
        p[0] = 0;
        for (std::size_t i = 1; i < p.size(); ++i)
        {
            const float er = 0.5f * (re[i] + re[half - i]), ei = 0.5f * (im[i] - im[half - i]), qr = 0.5f * (im[i] + im[half - i]), qi = 0.5f * (re[half - i] - re[i]);
            const float a = er + qr * cos_[i] - qi * sin_[i], b = ei + qr * sin_[i] + qi * cos_[i];
            p[i] = a * a + b * b + 1e-20f;
        }
        peaks_.fill ({});
        float most = 0;
        for (std::size_t i = 10; i < p.size(); ++i) most = std::max (most, p[i]);
        for (std::size_t i = 11; i + 1 < p.size(); ++i)
        {
            if (p[i] < p[i - 1] || p[i] <= p[i + 1] || p[i] < 0.002f * most) continue;
            const double a = std::log (static_cast<double> (p[i - 1])), b = std::log (static_cast<double> (p[i])), d = std::log (static_cast<double> (p[i + 1]));
            Peak now { (static_cast<double> (i) + std::clamp (0.5 * (a - d) / (a - 2 * b + d - 1e-12), -0.5, 0.5)) * rate_ / kFrame, std::sqrt (static_cast<double> (p[i] / most)) };
            for (auto& q : peaks_) if (now.level > q.level) std::swap (now, q);
        }
    }

    tkt::tone::Biquad cut_;
    std::array<tkt::tone::Biquad, 2> top_;
    std::array<float, kFrame> line_ {}, hann_ {}, cos_ {}, sin_ {};
    std::array<std::size_t, kFrame / 2> back_ {};
    std::array<Peak, kPeaks> peaks_ {};
    double rate_ = 12000, hz_ = 0, sure_ = 0, candidate_ = 0;
    int every_ = 4, longest_ = kLongest, at_ = 0, skip_ = 0, hop_ = 0, frames_ = 0, confirmed_ = 0, clear_ = 0, above_ = 0;
};

/** When a string is struck and when it is let go, from the clean string. */
class Hand
{
public:
    static constexpr double kFloor = 0.00035; // -69 dBFS: under it nobody is playing

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        hold_ = static_cast<int> (0.013 * rate);
        fall_ = std::exp (-1 / (0.008 * rate));
        quick_ = std::exp (-1 / (0.007 * rate));
        edge_ = 1 - std::exp (-2 * tkt::tone::kPi * 2000 / rate);
        soon_ = tkt::tone::perSample (0.020, rate);
        later_ = tkt::tone::perSample (0.120, rate);
        reset();
    }
    void reset() noexcept { level_ = before_ = held_ = sharp_ = sharpBefore_ = 0; under_ = {}; keep_ = low_ = 0; since_ = 1 << 28; down_ = true; struck_ = let_ = maybe_ = false; }

    void write (float x) noexcept
    {
        const double a = std::abs (static_cast<double> (x));
        if (a >= level_) { level_ = a; keep_ = hold_; }
        else if (keep_ > 0) --keep_;
        else level_ *= fall_;
        if (level_ < 1e-7) level_ = 0;
        before_ += (level_ - before_) * soon_;
        held_ += (level_ - held_) * (level_ > held_ ? soon_ : later_);
        if (held_ < 1e-8) held_ = before_ = 0;
        if (since_ < (1 << 28)) ++since_;
        // The pick, or the string on the fret, is heard over 2 kHz.
        under_[0] += (static_cast<double> (x) - under_[0]) * edge_;
        under_[1] += (under_[0] - under_[1]) * edge_;
        const double sharp = std::abs (static_cast<double> (x) - 2 * under_[0] + under_[1]);
        sharp_ = std::max (sharp, sharp_ * quick_);
        sharpBefore_ += (sharp_ - sharpBefore_) * soon_;
        if (sharp_ < 1e-8) sharp_ = sharpBefore_ = 0;
        if (std::abs (under_[0]) + std::abs (under_[1]) < 1e-9) under_ = {};

        // Two strings that beat swell as well, but not at the top. A soft thumb is only loud.
        const double jump = level_ / (before_ + kFloor), click = sharp_ / (sharpBefore_ + 0.02 * before_ + 0.1 * kFloor);
        const bool clear = (jump > 1.5 && click > 1.6) || jump > 2.6 || click > 2.2, faint = click > 1.55 && click > 1.25 * jump;
        if (level_ > 2 * kFloor && (clear || faint) && since_ > 0.045 * rate_)
        {
            since_ = 0;
            low_ = 0;
            down_ = false;
            struck_ = struck_ || clear;
            maybe_ = ! clear;
        }
        else if (maybe_ && clear && level_ > 2 * kFloor && since_ < 0.020 * rate_) { struck_ = true; maybe_ = false; } // it began faintly
        else if (! down_ && since_ > 0.12 * rate_ && level_ < 0.30 * held_ && held_ > kFloor)
        {
            // Beating strings are as quiet, but only for a moment.
            if (++low_ > 0.014 * rate_) { let_ = true; down_ = true; }
        }
        else
        {
            low_ = 0;
            if (down_ && level_ > 0.8 * held_ && level_ > 2 * kFloor && since_ > 0.045 * rate_) down_ = false; // a note that swells
        }
    }
    /** A new note, beyond doubt. sinceStroke() counts from a faint one too: a finger on a fret, or a string struck again softly. */
    bool takeStruck() noexcept { return std::exchange (struck_, false); }
    bool takeLet() noexcept { return std::exchange (let_, false); }
    double level() const noexcept { return level_; }
    /** A string rings and nobody has stopped it. */
    bool ringing() const noexcept { return ! down_ && level_ > 2 * kFloor; }
    double sinceStroke() const noexcept { return since_ / rate_; }

private:
    double rate_ = 48000, fall_ = 0, soon_ = 1, later_ = 1, level_ = 0, before_ = 0, held_ = 0, edge_ = 1, quick_ = 0, sharp_ = 0, sharpBefore_ = 0;
    std::array<double, 2> under_ {};
    int hold_ = 1, keep_ = 0, low_ = 0, since_ = 0;
    bool down_ = true, struck_ = false, let_ = false, maybe_ = false;
};

} // namespace poljin::steam
