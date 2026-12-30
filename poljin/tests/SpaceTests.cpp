#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include "space/Space.h"
#include "tone/Filters.h"
#include <tkt/DenormalGuard.h>
#include <tkt/Pedals.h>
#include <chrono>
#include <complex>
#include <filesystem>
#include <limits>
#include <numbers>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

namespace {

constexpr int kRate = 48000;
enum { Time, Repeats, Tone, Drift, Duck, EchoBlend };
enum { Size, Decay, PlateTone, Delay, PlateBlend };

struct Turn { int knob; double value; };
using Turns = std::vector<Turn>;

/** Kaiku's Tape or Usva's Plate as the board has it, with Voiced around it. Turn { 6 + menu, place } sets a menu. */
std::unique_ptr<Processor> make (PedalType t, const Turns& turns, double rate = kRate, int block = 512)
{
    auto p = makePedal (t);
    p->prepare (rate, block);
    if (t == PedalType::Kaiku) p->setParam (menuIndex (1), menuValue (1));
    else p->setParam (menuIndex (0), menuValue (2));
    for (const auto& k : turns) p->setParam (k.knob, k.knob >= kMaxKnobs ? menuValue (static_cast<int> (k.value)) : static_cast<float> (k.value));
    p->reset();
    return p;
}

/** Runs `out` on in place, `block` samples at a time. `each` is called before every block with its first sample. */
template <typename Each>
void run (Processor& p, Stereo& out, const Buffer& clean, double rate, int block, double bpm, Each&& each)
{
    const tkt::DenormalGuard guard;
    for (std::size_t at = 0; at < out.l.size(); at += static_cast<std::size_t> (block))
    {
        each (at);
        Context c;
        c.sampleRate = rate;
        c.bpm = bpm;
        c.clean = clean.data() + at;
        p.process (out.l.data() + at, out.r.data() + at, static_cast<int> (std::min (out.l.size() - at, static_cast<std::size_t> (block))), c);
    }
}
Stereo play (Processor& p, const Buffer& x, double rate = kRate, int block = 64, double bpm = 120)
{
    Stereo out { x, x };
    run (p, out, x, rate, block, bpm, [] (std::size_t) {});
    return out;
}

Buffer silence (double seconds, double rate = kRate) { return Buffer (static_cast<std::size_t> (seconds * rate), 0.0f); }
Buffer sine (double hz, double seconds, float level, double rate = kRate)
{
    auto x = silence (seconds, rate);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = level * static_cast<float> (std::sin (2 * std::numbers::pi * hz * static_cast<double> (i) / rate) * std::min (1.0, static_cast<double> (i) / (0.01 * rate)));
    return x;
}
/** Three periods of a tone in a smooth envelope: its middle can be found to a fraction of a sample. */
void ping (Buffer& x, double at, double hz, double level, double rate = kRate)
{
    const double width = 3 / hz;
    for (std::size_t i = static_cast<std::size_t> (at * rate); i < x.size(); ++i)
    {
        const double t = (static_cast<double> (i) / rate - at) / width;
        if (t >= 1) break;
        x[i] += static_cast<float> (level * std::pow (std::sin (std::numbers::pi * t), 2) * std::sin (2 * std::numbers::pi * 3 * t));
    }
}
double level (const Buffer& x, double from, double to, double rate = kRate)
{
    return measure::rmsDb (measure::Signal (x).subspan (static_cast<std::size_t> (from * rate), static_cast<std::size_t> ((to - from) * rate)));
}
/** Milliseconds from `sound` to where `x` is most like it, near `about` seconds. */
double lateness (const Buffer& x, const Buffer& sound, double about, double reach, double rate = kRate)
{
    const auto start = static_cast<std::int64_t> (about * rate), far = static_cast<std::int64_t> (reach * rate);
    std::vector<double> like;
    for (std::int64_t k = -far; k <= far; ++k)
    {
        double sum = 0;
        for (std::size_t i = 0; i < sound.size(); ++i)
        {
            const auto j = start + k + static_cast<std::int64_t> (i);
            if (j >= 0 && j < static_cast<std::int64_t> (x.size())) sum += static_cast<double> (sound[i]) * static_cast<double> (x[static_cast<std::size_t> (j)]);
        }
        like.push_back (sum);
    }
    const auto best = std::max_element (like.begin(), like.end()) - like.begin();
    return 1000 * (about + static_cast<double> (best - far) / rate);
}
/** Power around `hz`, in a band that is `width` wide, of a stretch of a signal with a Hann window. */
std::vector<double> powers (const Buffer& x, double from, std::size_t n, double rate = kRate)
{
    std::vector<std::complex<double>> z (n);
    const auto start = static_cast<std::size_t> (from * rate);
    for (std::size_t i = 0; i < n && start + i < x.size(); ++i)
        z[i] = static_cast<double> (x[start + i]) * (0.5 - 0.5 * std::cos (2 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n)));
    measure::fft (z);
    std::vector<double> p (n / 2);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm (z[i]);
    return p;
}
double band (const std::vector<double>& p, double low, double high, double rate = kRate)
{
    const double per = rate / (2.0 * static_cast<double> (p.size()));
    double sum = 0;
    for (std::size_t i = static_cast<std::size_t> (low / per); i <= static_cast<std::size_t> (high / per) && i < p.size(); ++i) sum += p[i];
    return 10 * std::log10 (sum + 1e-30);
}
double around (const std::vector<double>& p, double hz, double rate = kRate) { return band (p, hz * 0.891, hz * 1.122, rate); }

/** Everything louder than the wet sound of a plucked string is fine, so the dry sound goes. */
const Turn kWetEcho { EchoBlend, 1.0 }, kWetPlate { PlateBlend, 1.0 }, kNoDuck { Duck, 0.0 }, kFree { 6, 1 };

/** The wet answer of the plate to a click. */
Stereo plateClick (double seconds, Turns turns, double rate = kRate)
{
    turns.push_back (kWetPlate);
    const auto p = make (PedalType::Usva, turns, rate);
    auto x = silence (seconds, rate);
    x[0] = 1;
    return play (*p, x, rate);
}

/** Seconds for 60 dB in a third of an octave, from a straight line through the backward energy between -5 and -35 dB. */
double rt60 (const Buffer& x, double hz, double rate = kRate)
{
    tkt::tone::Biquad a, b;
    a.c = b.c = tkt::tone::bilinear (0, 1 / 4.3, 0, 1, 1 / 4.3, 1, hz, rate);
    std::vector<double> energy;
    for (const float v : x)
    {
        const double y = b (a (tkt::tone::D2 (static_cast<double> (v)))).left();
        energy.push_back (y * y);
    }
    for (std::size_t i = energy.size() - 1; i-- > 0;) energy[i] += energy[i + 1];
    double sx = 0, sy = 0, sxx = 0, sxy = 0, n = 0;
    for (std::size_t i = 0; i < energy.size(); i += 64)
    {
        const double db = 10 * std::log10 (energy[i] / energy[0] + 1e-30), t = static_cast<double> (i) / rate;
        if (db > -5 || db < -35) continue;
        sx += t; sy += db; sxx += t * t; sxy += t * db; ++n;
    }
    return -60 / ((n * sxy - sx * sy) / (n * sxx - sx * sx));
}

} // namespace

