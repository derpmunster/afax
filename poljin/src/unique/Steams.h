#pragma once
#include "Listener.h"
#include <tkt/Rng.h>

/** Three ways to make steam out of a note. Each gives about 1 rms while it is played; how loud it is heard is settled outside. */
namespace poljin::steam {

struct Note
{
    double hz = 220;          ///< the note, gliding with a bend
    double single = 0;        ///< 1 for one note, 0 for a chord, and between them for a moment
    double pressure = 0;
    double tone = 0.5;
    const std::array<Pitch::Peak, Pitch::kPeaks>* chord = nullptr;
};

/** The colour of the steam, the same for all three: how strong it is at a frequency. */
struct Colour
{
    double low = 500, high = 6000;
    static Colour of (double tone, double pressure) noexcept { return { 260 * std::exp2 (2.0 * tone), 2200 * std::exp2 (2.4 * tone + 0.5 * pressure) }; }
    double at (double hz) const noexcept
    {
        const double a = hz / low, b = hz / high, c = hz / 13500 * (hz / 13500), top = c * c * c;
        return a * a / (1 + a * a) / (1 + b * b) / (1 + top * top); // as dark at the top at 44.1 kHz as at 192
    }
};

/** Noise that only moves slowly, drawn once a tick and joined by straight lines: two poles at `hz`, 1 rms. A tone that is
    multiplied with it becomes a band of noise that is that wide to each side. Its rms is 1. */
struct Slow
{
    double a = 0, gain = 0, one = 0, two = 0;
    void set (double hz, double ticksPerSecond) noexcept
    {
        const double x = 2 * tkt::tone::kPi * std::min (hz / ticksPerSecond, 0.2);
        a = 12 * x / (12 + 6 * x + x * x); // 1 - exp (-x), near enough
        const double q = (1 - a) * (1 - a), rest = 1 - q;
        gain = std::sqrt (3 * rest * rest * rest / (1 + q)) / (a * a);
    }
    double next (tkt::Rng& rng) noexcept
    {
        one += (static_cast<double> (rng.bipolar()) - one) * a;
        two += (one - two) * a;
        return two * gain;
    }
};

/** Half the width of the noise around a partial, so that most of it lies within 30 cents. */
inline constexpr double kNarrow = 0.0088;

//==============================================================================
/** A. Reeds: a reed for every harmonic of the note that is found, and each sings noise of its own, narrow enough to have a
    pitch. How strong a reed is follows how strong the string's own harmonic is. High up, where the ear no longer tells
    harmonics apart, the reeds stand wider and grow together. For a chord there are reeds at its partials and their harmonics. */
class Reeds
{
public:
    void prepare (double rate, int tick) noexcept { rate_ = rate; tick_ = tick; }
    void clear() noexcept { note_ = {}; chord_ = {}; slots_ = {}; rng_.reset (11, 1); }