//==============================================================================
TEST ("space", "tape: an echo comes when the song says, at any tempo and free")
{
    for (const double bpm : { 60.0, 97.3, 120.0, 180.0 })
        for (const double knob : { 1.0 / 12, 0.5, 7.0 / 12 }) // a sixteenth, a dotted eighth, a quarter
        {
            Buffer sound = silence (0.02);
            ping (sound, 0, 600, 0.2);
            auto x = silence (3);
            ping (x, 0.5, 600, 0.2);
            const double beats = knob < 0.3 ? 0.25 : knob < 0.55 ? 0.75 : 1, due = 60000 / bpm * beats;
            const auto p = make (PedalType::Kaiku, { { Time, knob }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho });
            const auto out = play (*p, x, kRate, 64, bpm);
            CHECK_NEAR (std::to_string (static_cast<int> (bpm)) + " bpm, " + std::to_string (beats) + " beats, ms", lateness (out.l, sound, 0.5 + 0.001 * due, 0.01) - 500, due, 1);
        }
    for (const double drift : { 0.15, 1.0 })
    {
        // The mean over forty echoes, and how far one of them strays.
        Buffer sound = silence (0.02);
        ping (sound, 0, 600, 0.2);
        auto x = silence (41);
        for (int k = 0; k < 40; ++k) ping (x, k, 600, 0.2);
        const auto p = make (PedalType::Kaiku, { { Time, 0.5 }, { Repeats, 0 }, { Tone, 1 }, { Drift, drift }, kNoDuck, kWetEcho });
        const auto out = play (*p, x);
        double sum = 0, most = 0;
        for (int k = 0; k < 40; ++k)
        {
            const double off = lateness (out.l, sound, k + 0.375, 0.03) - 1000 * k - 375;
            sum += off;
            most = std::max (most, std::abs (off));
        }
        CHECK_NEAR ("Drift " + std::to_string (drift) + ", mean error in ms", sum / 40, 0, 1);
        std::cout << "    and the farthest of 40: " << most << " ms\n";
    }
    for (const double knob : { 0.0, 0.5, 1.0 })
    {
        const double due = 25 * std::pow (80, knob);
        Buffer sound = silence (0.02);
        ping (sound, 0, 600, 0.2);
        auto x = silence (3);
        ping (x, 0.1, 600, 0.2);
        const auto p = make (PedalType::Kaiku, { kFree, { Time, knob }, { Repeats, 0 }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho });
        CHECK_NEAR ("free, Time " + std::to_string (knob) + ", ms", lateness (play (*p, x).l, sound, 0.1 + 0.001 * due, 0.005) - 100, due, 1);
    }
}

TEST ("space", "tape: both voices have the same times")
{
    for (const int mode : { 0, 1 })
        for (int k = 0; k <= 12; ++k)
        {
            Buffer sound = silence (0.012);
            ping (sound, 0, 600, 0.2);
            auto x = silence (3);
            ping (x, 0, 600, 0.2);
            double late[2];
            for (const int voice : { 0, 1 })
            {
                const auto p = make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { 6, static_cast<double> (mode) }, { Time, k / 12.0 }, { Repeats, 0 }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho });
                const auto out = play (*p, x);
                late[voice] = lateness (out.l, sound, 1.4, 1.39);
            }
            CHECK (std::abs (late[0] - late[1]) < 1);
            if (std::abs (late[0] - late[1]) >= 1 || k % 6 == 0) std::cout << "    " << (mode == 0 ? "in time" : "free") << ", place " << k << ": clean " << late[0] << " ms, tape " << late[1] << " ms\n";
        }
}

TEST ("space", "tape: every time round it loses lows and highs, and Repeats and Tone say how much")
{
    const auto passes = [] (Turns turns)
    {
        turns.insert (turns.end(), { kFree, { Time, 0.7 }, { Drift, 0 }, kNoDuck, kWetEcho });
        auto x = silence (6);
        x[0] = 0.05f; // soft enough to stay out of the bend
        const auto out = play (*make (PedalType::Kaiku, turns), x);
        std::vector<std::array<double, 4>> level;
        const double each = 0.025 * std::pow (80, 0.7);
        for (int k = 1; k <= 4; ++k)
        {
            const auto p = powers (out.l, each * k - 0.17, 16384); // the click in the middle of the window
            level.push_back ({ around (p, 63), around (p, 100), around (p, 500), around (p, 5000) });
        }
        return level;
    };
    const auto a = passes ({ { Repeats, 0.7 } });
    for (std::size_t k = 0; k < a.size(); ++k)
        std::cout << "    echo " << k + 1 << ", against 500 Hz: 63 Hz " << a[k][0] - a[k][2] - (a[0][0] - a[0][2]) << ", 100 Hz " << a[k][1] - a[k][2] - (a[0][1] - a[0][2]) << ", 5 kHz "
                  << a[k][3] - a[k][2] - (a[0][3] - a[0][2]) << " dB more than the first; 500 Hz fell by " << a[0][2] - a[k][2] << " dB\n";
    for (std::size_t k = 1; k < a.size(); ++k)
        for (const std::size_t f : { 0u, 1u, 3u }) CHECK (a[k][f] - a[k][2] < a[k - 1][f] - a[k - 1][2] - 1);
    CHECK_NEAR ("Repeats 0.7: dB from one echo to the next at 500 Hz", a[1][2] - a[0][2], 20 * std::log10 (0.98 * 0.7), 1);
    const auto none = passes ({ { Repeats, 0 } });
    CHECK (none[1][2] < none[0][2] - 60);
    const auto dark = passes ({ { Repeats, 0.7 }, { Tone, 0.1 } }), bright = passes ({ { Repeats, 0.7 }, { Tone, 1 } });
    std::cout << "    5 kHz against 500 Hz in the first echo: Tone 0.1 " << dark[0][3] - dark[0][2] << ", 0.45 " << a[0][3] - a[0][2] << ", 1 " << bright[0][3] - bright[0][2] << " dB\n";
    CHECK (dark[0][3] - dark[0][2] < a[0][3] - a[0][2] - 6 && a[0][3] - a[0][2] < bright[0][3] - bright[0][2] - 3);
}

TEST ("space", "tape: hard playing comes back softer and duller")
{
    // One tone at a time, as the makers of tape measure how much of it fits on.
    const auto echo = [] (double hz, float loud)
    {
        const auto out = play (*make (PedalType::Kaiku, { { Repeats, 0 }, { Drift, 0 }, kNoDuck, kWetEcho }), sine (hz, 2, loud));
        const auto p = powers (out.l, 1, 32768);
        return std::pair { around (p, hz) - 20 * std::log10 (loud), around (p, 3 * hz) - around (p, hz) };
    };
    double before = 0;
    for (const float loud : { 0.1f, 0.3f, 0.6f, 1.0f })
    {
        const double low = echo (400, loud).first - echo (400, 0.01f).first, high = echo (5000, loud).first - echo (5000, 0.01f).first;
        std::cout << "    peaks of " << loud << ": 400 Hz loses " << -low << " dB, 5 kHz " << -high << " dB, third harmonic of 400 Hz " << echo (400, loud).second << " dB\n";
        CHECK (low < 0 && high < low && high < before);
        before = high;
        if (loud > 0.5f) CHECK (high < low - 2);
    }
    CHECK (echo (400, 0.03f).second < -55);
}

TEST ("space", "tape: Drift is slow and quick at once, and is nothing at 0")
{
    // Speed of a tone in the echo, from the turning of its phase
    for (const double drift : { 0.0, 0.15, 1.0 })
    {
        const double hz = 1000;
        const auto out = play (*make (PedalType::Kaiku, { { Repeats, 0 }, { Drift, drift }, kNoDuck, kWetEcho }), sine (hz, 45, 0.1f));
        std::vector<double> speed;
        constexpr std::size_t hop = 480; // 100 values a second
        double was = 0;
        for (std::size_t at = 2 * kRate; at + hop <= out.l.size(); at += hop)
        {
            std::complex<double> z;
            for (std::size_t i = 0; i < hop; ++i) z += static_cast<double> (out.l[at + i]) * std::polar (1.0, -2 * std::numbers::pi * hz * static_cast<double> (at + i) / kRate);
            const double phase = std::arg (z);
            if (at > 2 * kRate) speed.push_back (std::remainder (phase - was, 2 * std::numbers::pi) / (2 * std::numbers::pi * 0.01 * hz) * 100);
            was = phase;
        }
        double power = 0, peak = 0;
        for (const double v : speed) { power += v * v; peak = std::max (peak, std::abs (v)); }
        const double rms = std::sqrt (power / static_cast<double> (speed.size()));
        std::vector<std::complex<double>> z (4096);
        for (std::size_t i = 0; i < z.size() && i < speed.size(); ++i) z[i] = speed[i] * (0.5 - 0.5 * std::cos (2 * std::numbers::pi * static_cast<double> (i) / 4096));
        measure::fft (z);
        const auto share = [&] (double low, double high) { double s = 0, all = 0; for (std::size_t i = 1; i < 2048; ++i) { const double f = static_cast<double> (i) * 100 / 4096; all += std::norm (z[i]); if (f >= low && f < high) s += std::norm (z[i]); } return 100 * s / all; };
        std::cout << "    Drift " << drift << ": " << rms << " % rms, " << peak << " % at most";
        if (drift > 0) std::cout << "; under 0.5 Hz " << share (0, 0.5) << ", 0.5 to 2 Hz " << share (0.5, 2) << ", 2 to 5 Hz " << share (2, 5) << ", 5 to 15 Hz " << share (5, 15) << " % of it";
        std::cout << "\n";
        CHECK (drift == 0 ? peak < 0.001 : rms > 0.2 * drift && rms < 1.2 * drift);
    }
}

TEST ("space", "tape: another time bends the pitch and arrives, without a click")
{
    for (const auto& [from, to] : { std::pair { 7.0 / 12, 4.0 / 12 }, std::pair { 4.0 / 12, 7.0 / 12 }, std::pair { 1.0, 0.0 }, std::pair { 0.0, 1.0 } })
    {
        const auto x = sine (330, 12, 0.1f);
        const auto p = make (PedalType::Kaiku, { { Time, from }, { Repeats, 0.4 }, { Drift, 0 }, { Tone, 0.6 }, kNoDuck, kWetEcho });
        Stereo out { x, x };
        run (*p, out, x, kRate, 64, 120, [&, to = to] (std::size_t at) { if (at == 3 * kRate / 64 * 64) p->setParam (Time, static_cast<float> (to)); });
        double high = 0, low = 1e9;
        for (double t = 3.1; t < 5; t += 0.05)
            if (const auto hz = measure::pitch (measure::Signal (out.l).subspan (static_cast<std::size_t> (t * kRate), 2400), kRate)) { high = std::max (high, *hz); low = std::min (low, *hz); }
        const auto end = measure::pitch (measure::Signal (out.l).subspan (static_cast<std::size_t> (11.5 * kRate), 9600), kRate);
        std::cout << "    Time " << from << " to " << to << ": 330 Hz goes from " << low << " to " << high << " Hz, and is " << end.value_or (0) << " Hz in the end\n";
        CHECK (to < from ? high > 360 : low < 300);
        CHECK (std::abs (end.value_or (0) - 330) < 1);
        const auto after = measure::Signal (out.l).subspan (2 * kRate);
        CHECK_NEAR ("clicks", static_cast<double> (measure::clicks (after, kRate).size()), 0, 0);
    }
    // And it is on the beat again
    auto x = silence (6);
    ping (x, 4.0, 600, 0.2);
    Buffer sound = silence (0.02);
    ping (sound, 0, 600, 0.2);
    const auto p = make (PedalType::Kaiku, { { Time, 7.0 / 12 }, { Repeats, 0 }, { Drift, 0 }, { Tone, 1 }, kNoDuck, kWetEcho });
    Stereo out { x, x };
    run (*p, out, x, kRate, 64, 120, [&] (std::size_t at) { if (at == 48000) p->setParam (Time, 4.0f / 12); });
    CHECK_NEAR ("three seconds after the change, ms", lateness (out.l, sound, 4.25, 0.05) - 4000, 250, 1);
}