    void onTick (const Note& n) noexcept
    {
        const double ticks = rate_ / tick_, follow = tkt::tone::perSample (0.015, ticks);
        const auto colour = Colour::of (n.tone, n.pressure);
        if (n.single > 0 || note_.on)
        {
            Choir& c = note_;
            c.phase[0] = wrapped (c.phase[0] + c.speed[0] * tick_);
            c.speed[0] = 2 * tkt::tone::kPi * n.hz / rate_;
            C z = turn (c.phase[0]), w = turn (c.speed[0]);
            std::array<C, 17> zs, ws;
            zs[0] = ws[0] = { 1, 0 };
            for (std::size_t k = 1; k < 17; ++k) { zs[k] = times (zs[k - 1], z); ws[k] = times (ws[k - 1], w); }
            z = w = { 1, 0 };
            int before = 0;
            for (std::size_t i = 0; i < kReeds; ++i)
            {
                const int k = kNumber[i], step = k - before;
                z = times (z, zs[static_cast<std::size_t> (step)]);
                w = times (w, ws[static_cast<std::size_t> (step)]);
                before = k;
                c.zr[i] = z.r; c.zi[i] = z.i; c.wr[i] = w.r; c.wi[i] = w.i;
                const double hz = k * n.hz;
                c.hz[i] = hz;
                c.width[i] = std::max ({ 2.5, kNarrow * hz, step > 1 ? 0.4 * step * n.hz : 0.0 });
                c.want[i] = std::sqrt (static_cast<double> (step)); // it stands for so many
            }
            finish (c, colour, follow, ticks, n.single);
        }
        if (n.single < 1 || chord_.on)
        {
            Choir& c = chord_;
            fill (n, ticks);
            for (std::size_t s = 0; s < Pitch::kPeaks; ++s)
            {
                c.phase[s] = wrapped (c.phase[s] + c.speed[s] * tick_);
                c.speed[s] = 2 * tkt::tone::kPi * slots_[s].hz / rate_;
                const C z = turn (c.phase[s]), w = turn (c.speed[s]);
                C zk { 1, 0 }, wk { 1, 0 };
                int k = 0;
                for (std::size_t j = 0; j < 5; ++j)
                {
                    const std::size_t i = s * 5 + j;
                    for (; k < kOver[j]; ++k) { zk = times (zk, z); wk = times (wk, w); }
                    c.zr[i] = zk.r; c.zi[i] = zk.i; c.wr[i] = wk.r; c.wi[i] = wk.i;
                    c.hz[i] = k * slots_[s].hz;
                    c.width[i] = std::max (2.5, kNarrow * c.hz[i]);
                    c.want[i] = slots_[s].now / std::sqrt (static_cast<double> (k));
                }
            }
            finish (c, colour, follow, ticks, std::sqrt (1 - n.single * n.single));
        }
    }
    float next (float x) noexcept
    {
        float y = 0;
        if (note_.on) y += note_.next (x);
        if (chord_.on) y += chord_.next (x);
        return y;
    }

private:
    static constexpr std::size_t kReeds = 40;
    static constexpr std::array<int, kReeds> kNumber { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                                                       27, 30, 34, 38, 43, 48, 54, 60, 67, 75, 84, 94, 105, 118, 132, 148 };
    static constexpr std::array<int, 5> kOver { 1, 2, 3, 4, 6 };
    struct C { float r, i; };
    static C times (C a, C b) noexcept { return { a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r }; }
    static C turn (double a) noexcept { return { static_cast<float> (std::cos (a)), static_cast<float> (std::sin (a)) }; }
    static double wrapped (double p) noexcept { constexpr double all = 2 * tkt::tone::kPi; return p - all * std::floor (p / all); }

    struct Choir
    {
        std::array<float, kReeds> zr {}, zi {}, wr {}, wi {}, ar {}, ai {}, dr {}, di {}, hr {}, hi {};
        std::array<double, kReeds> hz {}, width {}, want {}, shape {}, heardR {}, heardI {}, toR {}, toI {};
        std::array<Slow, kReeds> r {}, i {};
        std::array<double, Pitch::kPeaks> phase {}, speed {};
        std::size_t turn = 0;
        bool on = false;

        float next (float x) noexcept
        {
            std::array<float, 8> sum {};
            for (std::size_t from = 0; from < kReeds; from += 8)
                for (std::size_t j = 0; j < 8; ++j)
                {
                    const std::size_t k = from + j;
                    const float a = zr[k], b = zi[k];
                    sum[j] += a * ar[k] - b * ai[k];
                    ar[k] += dr[k];
                    ai[k] += di[k];
                    hr[k] += a * x;
                    hi[k] -= b * x;
                    zr[k] = a * wr[k] - b * wi[k];
                    zi[k] = a * wi[k] + b * wr[k];
                }
            return sum[0] + sum[1] + sum[2] + sum[3] + sum[4] + sum[5] + sum[6] + sum[7];
        }
    };