TEST ("space", "tape: echoes stay on the beat while the tempo moves")
{
    // 100 to 140 bpm in ten seconds. An echo of a quarter note comes when a beat has passed.
    const auto p = make (PedalType::Kaiku, { { Time, 7.0 / 12 }, { Repeats, 0 }, { Drift, 0 }, { Tone, 1 }, kNoDuck, kWetEcho });
    auto x = silence (12);
    Buffer sound = silence (0.02);
    ping (sound, 0, 600, 0.2);
    ping (x, 5, 600, 0.2);
    Stereo out { x, x };
    std::vector<double> beats { 0 };
    for (std::size_t at = 0; at < x.size(); at += 64)
    {
        Context c;
        c.clean = x.data() + at;
        c.bpm = 100 + 40 * std::min (1.0, static_cast<double> (at) / 480000);
        c.beat = beats.back();
        c.playing = true;
        p->process (out.l.data() + at, out.r.data() + at, 64, c);
        for (int i = 0; i < 64; ++i) beats.push_back (beats.back() + c.bpm / (60 * kRate));
    }
    const auto comes = std::lower_bound (beats.begin(), beats.end(), beats[5 * kRate] + 1) - beats.begin();
    CHECK_NEAR ("the echo, ms", lateness (out.l, sound, 5.5, 0.1) - 5000, 1000.0 * static_cast<double> (comes) / kRate - 5000, 1);
}

TEST ("space", "tape: at the top of Repeats the loop sings, and the tape holds it")
{
    for (const double repeats : { 0.8, 0.9, 1.0 })
        for (const bool noise : { false, true })
        {
            auto x = silence (40);
            const auto riff = guitar (2);
            std::copy (riff.begin(), riff.end(), x.begin());
            tkt::Rng rng (3);
            if (noise) for (std::size_t i = 0; i < 20 * kRate; ++i) x[i] = rng.bipolar();
            const auto out = play (*make (PedalType::Kaiku, { { Repeats, repeats }, kNoDuck, kWetEcho }), x);
            const double early = level (out.l, noise ? 21 : 3, noise ? 23 : 5), late = level (out.l, 37, 39);
            const auto p = powers (out.l, 36, 1 << 17);
            double sum = 0, weighted = 0;
            for (std::size_t i = 1; i < p.size(); ++i) { sum += p[i]; weighted += p[i] * std::log2 (static_cast<double> (i)); }
            std::cout << "    Repeats " << repeats << (noise ? ", after full-scale noise: " : ", after a riff: ") << early << " dBFS, half a minute later " << late << ", peak " << measure::samplePeakDb (out.l)
                      << ", centered on " << std::exp2 (weighted / sum) * kRate / (1 << 17) << " Hz\n";
            CHECK (measure::samplePeakDb (out.l) < 6);
            CHECK (repeats < 0.85 ? late < early - 20 : repeats < 1 || (late > -30 && late < 0));
        }
}

TEST ("space", "Duck and Blend are Clean's")
{
    const auto x = guitar (6);
    const auto wet = [&] (double duck, double blend, int voice)
    {
        const auto on = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { Duck, duck }, { EchoBlend, blend } }), x);
        const auto off = play (*make (PedalType::Kaiku, { { EchoBlend, 0 } }), x);
        CHECK (off.l == x);
        auto d = on;
        const double dry = std::min (1.0, 2 - 2 * blend);
        for (std::size_t i = 0; i < x.size(); ++i) { d.l[i] -= static_cast<float> (dry) * x[i]; d.r[i] -= static_cast<float> (dry) * x[i]; }
        return 10 * std::log10 ((std::pow (10, level (d.l, 1, 6) / 10) + std::pow (10, level (d.r, 1, 6) / 10)) / 2);
    };
    for (const double blend : { 0.3, 0.5, 1.0 }) CHECK_NEAR ("wet level at Blend " + std::to_string (blend) + " against Clean, dB", wet (0, blend, 1) - wet (0, blend, 0), 0, 2);
    for (const double duck : { 0.3, 1.0 }) CHECK_NEAR ("the echoes step back at Duck " + std::to_string (duck) + ", against Clean, dB", (wet (duck, 0.5, 1) - wet (0, 0.5, 1)) - (wet (duck, 0.5, 0) - wet (0, 0.5, 0)), 0, 2);
}

//==============================================================================
TEST ("space", "plate: Decay is the time for 60 dB, up to over 20 seconds, and highs die sooner")
{
    for (const double decay : { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 })
    {
        const double due = 0.4 * std::exp2 (6.3 * decay);
        const auto out = plateClick (std::min (30.0, 1 + due), { { Decay, decay } });
        const double middle = (rt60 (out.l, 250) + rt60 (out.r, 250) + rt60 (out.l, 500) + rt60 (out.r, 500)) / 4;
        CHECK_NEAR ("Decay " + std::to_string (decay) + ", 250 and 500 Hz, s", middle, due, 0.1 * due);
        std::cout << "      125 Hz " << rt60 (out.l, 125) << ", 1 kHz " << rt60 (out.l, 1000) << ", 2 kHz " << rt60 (out.l, 2000) << ", 4 kHz " << rt60 (out.l, 4000) << ", 8 kHz " << rt60 (out.l, 8000) << " s\n";
        CHECK_NEAR ("4 kHz against its share, Tone 0.4", rt60 (out.l, 4000) / due, 0.49, 0.06);
    }
}

TEST ("space", "plate: dense at once")
{
    // Abel and Huang's echo density: the share of samples outside one deviation in 20 ms, against that of Gaussian noise
    for (const double size : { 0.0, 0.45, 1.0 })
    {
        const auto out = plateClick (1, { { Size, size }, { PlateTone, 1 } });
        std::size_t first = 0;
        while (std::abs (out.l[first]) < 1e-5f) ++first;
        double reached = -1;
        std::cout << "    Size " << size << ":";
        for (std::size_t at = 0; at < 9600; at += 48)
        {
            double weights = 0, power = 0, over = 0;
            constexpr std::size_t n = 960;
            const auto* x = out.l.data() + first + at;
            const auto hann = [] (std::size_t i) { return 0.5 - 0.5 * std::cos (2 * std::numbers::pi * (static_cast<double> (i) + 0.5) / n); };
            for (std::size_t i = 0; i < n; ++i) { weights += hann (i); power += hann (i) * static_cast<double> (x[i]) * static_cast<double> (x[i]); }
            const double sigma = std::sqrt (power / weights);
            for (std::size_t i = 0; i < n; ++i) if (std::abs (static_cast<double> (x[i])) > sigma) over += hann (i);
            const double density = over / weights / std::erfc (1 / std::numbers::sqrt2), middle = 1000.0 * static_cast<double> (at + n / 2) / kRate;
            if (at % 480 == 0 && at < 4800) std::cout << " " << density;
            if (reached < 0 && density >= 1) reached = middle;
        }
        std::cout << " (every 10 ms)\n";
        CHECK_NEAR ("  ms until it is as dense as noise", reached, 30, 30);
        double peak = -200;
        int when = 0;
        for (int ms = 0; ms < 200; ms += 2)
            if (const double now = measure::rmsDb (measure::Signal (out.l).subspan (first + static_cast<std::size_t> (48 * ms), 480)); now > peak) { peak = now; when = ms; }
        std::cout << "      loudest " << when + 5 << " ms after it began\n";
    }
}

TEST ("space", "plate: no tone stands out of the tail")
{
    // The tail's own fall is taken out first. Then the strongest line of the spectrum from 100 Hz to 8 kHz against the mean over a
    // third of an octave. Noise of the same length has such peaks too, and its number stands beside it.
    const auto worst = [] (Buffer x, double at, double seconds, std::size_t n, int parts, double fall)
    {
        std::vector<double> p (n / 2);
        for (int k = 0; k < parts; ++k)
        {
            const double from = at + (seconds - static_cast<double> (n) / kRate) * k / std::max (1, parts - 1);
            Buffer piece (n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const std::size_t j = static_cast<std::size_t> (from * kRate) + i;
                piece[i] = j < x.size() ? x[j] * static_cast<float> (std::pow (10, 3 * (static_cast<double> (j) / kRate - at) / fall)) : 0;
            }
            const auto q = powers (piece, 0, n);
            for (std::size_t i = 0; i < q.size(); ++i) p[i] += q[i];
        }
        std::vector<double> sum (p.size() + 1);
        for (std::size_t i = 0; i < p.size(); ++i) sum[i + 1] = sum[i] + p[i];
        const double per = static_cast<double> (kRate) / static_cast<double> (n);
        double most = 0, where = 0;
        for (auto i = static_cast<std::size_t> (100 / per); i < static_cast<std::size_t> (8000 / per); ++i)
        {
            const auto low = static_cast<std::size_t> (static_cast<double> (i) * 0.891), high = static_cast<std::size_t> (static_cast<double> (i) * 1.122) + 1;
            const double over = p[i] / ((sum[high] - sum[low]) / static_cast<double> (high - low));
            if (over > most) { most = over; where = static_cast<double> (i) * per; }
        }
        return std::pair { 10 * std::log10 (most), where };
    };
    tkt::Rng rng (5);
    auto noise = silence (24);
    for (auto& v : noise) v = rng.gaussian();
    // The strongest of 60,000 lines is a draw of luck, also with noise. So eight draws each: both sides at four sizes close together.
    double like = 0, likeMore = 0;
    for (int k = 0; k < 4; ++k) { like += worst (noise, 5.0 * k, 3, 1 << 16, 1, 1e9).first / 4; likeMore += worst (noise, k, 16, 1 << 15, 8, 1e9).first / 4; }
    std::cout << "    noise: " << like << " dB in one piece of 1.4 s, " << likeMore << " dB as the mean of eight pieces\n";
    for (const double size : { 0.0, 0.45, 0.94 })
        for (const double decay : { 0.4, 1.0 })
        {
            const double t = 0.4 * std::exp2 (6.3 * decay), long_ = std::clamp (0.7 * t, 1.4, 16.0);
            double once = 0, most = 0, more = 0, where = 0;
            for (int k = 0; k < 4; ++k)
            {
                const auto out = plateClick (long_ + 1, { { Size, size + 0.02 * k }, { Decay, decay } });
                for (const auto* x : { &out.l, &out.r })
                {
                    const auto a = worst (*x, 0.3, long_, 1 << 16, 1, t), b = worst (*x, 0.3, long_, 1 << 15, 8, t);
                    once += a.first / 8;
                    more += b.first / 8;
                    if (a.first > most) { most = a.first; where = a.second; }
                }
            }
            std::cout << "    Size " << size << ", " << t << " s: the strongest of eight " << most << " dB at " << where << " Hz; mean of eight pieces of " << long_ << " s " << more << " dB\n";
            CHECK_NEAR ("  one piece of 1.4 s, dB over the smoothed spectrum", once, 10.5, 1.5);
            CHECK (most < 14 && more < 12);
        }
}

TEST ("space", "plate: wide, and whole in mono")
{
    for (const double decay : { 0.4, 1.0 })
    {
        // A tail that doesn't fall, for long enough to measure a band of 46 Hz: noise that keeps it going
        tkt::Rng rng (6);
        auto x = silence (32);
        for (auto& v : x) v = 0.1f * rng.gaussian();
        const auto out = play (*make (PedalType::Usva, { { Decay, decay }, kWetPlate }), x);
        const auto l = measure::Signal (out.l).subspan (2 * kRate), r = measure::Signal (out.r).subspan (2 * kRate);
        CHECK_NEAR ("Decay " + std::to_string (decay) + ": likeness of left and right", measure::correlation (l, r), 0.1, 0.2);
        Buffer mono (l.size());
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (l[i] + r[i]);
        const auto a = measure::thirdOctaves (l, kRate), b = measure::thirdOctaves (r, kRate), m = measure::thirdOctaves (mono, kRate);
        double most = 0, where = 0;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (a[i].hz > 190 && a[i].hz < 6500)
                if (const double loss = 10 * std::log10 ((std::pow (10, a[i].db / 10) + std::pow (10, b[i].db / 10)) / 2) - m[i].db; loss > most) { most = loss; where = a[i].hz; }
        std::cout << "    the most that a third of an octave loses in (left + right) / 2 is at " << where << " Hz\n";
        CHECK_NEAR ("  dB (two sides with nothing in common lose 3.01)", most, 1.5, 1.5);
        const auto click = plateClick (3, { { Decay, decay } });
        std::cout << "    likeness in the tail of a click: " << measure::correlation (measure::Signal (click.l).subspan (4800, 96000), measure::Signal (click.r).subspan (4800, 96000)) << "\n";
    }
}

TEST ("space", "plate: it moves, but no pitch is heard to")
{
    for (const double decay : { 0.4, 1.0 })
    {
        auto x = sine (1000, 12, 0.1f);
        for (std::size_t i = 2 * kRate; i < x.size(); ++i) x[i] = 0;
        const auto out = play (*make (PedalType::Usva, { { Decay, decay }, kWetPlate }), x);
        const double from = decay < 1 ? 2.2 : 6;
        const auto p = powers (out.l, from, 1 << 17);
        const double per = static_cast<double> (kRate) / (1 << 17);
        std::vector<double> sum { 0 };
        const auto low = static_cast<std::size_t> (900 / per);
        for (auto i = low; i < static_cast<std::size_t> (1100 / per); ++i) sum.push_back (sum.back() + p[i]);
        const auto at = [&] (double part) { return static_cast<double> (low + static_cast<std::size_t> (std::lower_bound (sum.begin(), sum.end(), part * sum.back()) - sum.begin()) - 1) * per; };
        const double wide = 1200 * std::log2 (at (0.84) / at (0.16)) / 2;
        std::cout << "    Decay " << decay << ": a tone of 1000 Hz is at " << at (0.5) << " Hz " << from - 2 << " s after it ended; two thirds of it is within " << wide << " cents either way\n";
        CHECK (std::abs (at (0.5) - 1000) < 3 && wide < 10); // 5 cents
    }
}