    /** How strong each reed is, and its next piece of noise. */
    void finish (Choir& c, const Colour& colour, double follow, double ticks, double share) noexcept
    {
        double most = 1e-12, all = 1e-12;
        for (std::size_t i = 0; i < kReeds; ++i)
        {
            c.heardR[i] += (static_cast<double> (c.hr[i]) - c.heardR[i]) * follow;
            c.heardI[i] += (static_cast<double> (c.hi[i]) - c.heardI[i]) * follow;
            c.hr[i] = c.hi[i] = 0;
            most = std::max (most, c.heardR[i] * c.heardR[i] + c.heardI[i] * c.heardI[i]);
        }
        // How a reed is tuned moves slowly, so a quarter of them is enough at a time.
        for (std::size_t i = c.on ? c.turn : 0; i < kReeds; i += c.on ? 4 : 1)
        {
            // The string's own balance, evened out a lot: 40 dB softer in the string is 12 dB softer here.
            const double heard = c.heardR[i] * c.heardR[i] + c.heardI[i] * c.heardI[i];
            c.shape[i] = c.hz[i] > 0.45 * rate_ ? 0 : colour.at (c.hz[i]) * std::pow (heard / most + 1e-6, 0.15);
            c.r[i].set (c.width[i], ticks);
            c.i[i].a = c.r[i].a;
            c.i[i].gain = c.r[i].gain;
        }
        c.turn = (c.turn + 1) % 4;
        for (std::size_t i = 0; i < kReeds; ++i)
        {
            c.want[i] *= c.shape[i];
            all += c.want[i] * c.want[i];
        }
        const double level = share / std::sqrt (all);
        for (std::size_t i = 0; i < kReeds; ++i)
        {
            c.ar[i] = static_cast<float> (c.toR[i]);
            c.ai[i] = static_cast<float> (c.toI[i]);
            c.toR[i] = c.r[i].next (rng_) * c.want[i] * level;
            c.toI[i] = c.i[i].next (rng_) * c.want[i] * level;
            c.dr[i] = static_cast<float> ((c.toR[i] - static_cast<double> (c.ar[i])) / tick_);
            c.di[i] = static_cast<float> ((c.toI[i] - static_cast<double> (c.ai[i])) / tick_);
        }
        const bool was = c.on;
        c.on = share > 0;
        if (was && ! c.on) { const auto phase = c.phase; c = {}; c.phase = phase; }
    }

public:
    /** Which partials of the chord have a place. One that is gone fades before its place is given away, so nothing jumps. */
    struct Slot
    {
        double hz = 200, now = 0, to = 0, aim = 200;
        void step (double ticks) noexcept
        {
            now += (to - now) * tkt::tone::perSample (to > now ? 0.030 : 0.020, ticks);
            if (now < 1e-4 && to <= 0) now = 0;
            hz += (aim - hz) * tkt::tone::perSample (0.020, ticks);
        }
    };
    using Slots = std::array<Slot, Pitch::kPeaks>;
    static void place (Slots& slots, const Note& n, double ticks) noexcept
    {
        std::array<bool, Pitch::kPeaks> used {};
        for (auto& s : slots)
        {
            s.to = 0;
            if (s.now <= 0) continue;
            for (std::size_t k = 0; k < Pitch::kPeaks; ++k)
                if (const auto& p = (*n.chord)[k]; ! used[k] && p.level > 0 && std::abs (p.hz / s.aim - 1) < 0.025)
                {
                    used[k] = true;
                    s.to = std::sqrt (p.level);
                    s.aim = p.hz;
                    break;
                }
        }
        for (std::size_t k = 0; k < Pitch::kPeaks; ++k)
            if (const auto& p = (*n.chord)[k]; ! used[k] && p.level > 0)
                for (auto& s : slots)
                    if (s.now <= 0 && s.to <= 0) { s.hz = s.aim = p.hz; s.to = std::sqrt (p.level); s.now = 1e-6; break; }
        for (auto& s : slots) s.step (ticks);
    }

private:
    void fill (const Note& n, double ticks) noexcept { place (slots_, n, ticks); }