TEST ("space", "plate: Size, Tone, Pre-delay and Blend are Room's")
{
    const auto start = [] (const Stereo& s) { std::size_t i = 0; while (std::abs (s.l[i]) < 1e-4f && std::abs (s.r[i]) < 1e-4f) ++i; return 1000.0 * static_cast<double> (i) / kRate; };
    const double none = start (plateClick (1, { { Delay, 0 } }));
    for (const double d : { 0.1, 0.5, 1.0 }) CHECK_NEAR ("Pre-delay " + std::to_string (d) + ", ms", start (plateClick (1, { { Delay, d } })) - none, 120 * std::pow (d, 1.2), 0.3);
    double was = -99;
    for (const double t : { 0.0, 0.4, 1.0 })
    {
        const auto p = powers (plateClick (1.5, { { PlateTone, t } }).l, 0, 1 << 16);
        const double high = around (p, 5000) - around (p, 500);
        std::cout << "    Tone " << t << ": 5 kHz against 500 Hz " << high << " dB\n";
        CHECK (high > was + 3);
        was = high;
    }
    // A larger one takes longer to fill
    double before = 0;
    for (const double s : { 0.0, 0.45, 1.0 })
    {
        const auto out = plateClick (1, { { Size, s }, { Delay, 0 }, { Decay, 0.8 } });
        double power = 0, moment = 0;
        for (std::size_t i = 0; i < 2880; ++i) { const double e = static_cast<double> (out.l[i]) * static_cast<double> (out.l[i]); power += e; moment += e * static_cast<double> (i) / 48; }
        std::cout << "    Size " << s << ": the middle of the first 60 ms is at " << moment / power << " ms, 250 Hz takes " << rt60 (plateClick (12, { { Size, s }, { Decay, 0.7 } }).l, 250) << " s\n";
        CHECK (moment / power > before + 1);
        before = moment / power;
    }
    const auto x = guitar (6);
    CHECK (play (*make (PedalType::Usva, { { PlateBlend, 0 } }), x).l == x);
    for (const double b : { 0.25, 0.5, 1.0 })
    {
        const auto wet = [&] (int mode)
        {
            auto out = play (*make (PedalType::Usva, { { 6, static_cast<double> (mode) }, { PlateBlend, b } }), x).l;
            const double dry = std::min (1.0, 2 - 2 * b);
            for (std::size_t i = 0; i < x.size(); ++i) out[i] -= static_cast<float> (dry) * x[i];
            return rmsDb (out);
        };
        CHECK_NEAR ("wet level at Blend " + std::to_string (b) + " against Room, dB", wet (2) - wet (0), 0, 2);
    }
}

//==============================================================================
TEST ("space", "at their defaults both are as loud as the guitar that goes in")
{
    const char* folder = std::getenv ("POLJIN_DI"); // 48 kHz mono recordings of a direct guitar
    std::vector<std::pair<std::string, Buffer>> takes;
    if (folder != nullptr)
        for (const auto& f : std::filesystem::directory_iterator (folder))
            if (f.path().extension() == ".wav") takes.push_back ({ f.path().stem().string(), tkt::readWav (f.path().string()).channels[0] });
    if (takes.empty()) takes.push_back ({ "a string by a formula", guitar (12) });
    std::sort (takes.begin(), takes.end());
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
    {
        double low = 99, high = -99;
        for (auto& [name, x] : takes)
        {
            const float gain = static_cast<float> (std::pow (10, (-18 - rmsDb (x)) / 20));
            for (auto& v : x) v *= gain;
            const auto out = play (*make (t, {}), x);
            const double by = 10 * std::log10 ((std::pow (10, rmsDb (out.l) / 10) + std::pow (10, rmsDb (out.r) / 10)) / 2) - rmsDb (x);
            low = std::min (low, by);
            high = std::max (high, by);
        }
        std::cout << "    " << takes.size() << " takes\n";
        CHECK_NEAR (std::string (pedalInfo (t).name) + ", least dB", low, 0, 1);
        CHECK_NEAR (std::string (pedalInfo (t).name) + ", most dB", high, 0, 1);
    }
}

TEST ("space", "cost, and rest after the tail")
{
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
    {
        const auto p = make (t, {}, kRate, 64);
        const auto share = [&] (const Buffer& x, bool guard)
        {
            double best = 1e9; // of many short runs: other programs on the machine only ever add
            for (int k = 0; k < (guard ? 20 : 1); ++k)
            {
                Stereo out { x, x };
                const auto start = std::chrono::steady_clock::now();
                run (*p, out, x, kRate, 64, 120, [] (std::size_t) {});
                best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / (static_cast<double> (x.size()) / kRate));
            }
            return 100 * best;
        };
        const auto name = std::string (pedalInfo (t).name);
        // Prints. It fails only at four times the target, because the machines that build this are shared and slow.
        const double busy = share (guitar (1.8), true);
        std::cout << "    " << name << ": " << busy << " % of a core (target 1.5)\n";
        CHECK (busy < 4 * 1.5);
        share (silence (30), false);
        // Without the guard, so that a denormal would show in the time
        const auto quiet = silence (4);
        Stereo out { quiet, quiet };
        Context c;
        c.clean = quiet.data();
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t at = 0; at < quiet.size(); at += 64) p->process (out.l.data() + at, out.r.data() + at, 64, c);
        const double resting = 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << "    " << name << ", 30 s after the last note, without a denormal guard: " << resting << " % (target 0.3)\n";
        CHECK (resting < 4 * 0.3);
        CHECK (out.l == quiet && out.r == quiet);
        // And it wakes as if nothing had been
        auto x = guitar (2);
        const auto again = play (*p, x), fresh = play (*make (t, { { Drift, t == PedalType::Kaiku ? 0.0 : 0.4 } }), x);
        CHECK_NEAR (name + ", level after waking, dB", rmsDb (again.l) - rmsDb (fresh.l), 0, 0.5);
    }
}

TEST ("space", "the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
    {
        for (const bool menus : { false, true })
        {
            const auto render = [&] (int block)
            {
                const auto p = make (t, {}, kRate, 1024);
                Stereo out { x, x };
                tkt::Rng rng (4);
                run (*p, out, x, kRate, block, 120, [&] (std::size_t at)
                {
                    if (at % 4096 != 0) return;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (menus ? kPedalSlots : pedalInfo (t).numKnobs));
                    const float v = rng.uniform();
                    p->setParam (k, k < kMaxKnobs ? v : menuValue (static_cast<int> (v * 3)));
                });
                return out;
            };
            const auto steady = render (1024);
            double most = 0;
            for (const int block : { 1, 16, 64, 512 })
            {
                const auto heard = render (block);
                for (std::size_t i = 0; i < x.size(); ++i) most = std::max ({ most, std::abs (static_cast<double> (heard.l[i] - steady.l[i])), std::abs (static_cast<double> (heard.r[i] - steady.r[i])) });
            }
            // The fade of a menu adds its steps up in floats from block to block.
            CHECK_NEAR (std::string (pedalInfo (t).name) + (menus ? ", knobs and menus" : ", knobs") + ", largest difference", most, 0, menus ? 1e-5 : 0);
        }
    }
}

TEST ("space", "the same sound at every rate")
{
    // The third octaves of the wet sound of one noise, the noise being under 9 kHz at every rate
    std::vector<measure::Band> first[2];
    for (const double rate : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        for (const auto t : { PedalType::Kaiku, PedalType::Usva })
        {
            auto x = silence (6, rate);
            tkt::Rng rng (2);
            for (int k = 0; k < 600; ++k) ping (x, 0.008 * k, 60 * std::exp2 (7 * static_cast<double> (rng.uniform())), 0.1, rate);
            const auto p = make (t, { { t == PedalType::Kaiku ? static_cast<int> (EchoBlend) : static_cast<int> (PlateBlend), 1 }, { t == PedalType::Kaiku ? static_cast<int> (Repeats) : static_cast<int> (Decay), 0.6 } }, rate);
            const auto out = play (*p, x, rate);
            auto bands = measure::thirdOctaves (out.l, rate);
            auto& reference = first[t == PedalType::Usva];
            if (reference.empty()) { reference = bands; continue; }
            double most = 0, where = 0;
            for (std::size_t i = 0; i < std::min (bands.size(), reference.size()); ++i)
                if (bands[i].hz > 75 && bands[i].hz < 7000)
                    if (const double by = std::abs (bands[i].db - reference[i].db); by > most) { most = by; where = bands[i].hz; }
            std::cout << "    " << pedalInfo (t).name << " at " << rate << " Hz, at " << where << " Hz\n";
            CHECK_NEAR ("  the most a third of an octave differs from 48 kHz, dB", most, 0, 1);
        }
}

TEST ("space", "anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
        for (const auto t : { PedalType::Kaiku, PedalType::Usva })
        {
            const auto p = make (t, {}, rate, 512);
            CHECK (p->latencySamples() == 0);
            tkt::Rng rng (static_cast<std::uint64_t> (rate));
            Buffer l (512), r (512), clean (512);
            double peak = 0;
            int bad = 0, allocations = 0;
            for (int done = 0; done < 15 * rate;)
            {
                const int n = static_cast<int> (rng.uniform() * 513);
                const float loud = rng.uniform() < 0.3f ? 1.0f : rng.uniform() < 0.3f ? 0.0f : 0.1f;
                for (std::size_t i = 0; i < 512; ++i) l[i] = clean[i] = loud * rng.bipolar(), r[i] = loud * rng.bipolar();
                if (rng.uniform() < 0.01f) l[0] = std::numeric_limits<float>::quiet_NaN(), r[0] = std::numeric_limits<float>::infinity();
                if (rng.uniform() < 0.01f) clean[0] = std::numeric_limits<float>::quiet_NaN();
                {
                    const AllocationCounter counter;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (kPedalSlots));
                    p->setParam (k, rng.uniform() < 0.01f ? std::numeric_limits<float>::quiet_NaN() : k < kMaxKnobs ? rng.uniform() : menuValue (static_cast<int> (rng.uniform() * 3)));
                    Context c;
                    c.sampleRate = rate;
                    c.bpm = 20 + 400 * static_cast<double> (rng.uniform());
                    c.clean = clean.data();
                    p->process (l.data(), r.data(), n, c);
                    allocations += counter.count();
                }
                for (int i = 0; i < n; ++i)
                    for (const float v : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] })
                        if (! std::isfinite (v)) ++bad; else peak = std::max (peak, std::abs (static_cast<double> (v)));
                done += n;
            }
            std::cout << "    " << pedalInfo (t).name << " at " << rate << " Hz: peak " << 20 * std::log10 (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
            CHECK (bad == 0 && allocations == 0 && peak < 8);
        }
}

TEST ("space", "no click while the knobs are swept")
{
    // A tone, because it hides nothing. Each knob goes through its whole range twice a second, in the steps a host makes, and then jumps.
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
        for (int k = 0; k < pedalInfo (t).numKnobs; ++k)
        {
            const auto x = sine (220, 8, 0.15f);
            const auto p = make (t, { { t == PedalType::Kaiku ? static_cast<int> (EchoBlend) : static_cast<int> (PlateBlend), 0.5 } });
            Stereo out { x, x };
            run (*p, out, x, kRate, 64, 120, [&] (std::size_t at)
            {
                const double s = static_cast<double> (at) / kRate;
                if (s >= 2 && s < 5) p->setParam (k, static_cast<float> (0.5 + 0.5 * std::sin (2 * std::numbers::pi * 2 * s)));
                else if (s >= 5 && at % 9600 == 0) p->setParam (k, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
            });
            const auto found = measure::clicks (measure::Signal (out.l).subspan (4800), kRate);
            CHECK_NEAR (std::string (pedalInfo (t).name) + " " + std::string (pedalInfo (t).knobs[static_cast<std::size_t> (k)].name) + ", clicks", static_cast<double> (found.size()), 0, 0);
            for (std::size_t i = 0; i < std::min<std::size_t> (3, found.size()); ++i) std::cout << "      at " << found[i].seconds + 0.1 << " s, " << found[i].stepDb << " dB\n";
        }
    // And the switches, every 700 ms
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
        for (int m = 0; m < pedalInfo (t).numMenus; ++m)
        {
            const auto x = sine (220, 8, 0.15f);
            const auto p = make (t, {});
            Stereo out { x, x };
            int place = 0;
            run (*p, out, x, kRate, 64, 120, [&] (std::size_t at) { if (at > 0 && at % 33600 == 0) p->setParam (menuIndex (m), menuValue (place++ % pedalInfo (t).menus[static_cast<std::size_t> (m)].count)); });
            CHECK_NEAR (std::string (pedalInfo (t).name) + " " + std::string (pedalInfo (t).menus[static_cast<std::size_t> (m)].name) + ", clicks", static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size()), 0, 0);
        }
}