    double rate_ = 48000;
    int tick_ = 16;
    Choir note_, chord_;
    Slots slots_ {};
    tkt::Rng rng_ { 11, 1 };
};

//==============================================================================
/** Overtones of a wave: its powers from the second to the fifth. What goes in is dark enough that they end under half the
    sample rate, and what is too high to be darkened is left out. */
class Overtones
{
public:
    void prepare (double rate) noexcept
    {
        for (std::size_t k = 0; k < 3; ++k) soft_[k].c = tkt::tone::lowPass (2700, 0.5 / std::cos (tkt::tone::kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate);
        way_ = tkt::tone::perSample (0.006, rate);
        clear();
    }
    void clear() noexcept { for (auto& f : soft_) f.clear(); dark_ = whole_ = {}; }
    double operator() (double x) noexcept
    {
        const double u = soft_[2] (soft_[1] (soft_[0] (tkt::tone::D2 (x)))).left();
        // The size of the wave, from its mean power: a peak would tremble with where the samples fall.
        const double dark = smooth (dark_, u * u), whole = smooth (whole_, x * x);
        if (whole < 1e-16) return 0;
        const double size = 2.2 * std::sqrt (dark + 1e-18), share = std::min (1.0, dark / whole), v = std::clamp (u / size, -1.0, 1.0), v2 = v * v;
        return 2 * size * share * v2 * (0.35 + v * (0.5 + v * (0.6 + 0.8 * v)));
    }

private:
    double smooth (std::array<double, 2>& z, double to) const noexcept
    {
        z[0] += (to - z[0]) * way_;
        z[1] += (z[0] - z[1]) * way_;
        return z[1];
    }
    std::array<tkt::tone::Biquad, 3> soft_;
    std::array<double, 2> dark_ {}, whole_ {};
    double way_ = 1;
};

//==============================================================================
/** B. Whisper: the guitar's own sound, turned to breath. It is split into twelve bands, and each is multiplied with a slow
    noise of its own. That smears every partial into a narrow band of noise that stands where the partial stood, whatever is
    played: no pitch is looked for, nothing is late, a bend and a chord come out as they went in. The bands are evened out,
    and the note's own overtones (powers of the wave up to the fifth, which can't alias) fill the top that a string lacks. */
class Whisper
{
public:
    void prepare (double rate, int tick) noexcept
    {
        rate_ = rate;
        tick_ = tick;
        over_.prepare (rate);
        hum_.c = tkt::tone::highPass (110, 0.7, rate);
        for (std::size_t b = 0; b < kBands; ++b)
        {
            hz_[b] = 270 * std::pow (1.37, static_cast<double> (b));
            const double w = 2 * tkt::tone::kPi * hz_[b] / rate, alpha = std::sin (w) / (2 * 3.0), all = 1 / (1 + alpha);
            b0_[b] = static_cast<float> (alpha * all);
            a1_[b] = static_cast<float> (-2 * std::cos (w) * all);
            a2_[b] = static_cast<float> ((1 - alpha) * all);
            noise_[b].set (kNarrow * hz_[b], rate / tick);
        }
    }
    void clear() noexcept
    {
        over_.clear();
        hum_.clear();
        for (auto* v : { &p1_, &p2_, &q1_, &q2_, &gain_, &step_, &heard_ }) v->fill (0);
        power_.fill (0);
        to_.fill (0);
        for (auto& n : noise_) n.one = n.two = 0;
        rng_.reset (12, 2);
    }
    void onTick (const Note& n) noexcept
    {
        const double follow = tkt::tone::perSample (0.025, rate_ / tick_);
        const auto colour = Colour::of (n.tone, n.pressure);
        std::array<double, kBands> want;
        double most = 1e-16, all = 1e-12;
        for (std::size_t b = 0; b < kBands; ++b)
        {
            power_[b] += (static_cast<double> (heard_[b]) / tick_ - power_[b]) * follow;
            heard_[b] = 0;
            most = std::max (most, power_[b]);
        }
        for (std::size_t b = 0; b < kBands; ++b)
        {
            const double part = power_[b] / most;
            want[b] = colour.at (hz_[b]) * std::pow (part + 1e-7, 0.15) * (part / (part + 1e-7)); // nothing is made of a band that is empty
            all += want[b] * want[b];
        }
        for (std::size_t b = 0; b < kBands; ++b)
        {
            gain_[b] = static_cast<float> (to_[b]);
            to_[b] = std::min (3e4, want[b] / std::sqrt (all * (power_[b] + 1e-7 * most + 1e-14))) * noise_[b].next (rng_);
            step_[b] = static_cast<float> ((to_[b] - static_cast<double> (gain_[b])) / tick_);
        }
        overtones_ = 0.25 + 0.75 * n.single; // on a chord they would add notes that nobody plays
    }
    float next (float x) noexcept
    {
        const double in = hum_ (tkt::tone::D2 (x)).left();
        const auto s = static_cast<float> (in + overtones_ * over_ (in));
        std::array<float, 4> sum {};
        for (std::size_t from = 0; from < kBands; from += 4)
            for (std::size_t j = 0; j < 4; ++j)
            {
                const std::size_t b = from + j;
                const float one = b0_[b] * s + p1_[b];
                p1_[b] = p2_[b] - a1_[b] * one;
                p2_[b] = -b0_[b] * s - a2_[b] * one;
                const float two = b0_[b] * one + q1_[b];
                q1_[b] = q2_[b] - a1_[b] * two;
                q2_[b] = -b0_[b] * one - a2_[b] * two;
                heard_[b] += two * two;
                sum[j] += two * gain_[b];
                gain_[b] += step_[b];
            }
        return sum[0] + sum[1] + sum[2] + sum[3];
    }

private:
    static constexpr std::size_t kBands = 12;
    using Bands = std::array<float, kBands>;
    double rate_ = 48000;
    int tick_ = 16;
    double overtones_ = 1;
    tkt::tone::Biquad hum_;
    Overtones over_;
    Bands b0_ {}, a1_ {}, a2_ {}, p1_ {}, p2_ {}, q1_ {}, q2_ {}, gain_ {}, step_ {}, heard_ {};
    std::array<double, kBands> hz_ {}, power_ {}, to_ {};
    std::array<Slow, kBands> noise_ {};
    tkt::Rng rng_ { 12, 2 };
};

//==============================================================================
/** C. Jet: a stream of air that is blown over the end of a pipe, as in a flute. The air is turbulent, and the wave in the pipe
    swings the stream in and out, so the hiss comes in one puff for each swing (turbulence grows with the square of the
    speed). The hiss feeds the pipe, whose length is the note, and its echo comes back a little duller. Part of the hiss is heard
    without the pipe, and a mouth opens with the pressure. A chord blows four pipes, one for each of its lowest strong notes. */
class Jet
{
public:
    void prepare (double rate, int tick)
    {
        rate_ = rate;
        tick_ = tick;
        apart_ = std::max (1, static_cast<int> (std::lround (rate / 48000)));
        dull_ = static_cast<float> (0.055 * std::pow (rate / (48000.0 * apart_), 2));
        loud_ = static_cast<float> (std::sqrt (3 * rate / 48000));
        std::size_t size = 64;
        while (static_cast<double> (size) < rate / 55 + 16) size *= 2;
        for (auto& p : pipes_) { p.line.assign (size, 0.0f); p.hush.c = tkt::tone::matchedLowPass (20000, 0.7, rate); }
        mask_ = size - 1;
    }
    void clear() noexcept
    {
        for (auto& p : pipes_) p.empty();
        slots_ = {};
        low_.clear(); high_.clear(); mouth_.clear();
        low_.left = high_.left = mouth_.left = 0;
        fresh_ = true;
        power_ = 1;
        level_ = levelTo_ = 1;
        levelStep_ = 0;
        heard_ = 0;
        rng_.reset (13, 3);
    }
    void onTick (const Note& n) noexcept
    {
        const double ticks = rate_ / tick_;
        // The whole of it is kept at 1 rms, slowly, so that what the pipe and the mouth do to the colour doesn't change how loud it is.
        power_ += (static_cast<double> (heard_) / tick_ - power_) * tkt::tone::perSample (0.120, ticks);
        heard_ = 0;
        level_ = static_cast<float> (levelTo_);
        levelTo_ = 1 / std::sqrt (std::max (power_, 0.02));
        levelStep_ = static_cast<float> ((levelTo_ - static_cast<double> (level_)) / tick_);

        if (++slow_ >= 8 || fresh_)
        {
            slow_ = 0;
            const auto c = Colour::of (n.tone, n.pressure);
            const int over = fresh_ ? 0 : 8 * tick_;
            low_.go (tkt::tone::highPass (c.low, 0.5, rate_), over);
            high_.go (tkt::tone::matchedLowPass (c.high, 0.6, rate_), over);
            mouth_.go (tkt::tone::bell (1000 * std::exp2 (0.8 * n.tone + 1.4 * n.pressure), 7, 1.1, rate_), over);
            fresh_ = false;
        }
        pipes_[0].aim (n.hz, n.single, *this);
        const double rest = std::sqrt (1 - n.single * n.single);
        if (rest > 0) Reeds::place (slots_, n, ticks);
        // The lowest strong partials that are not harmonics of a lower one.
        std::array<std::size_t, kPipes - 1> chosen {};
        std::size_t count = 0;
        double all = 1e-9;
        if (rest > 0)
        {
            for (double under = 0; count < chosen.size();)
            {
                std::size_t next = slots_.size();
                for (std::size_t s = 0; s < slots_.size(); ++s)
                    if (slots_[s].now > 0.05 && slots_[s].hz > under && (next == slots_.size() || slots_[s].hz < slots_[next].hz)) next = s;
                if (next == slots_.size()) break;
                under = slots_[next].hz;
                bool own = true;
                for (std::size_t k = 0; k < count; ++k)
                {
                    const double ratio = under / slots_[chosen[k]].hz;
                    own = own && std::abs (ratio / std::max (1.0, std::round (ratio)) - 1) > 0.012;
                }
                if (own) { chosen[count++] = next; all += slots_[next].now * slots_[next].now; }
            }
        }
        // A pipe keeps its slot, and plays at 0 while it has none.
        for (std::size_t p = 1; p < kPipes; ++p)
        {
            auto& pipe = pipes_[p];
            bool still = false;
            for (std::size_t k = 0; k < count; ++k)
                if (pipe.slot == static_cast<int> (chosen[k]))
                {
                    still = true;
                    pipe.want += (rest * slots_[chosen[k]].now / std::sqrt (all) - pipe.want) * tkt::tone::perSample (0.020, ticks);
                    pipe.aim (slots_[chosen[k]].hz, pipe.want, *this);
                    chosen[k] = slots_.size();
                    break;
                }
            if (! still)
            {
                pipe.want *= 1 - tkt::tone::perSample (0.012, ticks);
                if (pipe.want < 1e-3) { pipe.want = 0; pipe.slot = -1; }
                pipe.aim (0, pipe.want, *this);
            }
        }
        for (std::size_t k = 0; k < count; ++k)
            if (chosen[k] < slots_.size())
                for (std::size_t p = 1; p < kPipes; ++p)
                    if (pipes_[p].slot < 0) { pipes_[p].slot = static_cast<int> (chosen[k]); pipes_[p].aim (slots_[chosen[k]].hz, 0, *this); pipes_[p].jump(); break; }
    }
    float next (float) noexcept
    {
        float y = 0;
        ++at_;
        for (auto& p : pipes_)
        {
            if (p.gain <= 0 && p.gainStep <= 0) continue;
            float air = rng_.bipolar() * loud_;
            if (apart_ > 1) air = static_cast<float> (p.hush (tkt::tone::D2 (air)).left()); // what nobody hears must not ring in the pipe
            y += p.next (air, at_, mask_, apart_, dull_) * p.gain;
            p.gain += p.gainStep;
        }
        const double out = mouth_ (high_ (low_ (tkt::tone::D2 (y)))).left();
        heard_ += static_cast<float> (out * out);
        const float now = level_;
        level_ += levelStep_;
        return static_cast<float> (out) * now;
    }

private:
    static constexpr std::size_t kPipes = 5;
    static constexpr float kBack = 0.975f; ///< of the wave that comes back to the mouth of the pipe
    struct Pipe
    {
        std::vector<float> line;
        tkt::tone::Biquad hush;
        std::array<float, 9> last {};
        double delay = 200, delayStep = 0, delayTo = 200, want = 0, gainTo = 0;
        float gain = 0, gainStep = 0;
        int slot = -1, since = 0;