TEST ("space", "a twin goes on exactly as the first one")
{
    const auto x = guitar (4);
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
    {
        const auto a = make (t, {}, kRate, 64), b = make (t, {}, kRate, 64);
        a->setParam (0, 0.8f);
        play (*a, x);
        {
            const AllocationCounter counter;
            CHECK (b->copyStateFrom (*a));
            CHECK (counter.count() == 0);
        }
        a->setParam (1, 0.7f);
        b->setParam (1, 0.7f);
        const auto one = play (*a, x), two = play (*b, x);
        CHECK (one.l == two.l && one.r == two.r);
    }
}

TEST ("space", "after reset() or prepare() it is as new, to the last bit")
{
    const auto x = guitar (4);
    for (const auto t : { PedalType::Kaiku, PedalType::Usva })
    {
        const Turns most = t == PedalType::Kaiku ? Turns { { Drift, 1 }, { Repeats, 0.8 }, { EchoBlend, 0.5 } } : Turns { { Decay, 0.9 }, { PlateBlend, 0.5 } };
        const auto p = make (t, most);
        const auto first = play (*p, x);
        for (const bool prepared : { false, true })
        {
            // Something else in between, and everything turned there and back
            for (int k = 0; k < pedalInfo (t).numKnobs; ++k) p->setParam (k, 0.77f);
            play (*p, guitar (3, kRate, 0.9f), kRate, 64, 173);
            for (int k = 0; k < pedalInfo (t).numKnobs; ++k) p->setParam (k, pedalInfo (t).knobs[static_cast<std::size_t> (k)].def);
            for (const auto& k : most) p->setParam (k.knob, static_cast<float> (k.value));
            if (prepared) p->prepare (kRate, 512); else p->reset();
            const auto again = play (*p, x);
            CHECK (again.l == first.l && again.r == first.r);
        }
    }
}

TEST ("space", "how long a tail lasts is told right")
{
    constexpr double never = std::numeric_limits<double>::infinity();
    const auto told = [] (PedalType t, const Turns& turns)
    {
        std::array<float, static_cast<std::size_t> (kPedalSlots)> set {};
        for (int k = 0; k < pedalInfo (t).numKnobs; ++k) set[static_cast<std::size_t> (k)] = pedalInfo (t).knobs[static_cast<std::size_t> (k)].def;
        for (const auto& k : turns) set[static_cast<std::size_t> (k.knob)] = k.knob >= kMaxKnobs ? menuValue (static_cast<int> (k.value)) : static_cast<float> (k.value);
        return tailSeconds (t, set);
    };
    CHECK (told (PedalType::Napa, {}) == 0 && told (PedalType::Usva, { { PlateBlend, 0 } }) == 0);
    CHECK (told (PedalType::Usva, { { 6, 1 } }) == never);
    CHECK (told (PedalType::Kaiku, { { 7, 1 }, { Repeats, 1 } }) == never && told (PedalType::Kaiku, { { 7, 0 }, { Repeats, 1 } }) < 1000);
    CHECK_NEAR ("Plate at Decay 1, s", told (PedalType::Usva, { { 6, 2 }, { Decay, 1 } }), 31.5, 0.5);
    // 60 dB under the start of the tail, at the time that is told and not long before
    struct Case { PedalType type; Turns turns; };
    for (const auto& c : { Case { PedalType::Usva, { { 6, 0 }, { Decay, 0.6 }, kWetPlate } }, Case { PedalType::Usva, { { 6, 2 }, { Decay, 0.6 }, kWetPlate } },
                           Case { PedalType::Kaiku, { { 7, 0 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } }, Case { PedalType::Kaiku, { { 7, 1 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } } })
    {
        const double seconds = told (c.type, c.turns);
        auto x = silence (0.5 + seconds + 1);
        for (std::size_t i = 0; i < kRate / 2; ++i) x[i] = 0.03f * static_cast<float> (std::sin (2 * std::numbers::pi * 400 * static_cast<double> (i) / kRate));
        const auto out = play (*make (c.type, c.turns), x);
        const double loud = level (out.l, 0.3, 0.5), then = level (out.l, 0.5 + seconds, 1 + seconds), before = level (out.l, 0.5 + 0.5 * seconds, 1 + 0.5 * seconds);
        std::cout << "    " << pedalInfo (c.type).name << ": told " << seconds << " s; there it is " << then - loud << " dB, and halfway " << before - loud << " dB\n";
        CHECK (then - loud < -52 && before - loud > -52);
    }
}

TEST ("space", "what rings goes on when the mode changes, the pedal is switched off or is moved")
{
    auto x = guitar (6);
    for (std::size_t i = 48000; i < x.size(); ++i) x[i] = 0;
    struct Case { const char *name, *menu, *on, *knob; float voice, other, value; };
    for (const auto& c : { Case { "Kaiku", "ped_kaiku_1_voice", "ped_kaiku_1_on", "ped_kaiku_1_repeats", 1, 0, 0.7f }, Case { "Usva", "ped_usva_1_mode", "ped_usva_1_on", "ped_usva_1_decay", 2, 0, 0.6f } })
    {
        const std::string id = c.name[0] == 'K' ? "kaiku.1" : "usva.1";
        const auto render = [&] (int what)
        {
            Engine e;
            e.setParam (ParamId::AmpOn, 0);
            e.setParam (ParamId::CabOn, 0);
            e.setBoard (board (id + " napa.1 |"));
            e.setPedalParam (findPedalParam (c.menu), c.voice);
            e.setPedalParam (findPedalParam (c.knob), c.value);
            e.prepare (kRate, 64);
            Stereo out { x, x };
            for (std::size_t at = 0; at < x.size(); at += 64)
            {
                if (at == 72000)
                {
                    if (what == 1) e.setPedalParam (findPedalParam (c.menu), c.other);
                    if (what == 2) e.setPedalParam (findPedalParam (c.on), 0);
                    if (what == 3) e.setBoard (board ("napa.1 " + id + " |"));
                    if (what == 4) e.setBoard (board ("napa.1 |"));
                }
                e.process (out.l.data() + at, out.r.data() + at, 64, { 120, static_cast<double> (at) / 24000, true });
            }
            return out;
        };
        const auto steady = render (0);
        const char* names[] { "", "another voice", "switched off", "moved", "taken off" };
        for (int what = 1; what <= 4; ++what)
        {
            const auto heard = render (what);
            Buffer d (x.size());
            for (std::size_t i = 0; i < d.size(); ++i) d[i] = heard.l[i] - steady.l[i];
            CHECK_NEAR (std::string (c.name) + ", " + names[what] + ": difference in what rings, dB", level (d, 1.5, 6) - level (steady.l, 1.5, 6), -100, 60);
            const auto found = measure::clicks (measure::Signal (heard.l).subspan (67200, 24000), kRate), before = measure::clicks (measure::Signal (steady.l).subspan (67200, 24000), kRate);
            CHECK (found.size() <= before.size());
        }
    }
}