        void empty() noexcept
        {
            std::fill (line.begin(), line.end(), 0.0f);
            last.fill (0);
            hush.clear();
            delay = delayTo = 200;
            delayStep = want = gainTo = 0;
            gain = gainStep = 0;
            slot = -1;
        }
        void aim (double hz, double to, const Jet& j) noexcept
        {
            delay = delayTo;
            if (hz > 0) delayTo = std::clamp (j.rate_ / hz - j.apart_, 4.0, static_cast<double> (j.mask_ - 4));
            if (gainTo <= 0) delay = delayTo; // nobody hears it: no glide
            delayStep = (delayTo - delay) / j.tick_;
            gain = static_cast<float> (gainTo);
            gainTo = to;
            gainStep = static_cast<float> ((gainTo - static_cast<double> (gain)) / j.tick_);
        }
        void jump() noexcept { delay = delayTo; delayStep = 0; }
        float next (float air, std::size_t at, std::size_t mask, int apart, float dull) noexcept
        {
            delay += delayStep;
            const auto whole = static_cast<std::size_t> (delay);
            const auto u = static_cast<float> (delay - static_cast<double> (whole));
            const float a = line[(at - whole + 1) & mask], b = line[(at - whole) & mask], c = line[(at - whole - 1) & mask], d = line[(at - whole - 2) & mask];
            const float back = b + 0.5f * u * (c - a + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a)));
            // Duller by a filter that is late by the same for all frequencies, so that the pipe's harmonics are in tune
            for (std::size_t k = 8; k > 0; --k) last[k] = last[k - 1];
            last[0] = back;
            const float y = last[static_cast<std::size_t> (apart)] * (1 - 2 * dull) + dull * (last[0] + last[static_cast<std::size_t> (2 * apart)]);
            const float swing = std::clamp (0.4f * y, -1.0f, 1.0f), speed = 1 + 0.8f * (swing - swing * swing * swing / 3);
            const float hiss = air * speed * speed;
            line[at & mask] = std::clamp (kBack * y + 0.22f * hiss, -20.0f, 20.0f);
            return y + 0.16f * hiss;
        }
    };

    double rate_ = 48000, power_ = 1, levelTo_ = 1;
    float dull_ = 0.05f, loud_ = 1.7f, level_ = 1, levelStep_ = 0, heard_ = 0;
    int tick_ = 16, apart_ = 1, slow_ = 0;
    std::size_t mask_ = 1023, at_ = 0;
    bool fresh_ = true;
    std::array<Pipe, kPipes> pipes_;
    Reeds::Slots slots_ {};
    tkt::tone::Biquad low_, high_, mouth_;
    tkt::Rng rng_ { 13, 3 };
};

} // namespace poljin::steam
