#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include "space/Space.h"
#include "unique/Strokes.h"
#include "unique/Strings.h"
#include "unique/Unique.h"
#include "unique/Whisper.h"
#include <tkt/DenormalGuard.h>
#include <chrono>
#include <complex>
#include <filesystem>
#include <future>
#include <limits>
#include <map>
#include <numbers>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

namespace {

constexpr int kRate = 48000;
constexpr double kPi = std::numbers::pi;
enum { Amount, Pressure, Whistle, Valve, Tone, Blend };

struct Turn { int knob; double value; };
using Turns = std::vector<Turn>;
const Turn kWet { Blend, 1 }, kNoWhistle { Whistle, 0 }, kNoValve { Valve, 0 }, kNoSteam { Amount, 0 }, kLoco { 6, 1 };

std::unique_ptr<Processor> make (const Turns& turns = {}, double rate = kRate, int block = 512)
{
    auto p = makePedal (PedalType::Hoyry);
    p->prepare (rate, block);
    for (const auto& k : turns) p->setParam (k.knob, k.knob >= kMaxKnobs ? menuValue (static_cast<int> (k.value)) : static_cast<float> (k.value));
    p->reset();
    return p;
}

template <typename Each>
void run (Processor& p, Stereo& out, const Buffer& clean, double rate, int block, Each&& each)
{
    const tkt::DenormalGuard guard;
    for (std::size_t at = 0; at < out.l.size(); at += static_cast<std::size_t> (block))
    {
        Context c;
        c.sampleRate = rate;
        c.beat = static_cast<double> (at) / rate * 2;
        c.playing = true;
        c.clean = clean.data() + at;
        each (at, c);
        p.process (out.l.data() + at, out.r.data() + at, static_cast<int> (std::min (out.l.size() - at, static_cast<std::size_t> (block))), c);
    }
}
Buffer play (Processor& p, const Buffer& x, double rate = kRate, int block = 64)
{
    Stereo out { x, x };
    run (p, out, x, rate, block, [] (std::size_t, Context&) {});
    return out.l;
}
Buffer silence (double seconds, double rate = kRate) { return Buffer (static_cast<std::size_t> (seconds * rate), 0.0f); }

/** A plucked string from sines: harmonics that fall by 1/k, the high ones dying sooner, and a little noise of the pick.
    `cents` bends it. `about` -18 dBFS rms near its start. */
template <typename Cents>
void pluck (Buffer& x, double at, double seconds, double hz, Cents&& cents, double rate = kRate, float loud = 0.17f)
{
    tkt::Rng rng (static_cast<std::uint64_t> (hz + at * 1000));
    std::vector<double> phase (40);
    for (auto& p : phase) p = static_cast<double> (rng.uniform());
    const auto from = static_cast<std::size_t> (at * rate), n = static_cast<std::size_t> (seconds * rate);
    double pick = 0;
    std::vector<double> size (phase.size()), fall (phase.size());
    const int count = static_cast<int> (std::min (static_cast<double> (phase.size()), 9000 / hz));
    for (std::size_t k = 0; k < phase.size(); ++k)
    {
        size[k] = 1 / static_cast<double> (k + 1);
        fall[k] = std::exp (-1 / ((4.0 / (1 + 0.12 * static_cast<double> (k))) * rate));
    }
    for (std::size_t i = 0; i < n && from + i < x.size(); ++i)
    {
        const double t = static_cast<double> (i) / rate, now = hz * std::exp2 (cents (t) / 1200) / rate;
        double y = 0;
        for (std::size_t k = 0; k < static_cast<std::size_t> (count); ++k)
        {
            phase[k] += now * static_cast<double> (k + 1);
            phase[k] -= std::floor (phase[k]);
            y += size[k] * std::sin (2 * kPi * phase[k]);
            size[k] *= fall[k];
        }
        pick += (static_cast<double> (rng.bipolar()) - pick) * 0.5;
        y = y * std::min (1.0, t / 0.002) + 0.8 * pick * std::exp (-t / 0.004);
        x[from + i] += loud * static_cast<float> (y * std::min (1.0, (seconds - t) / 0.006));
    }
}
void pluck (Buffer& x, double at, double seconds, double hz, double rate = kRate) { pluck (x, at, seconds, hz, [] (double) { return 0.0; }, rate); }

double level (const Buffer& x, double from, double to, double rate = kRate)
{
    return measure::rmsDb (measure::Signal (x).subspan (static_cast<std::size_t> (from * rate), static_cast<std::size_t> ((to - from) * rate)));
}
std::vector<double> powers (const Buffer& x, double from, std::size_t n, std::size_t window, double rate = kRate)
{
    std::vector<std::complex<double>> z (n);
    const auto start = static_cast<std::size_t> (std::max (0.0, from) * rate);
    for (std::size_t i = 0; i < window && start + i < x.size(); ++i)
        z[i] = static_cast<double> (x[start + i]) * (0.5 - 0.5 * std::cos (2 * kPi * static_cast<double> (i) / static_cast<double> (window)));
    measure::fft (z);
    std::vector<double> p (n / 2);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm (z[i]);
    return p;
}
constexpr double cents30 = 1.01748;

/** How much more energy lies within 30 cents of these partials than between them, dB, from half under the first to half over the last. */
double inTune (const std::vector<double>& p, const std::vector<double>& partials, double low, double high, double rate = kRate)
{
    const double per = rate / (2.0 * static_cast<double> (p.size()));
    double in = 1e-30, out = 1e-30;
    for (std::size_t i = static_cast<std::size_t> (low / per); i < static_cast<std::size_t> (high / per); ++i)
    {
        const double hz = static_cast<double> (i) * per;
        bool near = false;
        for (const double q : partials) near = near || (hz < q * cents30 + 0.8 && hz > q / cents30 - 0.8);
        (near ? in : out) += p[i];
    }
    return 10 * std::log10 (in / out);
}

/** The pitch of a noise with harmonics, from the sum of many like it at the same moment: the one whose first ten harmonics catch most. */
double noisePitch (const std::vector<double>& p, double about, double reach, double rate = kRate)
{
    const double per = rate / (2.0 * static_cast<double> (p.size()));
    double best = 0, at = 0;
    for (double c = -reach; c <= reach; c += 2)
    {
        double sum = 0;
        for (int k = 2; k <= 12; ++k)
        {
            const double bin = k * about * std::exp2 (c / 1200) / per;
            const auto i = static_cast<std::size_t> (bin);
            if (i + 1 >= p.size()) break;
            sum += std::sqrt (p[i] + (p[i + 1] - p[i]) * (bin - static_cast<double> (i)));
        }
        if (sum > best) { best = sum; at = c; }
    }
    return at;
}

struct Take { std::string name; Buffer x; };
/** 48 kHz mono recordings of a direct guitar, at -18 dBFS rms, from the folder POLJIN_DI. */
std::vector<Take> takes()
{
    std::vector<Take> all;
    if (const char* folder = std::getenv ("POLJIN_DI"); folder != nullptr)
        for (const auto& f : std::filesystem::directory_iterator (folder))
            if (f.path().extension() == ".wav") all.push_back ({ f.path().stem().string(), tkt::readWav (f.path().string()).channels[0] });
    if (all.empty()) all.push_back ({ "a string by a formula", guitar (12) });
    std::sort (all.begin(), all.end(), [] (const Take& a, const Take& b) { return a.name < b.name; });
    for (auto& t : all)
    {
        const auto gain = static_cast<float> (std::pow (10, (-18 - rmsDb (t.x)) / 20));
        for (auto& v : t.x) v *= gain;
    }
    return all;
}

} // namespace

TEST ("unique", "silence in, silence out, and an end after a note")
{
    for (const bool loco : { false, true })
    {
        const auto p = make ({ { 6, loco ? 1.0 : 0.0 }, { Amount, 1 }, { Whistle, 1 }, { Valve, 1 } });
        const auto quiet = silence (3);
        CHECK (play (*p, quiet) == quiet);
        auto x = silence (6);
        pluck (x, 0.5, 2, 220);
        const auto out = play (*p, x);
        std::size_t last = 0;
        for (std::size_t i = 0; i < out.size(); ++i) if (out[i] != 0) last = i;
        const double after = static_cast<double> (last) / kRate - 2.5;
        CHECK_NEAR (std::string (loco ? "Locomotive" : "Kettle") + ": s until every sample is 0", after, 0.5, 0.5);
    }
}

TEST ("unique", "blend: the untouched sound is on time, and no comb with the steam")
{
    auto x = silence (13);
    for (int k = 0; k < 12; ++k) pluck (x, k, 0.98, 110 * std::exp2 (k * 5 % 24 / 12.0));
    CHECK (play (*make ({ { Blend, 0 } }), x) == x);
    const auto wet = play (*make ({ kWet, { Amount, 1 }, kNoWhistle, kNoValve }), x), both = play (*make ({ { Blend, 0.5 }, { Amount, 1 }, kNoWhistle, kNoValve }), x);
    double most = 0;
    for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, std::abs (static_cast<double> (both[i] - wet[i] - x[i])));
    CHECK_NEAR ("both together less the steam and the input, largest", most, 0, 2e-6);
    // Would they add up to a comb? The likeness of the steam and the input at any distance up to 40 ms.
    const std::size_t n = std::size_t { 1 } << 20;
    std::vector<std::complex<double>> a (n), b (n);
    for (std::size_t i = 0; i < x.size(); ++i) { a[i] = static_cast<double> (x[i]); b[i] = static_cast<double> (wet[i]); }
    measure::fft (a);
    measure::fft (b);
    double aa = 0, bb = 0;
    for (std::size_t i = 0; i < n; ++i) { aa += std::norm (a[i]); bb += std::norm (b[i]); a[i] *= std::conj (b[i]); }
    measure::fft (a, true);
    double like = 0;
    for (std::size_t i = 0; i < 1920; ++i) like = std::max ({ like, std::abs (a[i]), std::abs (a[n - 1 - i]) });
    CHECK_NEAR ("most alike at any distance within 40 ms", like / std::sqrt (aa * bb), 0, 0.12);
}

TEST ("unique", "the steam stands on the note's harmonics")
{
    for (const int note : { 40, 45, 52, 57, 64, 70, 76, 83, 88 })
    {
        const double hz = 440 * std::exp2 ((note - 69) / 12.0);
        auto x = silence (6.5);
        pluck (x, 0.1, 6.3, hz);
        const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve }), x);
        std::vector<double> partials, sum (32768);
        const int count = std::min (20, static_cast<int> (8000 / hz));
        for (int k = 1; k <= count; ++k) partials.push_back (k * hz);
        for (const double from : { 1.0, 1.7, 2.4, 3.1, 3.8, 4.5 }) { const auto p = powers (wet, from, 65536, 65536); for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += p[i]; }
        const double by = inTune (sum, partials, 0.5 * hz, (count + 0.5) * hz);
        std::cout << "    " << hz << " Hz: within 30 cents " << by << " dB over between (target 10)" << (by < 10 ? "  FAILED" : "") << "\n";
        CHECK (by >= 10);
    }
}

TEST ("unique", "the steam follows a bend and a vibrato")
{
    // Many of the same, so that the noise evens out. The steam's pitch every 10 ms, from windows of 43 ms.
    for (const double hz : { 196.0, 440.0 })
        for (const bool vibrato : { false, true })
        {
            const auto cents = [&] (double t) { return vibrato ? 50 * std::sin (2 * kPi * 5.5 * std::max (0.0, t - 0.3)) : 200 * steam::smoothstep (0.4, 0.65, t) - 200 * steam::smoothstep (0.9, 1.1, t); };
            constexpr int times = 24;
            constexpr double each = 1.4;
            auto x = silence (times * each);
            for (int k = 0; k < times; ++k) pluck (x, k * each, 1.38, hz, cents);
            const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve }), x);
            std::vector<double> t, heard;
            for (double at = 0.30; at < 1.25; at += 0.010)
            {
                std::vector<double> sum (8192);
                for (int k = 0; k < times; ++k) { const auto p = powers (wet, k * each + at - 1024.0 / kRate, 16384, 2048); for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += p[i]; }
                t.push_back (at);
                heard.push_back (noisePitch (sum, hz, 300));
            }
            double least = 1e9, lag = 0, worst = 0;
            for (double late = -0.01; late < 0.08; late += 0.001)
            {
                double squares = 0, most = 0;
                for (std::size_t i = 0; i < t.size(); ++i) { const double off = heard[i] - cents (t[i] - late); squares += off * off; most = std::max (most, std::abs (off)); }
                if (squares < least) { least = squares; lag = late; worst = most; }
            }
            const auto name = std::to_string (static_cast<int> (hz)) + " Hz, " + (vibrato ? "vibrato" : "bend");
            std::cout << "    " << name << ": rms " << std::sqrt (least / static_cast<double> (t.size())) << " cents\n";
            CHECK_NEAR (name + ", late by ms", 1000 * lag, 20, 20);
            CHECK_NEAR (name + ", farthest off, cents", worst, 0, 25);
        }
}

TEST ("unique", "the whistle is in tune, and fades from note to note")
{
    for (const int note : { 40, 52, 59, 64, 71, 76, 83, 88 })
    {
        const double hz = 440 * std::exp2 ((note - 69) / 12.0);
        auto x = silence (5);
        pluck (x, 0.1, 4.8, hz);
        const auto wet = play (*make ({ kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
        const auto p = powers (wet, 3, 1 << 18, 65536);
        const auto top = static_cast<double> (std::max_element (p.begin(), p.end()) - p.begin()) * kRate / (1 << 18);
        const double times = std::round (top / hz);
        CHECK_NEAR ("on harmonic " + std::to_string (static_cast<int> (times)) + " of " + std::to_string (hz) + " Hz, cents", 1200 * std::log2 (top / (times * hz)), 0, 10);
    }
    // Legato: the next note comes without a stroke
    auto x = silence (7);
    pluck (x, 0.1, 6.8, 330, [] (double t) { return t < 3 ? 0.0 : 300.0; });
    const auto wet = play (*make ({ kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
    double before = level (wet, 2.8, 3.0), least = 0, quickest = 0, was = before;
    for (double t = 3.0; t < 3.6; t += 0.005) { const double now = level (wet, t, t + 0.005); least = std::min (least, now - before); quickest = std::max (quickest, was - now); was = now; }
    std::cout << "    a note changes: the whistle falls by " << -least << " dB, at most " << quickest << " dB in 5 ms, and is back at " << level (wet, 4.6, 5.0) - before << " dB\n";
    CHECK (least < -35 && quickest < 25);
    CHECK_NEAR ("clicks", static_cast<double> (measure::clicks (wet, kRate).size()), 0, 0);
}

TEST ("unique", "the steam steps back for the pick")
{
    for (const double gap : { 0.0, 0.25 })
    {
        auto x = silence (17);
        const double notes[] { 220, 262, 330, 294, 440, 392 };
        for (int k = 0; k < 16; ++k) pluck (x, 0.2 + k, 1 - gap, notes[k % 6]);
        const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve }), x);
        double first = 0, later = 0;
        for (int k = 1; k < 16; ++k) { first += std::pow (10, level (wet, 0.2 + k, 0.23 + k) / 10); later += std::pow (10, level (wet, 0.4 + k, 0.65 + k) / 10); }
        const double by = 10 * std::log10 (first / later);
        std::cout << "    " << (gap > 0 ? "after a rest" : "tied") << ": the first 30 ms are " << by << " dB against 200 to 450 ms (target -9)\n";
        CHECK (by <= -9);
    }
}

TEST ("unique", "pressure grows while a note is held and leaks in a rest")
{
    double before = 99;
    for (const double knob : { 0.0, 0.5, 1.0 })
    {
        // How much louder the steam gets against the note, the mean of eight
        std::vector<double> steam (48);
        constexpr double each = 8;
        auto x = silence (4 * each);
        for (int k = 0; k < 4; ++k) pluck (x, k * each, 5, 247);
        const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve, { Pressure, knob } }), x);
        for (std::size_t i = 0; i < steam.size(); ++i)
        {
            double w = 0, d = 0;
            for (int k = 0; k < 4; ++k) { const double t = k * each + 0.1 * static_cast<double> (i); w += std::pow (10, level (wet, t, t + 0.1) / 10); d += std::pow (10, level (x, t, t + 0.1) / 10); }
            steam[i] = 10 * std::log10 (w / d);
        }
        const auto over = [&] (std::size_t a, std::size_t b) { double s = 0; for (auto i = a; i < b; ++i) s += steam[i]; return s / static_cast<double> (b - a); };
        const double end = over (36, 48), start = steam[1];
        double full = 0;
        for (std::size_t i = 1; i + 2 < steam.size(); ++i) if (over (i, i + 3) > end - 1.5) { full = 0.1 * static_cast<double> (i + 1); break; }
        std::cout << "    Pressure " << knob << ": from " << start << " to " << end << " dB against the note, there after about " << full << " s\n";
        CHECK (end - start > 5 && full < before && full > 0.2 && full < 3.6);
        before = full;
    }
    // After rests of different length
    std::cout << "    steam of the next note after a rest of";
    double last = 99;
    for (const double rest : { 0.05, 0.3, 1.0 })
    {
        double sum = 0;
        for (int k = 0; k < 6; ++k)
        {
            auto x = silence (4);
            pluck (x, 0.01 * k, 2, 247);
            pluck (x, 2 + 0.01 * k + rest, 0.6, 262);
            const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve }), x);
            sum += std::pow (10, level (wet, 2.1 + rest + 0.01 * k, 2.3 + rest + 0.01 * k) / 10);
        }
        const double now = 10 * std::log10 (sum / 6);
        std::cout << " " << rest << " s: " << now << " dBFS";
        CHECK (now < last + 0.3);
        last = now;
    }
    std::cout << "\n";
}

TEST ("unique", "a chord gets steam at its own partials, and no whistle")
{
    const std::vector<std::vector<int>> chords { { 40, 47, 52 }, { 40, 47, 52, 56, 59, 64 }, { 45, 52, 57, 60, 64 }, { 52, 59 }, { 55, 59, 62 }, { 57, 62 }, { 60, 64, 67 }, { 50, 57, 62, 65 } };
    const auto hz = [] (int n) { return 440 * std::exp2 ((n - 69) / 12.0); };
    const auto whistle = [&] (const std::vector<int>& notes)
    {
        auto x = silence (4);
        for (const int n : notes) pluck (x, 0.1 + 0.004 * (n % 5), 3.8, hz (n));
        const auto wet = play (*make ({ kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
        double most = -200;
        for (double t = 0.1; t < 3.7; t += 0.1) most = std::max (most, level (wet, t, t + 0.1) - level (x, t, t + 0.1));
        return most;
    };
    double single = 0;
    for (const int n : { 52, 59, 64, 71 }) single += whistle ({ n }) / 4;
    std::cout << "    whistle against the input: a single note " << single << " dB\n";
    for (const auto& c : chords)
    {
        std::string name;
        for (const int n : c) name += (name.empty() ? "" : "+") + std::to_string (n);
        const double by = whistle (c) - single;
        std::cout << "    " << name << ": loudest whistle " << by << " dB against a single note's (target -20)\n";
        CHECK (by <= -20);
        auto x = silence (6.5);
        std::vector<double> partials;
        for (const int n : c)
        {
            pluck (x, 0.1, 6.3, hz (n));
            for (int k = 1; k * hz (n) < 3000; ++k) partials.push_back (k * hz (n));
        }
        const auto wet = play (*make ({ kWet, kNoWhistle, kNoValve }), x);
        std::vector<double> sum (32768);
        for (const double from : { 1.0, 1.7, 2.4, 3.1, 3.8, 4.5 }) { const auto p = powers (wet, from, 65536, 65536); for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += p[i]; }
        // White noise would give this:
        const double flat = inTune (std::vector<double> (32768, 1.0), partials, 100, 3000), by3 = inTune (sum, partials, 100, 3000);
        double least = 99, most = -99;
        for (double t = 1; t < 5; t += 0.15) { const double d = level (wet, t, t + 0.15) - level (x, t, t + 0.15); least = std::min (least, d); most = std::max (most, d); }
        std::cout << "      near the chord's partials " << by3 << " dB over between them (white noise " << flat << "), steam moves by " << most - least << " dB\n";
        CHECK (by3 > flat + 6);
    }
}

TEST ("unique", "the locomotive's puffs are in time")
{
    // At 90 bpm, and from second 6 at 140. Where the steam jumps up, against the song's eighths.
    std::map<int, std::vector<double>> rise;
    std::vector<double> grid;
    for (int k = 0; 6.0 * k / 18 < 5.99; ++k) grid.push_back (k / 3.0);
    for (double t = 6; t < 11.8; t += 60 / 140.0 / 2) grid.push_back (t);
    std::vector<double> power (static_cast<std::size_t> (12 * 1000));
    for (int seed = 0; seed < 12; ++seed)
    {
        auto x = silence (12);
        pluck (x, 0.01 * seed, 11.9, 200 + 10 * seed);
        const auto p = make ({ kWet, kNoWhistle, kNoValve, kLoco });
        Stereo out { x, x };
        run (*p, out, x, kRate, 64, [&] (std::size_t at, Context& c)
        {
            const double t = static_cast<double> (at) / kRate;
            c.bpm = t < 6 ? 90 : 140;
            c.beat = t < 6 ? t * 1.5 : 9 + (t - 6) * 140 / 60;
        });
        for (std::size_t i = 0; i < power.size(); ++i)
        {
            double a = 0;
            for (std::size_t j = 0; j < 48; ++j) { const auto s = static_cast<double> (out.l[i * 48 + j]); a += s * s; }
            power[i] += a / std::pow (10, level (x, std::min (11.4, std::floor (static_cast<double> (i) / 500) / 2), std::min (11.4, std::floor (static_cast<double> (i) / 500) / 2) + 0.5) / 10);
        }
    }
    double worst = 0, deep = 0;
    int used = 0;
    for (const double t : grid)
    {
        if (t < 1) continue;
        const auto at = static_cast<int> (std::lround (t * 1000));
        double top = 0, floor = 1e30;
        for (int i = at; i < at + 40; ++i) top = std::max (top, power[static_cast<std::size_t> (i)]);
        for (int i = at - 20; i < at; ++i) floor = std::min (floor, power[static_cast<std::size_t> (i)]);
        int up = at - 25;
        while (up < at + 40 && power[static_cast<std::size_t> (up)] < 0.25 * top) ++up;
        worst = std::max (worst, std::abs (up + 0.5 - t * 1000));
        deep += 10 * std::log10 (top / floor);
        ++used;
    }
    CHECK_NEAR ("farthest puff from its eighth, ms, over a change from 90 to 140 bpm", worst, 0, 5);
    std::cout << "      " << used << " puffs, " << deep / used << " dB between a puff and the gap before it\n";
}

TEST ("unique", "as loud as what goes in, at the default knobs")
{
    const auto all = takes();
    for (const bool loco : { false, true })
    {
        double low = 99, high = -99;
        for (const auto& t : all)
        {
            const double by = rmsDb (play (*make ({ { 6, loco ? 1.0 : 0.0 } }), t.x)) - rmsDb (t.x);
            low = std::min (low, by);
            high = std::max (high, by);
        }
        CHECK_NEAR (std::string (loco ? "Locomotive" : "Kettle") + ", " + std::to_string (all.size()) + " takes: least dB", low, 0, 1);
        CHECK_NEAR ("  most dB", high, 0, 1);
    }
    // How loud the steam is against the note, all of it and over 2 kHz
    for (const auto& t : all)
    {
        if (all.size() > 1 && t.name != "P3_10" && t.name != "P3_09" && t.name != "P2_Bendings" && t.name != "P2_Vibrato") continue;
        std::cout << "    " << t.name << ", steam against the input, dB (over 2 kHz):";
        const auto over = [] (const Buffer& x) { double s = 0; for (const auto& b : measure::thirdOctaves (x, kRate)) if (b.hz > 1900) s += std::pow (10, b.db / 10); return 10 * std::log10 (s); };
        const auto wet = play (*make ({ kWet }), t.x);
        std::cout << " " << rmsDb (wet) - rmsDb (t.x) << " (" << over (wet) - over (t.x) << ")";
        std::cout << "\n";
    }
}

TEST ("unique", "cost, and rest in silence")
{
    const auto p = make ({}, kRate, 64);
    for (const bool chords : { false, true })
    {
        auto x = silence (3);
        pluck (x, 0, 3, 247);
        if (chords) { pluck (x, 0, 3, 311); pluck (x, 0, 3, 370); }
        double best = 1e9, block = 1e9;
        for (int k = 0; k < 8; ++k)
        {
            Stereo out { x, x };
            auto last = std::chrono::steady_clock::now();
            const auto start = last;
            double most = 0;
            run (*p, out, x, kRate, 64, [&] (std::size_t, Context&) { const auto now = std::chrono::steady_clock::now(); most = std::max (most, std::chrono::duration<double> (now - last).count()); last = now; });
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 3);
            block = std::min (block, most);
        }
        std::cout << "    " << (chords ? "a chord: " : "a note: ") << 100 * best << " % of a core (target 1.5), the longest block " << 100 * block * 750 << " % of its time\n";
        CHECK (100 * best < 4 * 1.5);
    }
    const auto quiet = silence (4);
    play (*p, quiet);
    Stereo out { quiet, quiet };
    const auto start = std::chrono::steady_clock::now();
    Context c;
    c.clean = quiet.data();
    for (std::size_t at = 0; at < quiet.size(); at += 64) p->process (out.l.data() + at, out.r.data() + at, 64, c); // no denormal guard
    std::cout << "    at rest without a denormal guard: " << 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() << " %\n";
}

TEST ("unique", "no false tones")
{
    // Only one curve bends a tone: the overtones. It is measured without the noise, together with the tone that it is added to.
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        for (const double about : { 440.0, 1477.0, 2791.0, 3300.0, 4603.0, 6101.0, 8887.0 })
        {
            const double hz = measure::aliasTestFrequency (about, rate);
            steam::Overtones over;
            over.prepare (rate);
            Buffer out;
            for (std::size_t i = 0; i < 48000 + measure::kAliasLength; ++i)
            {
                const double x = 0.2 * std::sin (2 * kPi * hz * static_cast<double> (i) / rate), y = x + over (x);
                if (i >= 48000) out.push_back (static_cast<float> (y));
            }
            const auto found = measure::aliasing (out, rate, hz);
            std::cout << "    " << rate << " Hz, a tone of " << hz << " Hz: worst " << found.worstDb << " dB at " << found.worstHz << " Hz (target -70)\n";
            CHECK (found.worstDb < -70);
        }
}

TEST ("unique", "the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    const auto render = [&] (int block)
    {
        const auto p = make ({}, kRate, 1024);
        Stereo out { x, x };
        tkt::Rng rng (4);
        run (*p, out, x, kRate, block, [&] (std::size_t at, Context&)
        {
            if (at % 4096 != 0) return;
            const int k = static_cast<int> (rng.uniform() * static_cast<float> (kPedalSlots));
            const float to = rng.uniform();
            p->setParam (k, k < kMaxKnobs ? to : menuValue (static_cast<int> (to * 3)));
        });
        return out;
    };
    const auto steady = render (1024);
    for (const int block : { 1, 16, 64, 512 })
    {
        const auto heard = render (block);
        double most = 0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, std::abs (static_cast<double> (heard.l[i] - steady.l[i])));
        CHECK_NEAR (std::to_string (block) + ": largest difference", most, 0, 1e-5);
    }
}

TEST ("unique", "the same character at every rate")
{
    std::vector<measure::Band> first;
    for (const double rate : { 48000.0, 44100.0, 192000.0 })
    {
        auto x = silence (60, rate); // long, because narrow noise needs time to show its mean
        for (int k = 0; k < 40; ++k) pluck (x, 1.5 * k, 1.45, 440 * std::exp2 ((k * 7 % 24 - 17) / 12.0), rate);
        const auto wet = play (*make ({ kWet, kNoWhistle }, rate), x, rate);
        const auto bands = measure::thirdOctaves (wet, rate);
        if (first.empty()) { first = bands; continue; }
        double most = 0, where = 0;
        for (std::size_t i = 0; i < std::min (bands.size(), first.size()); ++i)
            if (bands[i].hz > 400 && bands[i].hz < 11000)
                if (const double by = std::abs (bands[i].db - first[i].db); by > most) { most = by; where = bands[i].hz; }
        CHECK_NEAR ("at " + std::to_string (static_cast<int> (rate)) + " Hz: most a third of an octave differs from 48 kHz, dB (at " + std::to_string (static_cast<int> (where)) + " Hz)", most, 0, 2);
    }
}

TEST ("unique", "anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
    {
        const auto p = make ({}, rate, 512);
        CHECK (p->latencySamples() == 0);
        tkt::Rng rng (static_cast<std::uint64_t> (rate));
        Buffer l (512), r (512), clean (512);
        double peak = 0;
        int bad = 0, allocations = 0;
        for (int done = 0; done < 20 * rate;)
        {
            const int n = static_cast<int> (rng.uniform() * 513);
            const float loud = rng.uniform() < 0.05f ? 16.0f : rng.uniform() < 0.3f ? 1.0f : rng.uniform() < 0.3f ? 0.0f : 0.1f;
            const float turn = 0.001f + 0.1f * rng.uniform();
            const bool tone = rng.uniform() < 0.5f;
            for (std::size_t i = 0; i < 512; ++i) l[i] = clean[i] = loud * (tone ? std::sin (turn * static_cast<float> (i)) : rng.bipolar()), r[i] = loud * rng.bipolar();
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
                for (const float s : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] })
                    if (! std::isfinite (s)) ++bad; else peak = std::max (peak, std::abs (static_cast<double> (s)));
            done += n;
        }
        std::cout << "    " << rate << " Hz: peak " << 20 * std::log10 (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
        CHECK (bad == 0 && allocations == 0 && peak < 200);
    }
}

TEST ("unique", "a twin goes on exactly as the first one, and reset() makes it new")
{
    const auto x = guitar (3);
    const Turns turns { { Whistle, 1 }, { Valve, 1 } };
    const auto a = make (turns), b = make (turns);
    const auto first = play (*a, x);
    {
        const AllocationCounter counter;
        CHECK (b->copyStateFrom (*a));
        CHECK (counter.count() == 0);
    }
    CHECK (play (*a, x) == play (*b, x));
    a->reset();
    CHECK (play (*a, x) == first);
}

TEST ("unique", "no click while the knobs and menus are swept")
{
    // A held tone. In the steam alone a click would hide, so the noise is as low as at the default, and the untouched tone is there.
    auto x = silence (8);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.15f * static_cast<float> (std::sin (2 * kPi * 220 * static_cast<double> (i) / kRate) * std::min (1.0, static_cast<double> (i) / 4800));
    const auto count = [&] (auto&& each)
    {
        const auto p = make();
        Stereo out { x, x };
        run (*p, out, x, kRate, 64, [&] (std::size_t at, Context&) { each (*p, at); });
        return static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size());
    };
    const double still = count ([] (Processor&, std::size_t) {});
    std::cout << "    clicks that are found while nothing is turned: " << still << "\n";
    for (int k = 0; k < 6; ++k)
        CHECK_NEAR (std::string (pedalInfo (PedalType::Hoyry).knobs[static_cast<std::size_t> (k)].name) + ", clicks", count ([&] (Processor& p, std::size_t at)
        {
            const double s = static_cast<double> (at) / kRate;
            if (s >= 2 && s < 5) p.setParam (k, static_cast<float> (0.5 + 0.5 * std::sin (2 * kPi * 2 * s)));
            else if (s >= 5 && at % 9600 == 0) p.setParam (k, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
        }), 0, 0);
    int place = 0;
    CHECK_NEAR ("Mode, clicks", count ([&] (Processor& p, std::size_t at) { if (at > 0 && at % 33600 == 0) p.setParam (menuIndex (0), menuValue (place++ % 2)); }), 0, 0);
}

TEST ("unique", "what it hears in real playing")
{
    // Prints. How often it finds one note, how often the answer jumps an octave and back within 100 ms, and how often a string is struck.
    for (const auto& t : takes())
    {
        steam::Pitch pitch;
        steam::Hand hand;
        pitch.prepare (kRate);
        hand.prepare (kRate);
        int heard = 0, single = 0, struck = 0, let = 0, octaves = 0;
        std::vector<double> way;
        for (const float x : t.x)
        {
            hand.write (x);
            struck += hand.takeStruck();
            let += hand.takeLet();
            if (! pitch.write (x, hand.level() > steam::Hand::kFloor)) continue;
            ++heard;
            single += pitch.single();
            way.push_back (pitch.single() ? pitch.hz() : 0);
        }
        for (std::size_t i = 25; i + 25 < way.size(); ++i)
            if (way[i] > 0 && way[i - 1] > 0 && std::abs (std::abs (std::log2 (way[i] / way[i - 1])) - 1) < 0.04)
                for (std::size_t k = 1; k < 25; ++k) if (way[i + k] > 0 && std::abs (std::log2 (way[i + k] / way[i - 1])) < 0.04) { ++octaves; break; }
        std::cout << "    " << t.name << ", " << static_cast<double> (t.x.size()) / kRate << " s: one note " << 100.0 * single / std::max (1, heard) << " % of the time, " << octaves << " octave jumps and back, " << struck << " strokes, " << let << " let go\n";
    }
}

//==============================================================================
// What Kaamos, Kantele and Järvenjää have in common with every pedal

namespace {

/** One place of a pedal's first menu. */
struct Place { PedalType type; int mode; };
const std::vector<Place>& places()
{
    static const std::vector<Place> all { { PedalType::Kaamos, 0 }, { PedalType::Kaamos, 1 }, { PedalType::Kantele, 0 }, { PedalType::Kantele, 1 }, { PedalType::Jarvenjaa, 0 }, { PedalType::Jarvenjaa, 1 } };
    return all;
}
std::string nameOf (const Place& p) { const auto& i = pedalInfo (p.type); return std::string (i.name) + " " + std::string (i.menus[0].places[static_cast<std::size_t> (p.mode)]); }
int blendOf (PedalType t) { return pedalInfo (t).numKnobs - 1; }
std::unique_ptr<Processor> make (const Place& at, const Turns& turns = {}, double rate = kRate, int block = 512)
{
    auto p = makePedal (at.type);
    p->prepare (rate, block);
    p->setParam (menuIndex (0), menuValue (at.mode));
    for (const auto& k : turns) p->setParam (k.knob, k.knob >= kMaxKnobs ? menuValue (static_cast<int> (k.value)) : static_cast<float> (k.value));
    p->reset();
    return p;
}
Stereo both (Processor& p, const Buffer& x, double rate = kRate, int block = 64)
{
    Stereo out { x, x };
    run (p, out, x, rate, block, [] (std::size_t, Context&) {});
    return out;
}
double hzOf (double midi) { return 440 * std::exp2 ((midi - 69) / 12); }
void chord (Buffer& x, double at, double seconds, const std::vector<int>& notes, double rate = kRate)
{
    int k = 0;
    for (const int n : notes) pluck (x, at + 0.004 * k++, seconds, hzOf (n), [] (double) { return 0.0; }, rate, 0.17f / std::sqrt (static_cast<float> (notes.size())));
}
/** Chords and single notes from sines, 9 seconds, and picks from sines too, so that it is the same sound at every rate. */
const Buffer& song (double rate = kRate, int higher = 0)
{
    static std::map<std::pair<double, int>, Buffer> made;
    if (const auto it = made.find ({ rate, higher }); it != made.end()) return it->second;
    const auto pluck = [] (Buffer& x, double at, double seconds, double hz, double rate, double loud = 0.17)
    {
        tkt::Rng rng (static_cast<std::uint64_t> (hz + at * 1000));
        struct Wave { double hz, size, phase, falls; std::complex<double> now, step; };
        std::vector<Wave> waves;
        for (int k = 1; k <= 40 && k * hz < 9000; ++k) waves.push_back ({ k * hz, 1.0 / k, static_cast<double> (rng.uniform()), 4.0 / (1 + 0.12 * (k - 1)), {}, {} });
        for (int k = 0; k < 60; ++k) waves.push_back ({ 800 * std::exp2 (3.6 * static_cast<double> (rng.uniform())), 0.09, static_cast<double> (rng.uniform()), 0.004, {}, {} });
        for (auto& w : waves) { w.now = std::polar (w.size, 2 * kPi * w.phase); w.step = std::polar (std::exp (-1 / (w.falls * rate)), 2 * kPi * w.hz / rate); }
        for (std::size_t i = 0, from = static_cast<std::size_t> (at * rate); static_cast<double> (i) < seconds * rate && from + i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / rate;
            double y = 0;
            for (auto& w : waves) if (t < 12 * w.falls) { y += w.now.imag(); const double a = w.now.real(), b = w.now.imag(), c = w.step.real(), d = w.step.imag(); w.now = { a * c - b * d, a * d + b * c }; }
            x[from + i] += static_cast<float> (loud * y * std::min ({ 1.0, t / 0.002, (seconds - t) / 0.006 }));
        }
    };
    const auto chord = [&] (Buffer& x, double at, double seconds, const std::vector<int>& notes, double rate)
    {
        int k = 0;
        for (const int n : notes) pluck (x, at + 0.004 * k++, seconds, hzOf (n + higher), rate, 0.17 / std::sqrt (static_cast<double> (notes.size())));
    };
    auto x = silence (9, rate);
    chord (x, 0.2, 1.4, { 45, 52, 57, 60, 64 }, rate);
    for (int k = 0; k < 6; ++k) pluck (x, 1.7 + 0.35 * k, 0.33, hzOf (69 + higher + 3 * (k % 3)), rate);
    chord (x, 3.9, 1.2, { 41, 48, 53, 57 }, rate);
    for (int k = 0; k < 4; ++k) chord (x, 5.2 + 0.25 * k, 0.24, { 43, 50, 55 }, rate);
    pluck (x, 6.3, 1.5, hzOf (76 + higher), rate);
    return made[{ rate, higher }] = x;
}
double loudness (const Stereo& s) { return 10 * std::log10 ((std::pow (10, rmsDb (s.l) / 10) + std::pow (10, rmsDb (s.r) / 10)) / 2); }
Buffer middle (const Stereo& s) { auto m = s.l; for (std::size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.l[i] + s.r[i]); return m; }

} // namespace

//==============================================================================
// When a string is struck: what Kaamos, Kantele and Järvenjää begin with

namespace {
/** One change in the sound that may be a stroke. Over kSure it is one, and under kPerhaps none; between them nothing is asked. */
struct Onset { double seconds, change; };
constexpr double kSure = 4, kPerhaps = 2;

/** A slow reference that hears the whole take: how much louder a sixth of an octave is on average in the 50 ms after a moment than in the 50 ms before it,
    dB, against the loudest of the next tenth of a second. A string that was stopped and struck again at once doesn't show there, but as a jump of the
    level. Nothing that is 28 dB softer than the loud parts of the take is sure. It has its own errors: a fast bend is a change as well. */
std::vector<Onset> onsets (const Buffer& x)
{
    constexpr std::size_t window = 2400, n = 4096, hop = 120, lead = 30, wide = window / hop, gap = 1;
    std::vector<double> hann (window);
    for (std::size_t i = 0; i < window; ++i) hann[i] = 0.5 - 0.5 * std::cos (2 * kPi * (static_cast<double> (i) + 0.5) / window);
    std::vector<std::pair<std::size_t, std::size_t>> bands;
    for (double hz = 75; hz < 9000; hz *= std::exp2 (1 / 6.0))
    {
        const auto from = static_cast<std::size_t> (std::ceil (hz / std::exp2 (1 / 12.0) * n / kRate)), to = static_cast<std::size_t> (hz * std::exp2 (1 / 12.0) * n / kRate);
        if (to >= from) bands.push_back ({ from, to });
    }
    const std::size_t count = x.size() / hop;
    std::vector<std::vector<double>> power (count + 2 * lead); // of the window that begins at (i - lead) * hop
    for (std::size_t i = 0; i < power.size(); ++i)
    {
        std::vector<std::complex<double>> z (n);
        for (std::size_t k = 0; k < window; ++k) if (const auto at = i * hop + k; at >= lead * hop && at - lead * hop < x.size()) z[k] = hann[k] * static_cast<double> (x[at - lead * hop]);
        measure::fft (z);
        for (const auto& [from, to] : bands)
        {
            double sum = 0;
            for (auto k = from; k <= to; ++k) sum += std::norm (z[k]);
            power[i].push_back (sum / static_cast<double> (to - from + 1) / (window * window / 16.0));
        }
    }
    std::vector<Onset> all;
    for (std::size_t i = wide + gap; i + gap < count; ++i)
    {
        const auto &before = power[lead + i - wide - gap], &after = power[lead + i + gap];
        double top = 0, sum = 0, weights = 0;
        for (std::size_t k = 0; k <= 36 && lead + i + gap + k < power.size(); k += 4) for (const double p : power[lead + i + gap + k]) top = std::max (top, p);
        const double least = std::max (1e-3 * top, 1e-10);
        for (std::size_t b = 0; b < bands.size(); ++b)
        {
            const double weight = std::clamp ((10 * std::log10 ((after[b] + 1e-14) / top) + 42) / 24, 0.0, 1.0);
            sum += weight * std::clamp (10 * std::log10 ((after[b] + least) / (before[b] + least)), -3.0, 20.0);
            weights += weight;
        }
        all.push_back ({ static_cast<double> (i * hop) / kRate, *std::max_element (after.begin(), after.end()) < 1e-7 ? 0 : sum / std::max (weights, 6.0) });
    }
    // The highest within 50 ms, and of its top the end: there the stroke has just begun
    std::vector<Onset> found;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        bool best = all[i].change >= 1.5;
        for (std::size_t k = i > 20 ? i - 20 : 0; best && k < std::min (all.size(), i + 21); ++k) best = all[k].change < all[i].change || (all[k].change == all[i].change && k >= i);
        if (! best) continue;
        auto one = all[i];
        for (std::size_t k = i; k < std::min (all.size(), i + 20) && all[k].change >= 0.85 * all[i].change; ++k) one.seconds = all[k].seconds;
        if (found.empty() || one.seconds - found.back().seconds > 0.04) found.push_back (one);
        else if (one.change > found.back().change) found.back() = one;
    }

    std::vector<double> sums { 0 }, levels;
    for (const float v : x) sums.push_back (sums.back() + static_cast<double> (v) * static_cast<double> (v));
    const double lasts = static_cast<double> (x.size()) / kRate;
    const auto loud = [&] (double from, double to)
    {
        const auto place = [&] (double t) { return static_cast<std::size_t> (std::clamp (t, 0.0, lasts) * kRate); };
        const auto a = place (from), b = place (to);
        return 10 * std::log10 ((sums[b] - sums[a]) / static_cast<double> (std::max<std::size_t> (1, b - a)) + 1e-12);
    };
    for (double t = 0; t + 0.05 < lasts; t += 0.05) levels.push_back (loud (t, t + 0.05));
    std::sort (levels.begin(), levels.end());
    const double loudParts = levels[levels.size() * 9 / 10];
    for (auto& o : found) if (loud (o.seconds + 0.005, o.seconds + 0.055) < loudParts - 28) o.change = std::min (o.change, 3.0);
    std::vector<std::pair<double, double>> jumps;
    for (double t = 0.02; t + 0.1 < lasts; t += 0.0025)
        if (const double by = loud (t, t + 0.015) - loud (t - 0.015, t); by > 6 && loud (t, t + 0.05) > loudParts - 16) jumps.push_back ({ t, by });
    for (const auto& [t, by] : jumps)
    {
        bool best = true, there = false;
        for (const auto& [u, other] : jumps) if (std::abs (u - t) < 0.04 && (other > by || (other == by && u < t))) best = false;
        if (! best) continue;
        const double change = by > 9 ? kSure + 1 : kPerhaps + 0.5;
        for (auto& o : found) if (std::abs (o.seconds - t) < 0.04 && o.change >= kPerhaps) { there = true; if (o.change < kSure) o.change = std::max (o.change, change); }
        if (! there) found.push_back ({ t, change });
    }
    return found;
}
std::vector<double> strokesIn (const Buffer& x)
{
    ear::Strokes hand;
    hand.prepare (kRate);
    std::vector<double> at;
    for (std::size_t i = 0; i < x.size(); ++i) { hand.write (x[i]); if (hand.takeStruck()) at.push_back (static_cast<double> (i) / kRate); }
    return at;
}
/** Does a stroke that was heard belong to that one? */
bool belong (double heard, double stroke) { return heard - stroke > -0.035 && heard - stroke < 0.045; }
}

TEST ("unique", "strokes: heard on time over strings that ring, and a hand on the strings is none")
{
    // Every stroke is known here. What has to be heard with it: single notes under a ringing chord, the same chord again and again.
    struct Scene { const char* name; Buffer x; std::vector<double> strokes; int misses, extra; };
    std::vector<Scene> scenes;
    tkt::Rng rng (8);
    const auto noise = [&] (Buffer& x, double at, double loud, double lasts) { for (std::size_t i = 0; i < 2400; ++i) x[static_cast<std::size_t> (at * kRate) + i] += static_cast<float> (loud * std::exp (-static_cast<double> (i) / kRate / lasts)) * rng.bipolar(); };
    // A string that has rung for a moment holds little over 1.5 kHz, and the pick makes a noise that does.
    const auto older = [] (Buffer& x) { tkt::tone::Biquad f; f.c = tkt::tone::lowPass (1500, 0.7, kRate); for (auto& v : x) v = static_cast<float> (f (tkt::tone::D2 (static_cast<double> (v))).left()); };
    {
        Scene s { "a tune over a chord that rings", silence (9), {}, 0, 0 };
        chord (s.x, 0.3, 8, { 45, 52, 57 });
        s.strokes = { 0.3 };
        for (int k = 0; k < 20; ++k)
        {
            const double at = 1 + 0.37 * k;
            s.strokes.push_back (at);
            pluck (s.x, at, 0.36, hzOf (std::array { 69, 72, 71, 76, 74, 79, 77 }[static_cast<std::size_t> (k % 7)]));
        }
        older (s.x);
        for (const double at : s.strokes) noise (s.x, at, 0.08, 0.003);
        scenes.push_back (std::move (s));
    }
    {
        Scene s { "one chord, 4 times a second", silence (9), {}, 0, 0 };
        for (int k = 0; k < 32; ++k) { s.strokes.push_back (0.3 + 0.25 * k); chord (s.x, 0.3 + 0.25 * k, 0.24, { 43, 50, 55, 59 }); }
        older (s.x);
        for (const double at : s.strokes) noise (s.x, at, 0.08, 0.003);
        scenes.push_back (std::move (s));
    }
    {
        // The pick touches the string 50 ms before every stroke, and a hand stops them all
        Scene s { "a touch before each stroke, and a hand after it", silence (9), {}, 0, 2 };
        for (int k = 0; k < 12; ++k)
        {
            const double at = 0.4 + 0.7 * k;
            s.strokes.push_back (at);
            noise (s.x, at - 0.05, 0.004, 0.004);
            chord (s.x, at, 0.45, { 45 + k % 5, 52 + k % 5, 57 + k % 5 });
            noise (s.x, at + 0.445, 0.02, 0.006);
        }
        scenes.push_back (std::move (s));
    }
    for (const auto& s : scenes)
    {
        const auto heard = strokesIn (s.x);
        int missed = 0, extra = 0;
        double latest = 0;
        for (const double at : s.strokes)
        {
            const auto it = std::find_if (heard.begin(), heard.end(), [&] (double t) { return t > at - 0.002 && t < at + 0.045; });
            if (it == heard.end()) ++missed; else latest = std::max (latest, 1000 * (*it - at));
        }
        for (const double t : heard) extra += std::none_of (s.strokes.begin(), s.strokes.end(), [&] (double at) { return t > at - 0.002 && t < at + 0.045; });
        std::cout << "    " << s.name << ": " << s.strokes.size() << " strokes, " << missed << " missed, " << extra << " heard that are none, the latest " << latest << " ms after it\n";
        CHECK (missed <= s.misses && extra <= s.extra);
    }
}

TEST ("unique", "strokes: on real takes, against a slow reference")
{
    if (std::getenv ("POLJIN_DI") == nullptr) { std::cout << "    no recordings here\n"; return; }
    auto all = takes();
    std::erase_if (all, [] (const Take& t) { return ! t.name.starts_with ("P3"); });
    std::vector<std::future<std::vector<Onset>>> work;
    for (const auto& t : all) work.push_back (std::async (std::launch::async, [&t] { return onsets (t.x); }));
    int sure = 0, missed = 0, heard = 0, wrong = 0;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const auto truth = work[i].get();
        const auto at = strokesIn (all[i].x);
        int s = 0, m = 0, w = 0;
        for (const auto& o : truth) if (o.change >= kSure) { ++s; m += std::none_of (at.begin(), at.end(), [&] (double t) { return belong (t, o.seconds); }); }
        for (const double t : at) w += t > 0.05 && std::none_of (truth.begin(), truth.end(), [&] (const Onset& o) { return o.change >= kPerhaps && belong (t, o.seconds); });
        std::cout << "    " << all[i].name << ": " << s << " sure strokes, " << m << " missed; " << at.size() << " heard, " << w << " of them false\n";
        sure += s; missed += m; heard += static_cast<int> (at.size()); wrong += w;
    }
    // The detector before this one, a jump of the level or a noise over 3 kHz, missed 194 of 847 and was wrong in 268 of 1134.
    std::cout << "    all: " << missed << " of " << sure << " missed, " << wrong << " of " << heard << " false\n";
    CHECK (all.size() != 12 || (missed <= 97 && wrong <= 134));
}

TEST ("unique", "new pedals: silence in, silence out, and an end after a note")
{
    for (const auto& t : places())
    {
        const auto p = make (t);
        const auto quiet = silence (3);
        const auto none = both (*p, quiet);
        CHECK (none.l == quiet && none.r == quiet);
        const bool held = t.type == PedalType::Kaamos && t.mode == 1;
        auto x = silence (held ? 60 : 30);
        chord (x, 0.2, 2, { 45, 52, 57, 60 });
        const auto out = both (*p, x);
        std::size_t last = 0;
        for (std::size_t i = 0; i < out.l.size(); ++i) if (std::abs (out.l[i]) > 1e-5f) last = i;
        std::cout << "    " << nameOf (t) << ": " << static_cast<double> (last) / kRate - 2.2 << " s until it is under -100 dBFS\n";
        const std::size_t n = out.l.size();
        CHECK (last + 5 * kRate < n);
        CHECK (std::all_of (out.l.end() - kRate, out.l.end(), [] (float v) { return v == 0; }) && std::all_of (out.r.end() - kRate, out.r.end(), [] (float v) { return v == 0; }));
    }
}

TEST ("unique", "new pedals: as loud as what goes in, at the default knobs")
{
    for (const auto& t : places())
    {
        double low = 99, high = -99;
        const auto all = takes();
        for (const auto& take : all)
        {
            const double by = loudness (both (*make (t), take.x)) - rmsDb (take.x);
            if (std::abs (by) > 0.8) std::cout << "      " << take.name << ": " << by << " dB\n";
            low = std::min (low, by);
            high = std::max (high, by);
        }
        CHECK_NEAR (nameOf (t) + ", " + std::to_string (all.size()) + " takes: least dB", low, 0, 1);
        CHECK_NEAR ("  most dB", high, 0, 1);
    }
}

TEST ("unique", "Kaamos: with Blend all up Rise and Hold are as loud as each other")
{
    // Only where a chord is held at all: under single notes alone Hold has nothing to give.
    const auto against = [] (const Buffer& x, double knob, int& held)
    {
        const auto rises = middle (both (*make ({ PedalType::Kaamos, 0 }, { { 4, 1 } }), x)), holds = middle (both (*make ({ PedalType::Kaamos, 1 }, { { 4, 1 }, { 1, knob } }), x));
        double a = 1e-30, b = 1e-30;
        for (double t = 2; t + 2 < static_cast<double> (x.size()) / kRate; t += 2)
            if (level (holds, t, t + 2) > -45) { a += std::pow (10, level (rises, t, t + 2) / 10); b += std::pow (10, level (holds, t, t + 2) / 10); ++held; }
        return 10 * std::log10 (b / a);
    };
    double sum = 0;
    int count = 0;
    for (const auto& t : takes())
    {
        if (t.name.starts_with ("P2")) continue;
        int held = 0;
        const double by = against (t.x, 0.5, held);
        if (held < 4) { std::cout << "      " << t.name << ": nothing is held\n"; continue; }
        if (std::abs (by) > 2.5) std::cout << "      " << t.name << ": " << by << " dB\n";
        sum += by;
        ++count;
    }
    CHECK_NEAR (std::to_string (count) + " takes, Hold against Rise, dB", sum / std::max (1, count), 0, 3);
    auto x = silence (12);
    for (int k = 0; k < 6; ++k) chord (x, 0.2 + 1.9 * k, 1.85, { 45 - k, 52 - k, 57 - k, 60 - k, 64 - k });
    int held = 0;
    for (const double knob : { 0.0, 0.5, 1.0 }) CHECK_NEAR ("strummed chords, the knob Hold at " + std::to_string (knob) + ", Hold against Rise, dB", against (x, knob, held), 0, 3);
}

TEST ("unique", "new pedals: whole in mono, and wide")
{
    for (const auto& t : places())
        for (const auto& take : takes())
        {
            if (take.name.starts_with ("P") && take.name != "P3_09" && take.name != "P3_10") continue;
            for (const bool most : { false, true }) // everything that is wet, at the widest
            {
                Turns turns;
                if (most) turns = { { blendOf (t.type), 1 } };
                if (most && t.type == PedalType::Kaamos) turns.push_back ({ 2, 1 });
                const auto out = both (*make (t, turns), take.x);
                const double lost = loudness (out) - rmsDb (middle (out));
                std::cout << "    " << nameOf (t) << ", " << take.name << (most ? ", all wet and wide" : ", defaults") << ": likeness of the sides " << measure::correlation (out.l, out.r) << "\n";
                CHECK_NEAR ("      dB lost in mono", lost, 1.5, 1.5);
            }
        }
}

TEST ("unique", "new pedals: cost, the longest block, and rest")
{
    for (const auto& t : places())
        for (const double rate : { 48000.0, 192000.0 })
        {
            // Prints. It fails only at four times the target, because the machines that build this are shared and slow.
            const auto p = make (t, {}, rate, 64);
            const auto x = song (rate);
            const std::size_t blocks = x.size() / 64;
            std::vector<double> least (blocks, 1e9);
            for (int k = 0; k < 5; ++k)
            {
                p->reset();
                Stereo out { x, x };
                auto last = std::chrono::steady_clock::now();
                run (*p, out, x, rate, 64, [&] (std::size_t at, Context&)
                {
                    const auto now = std::chrono::steady_clock::now();
                    if (at > 0) least[at / 64 - 1] = std::min (least[at / 64 - 1], std::chrono::duration<double> (now - last).count());
                    last = std::chrono::steady_clock::now();
                });
            }
            least.pop_back();
            double sum = 0, most = 0;
            for (const double v : least) if (v < 1e8) { sum += v; most = std::max (most, v); }
            const double share = 100 * sum / (static_cast<double> (least.size()) * 64 / rate), longest = 100 * most * rate / 64;
            std::cout << "    " << nameOf (t) << " at " << rate << " Hz: " << share << " % of a core (target 1.5 at 48 kHz), the longest block " << longest << " % of its time\n";
            if (rate < 50000) CHECK (share < 4 * 1.5);
            if (rate < 50000) CHECK (longest < 4 * 15);
            both (*p, silence (70, rate), rate);
            const auto quiet = silence (4, rate);
            Stereo out { quiet, quiet };
            Context c;
            c.clean = quiet.data();
            const auto start = std::chrono::steady_clock::now();
            for (std::size_t at = 0; at + 64 <= quiet.size(); at += 64) p->process (out.l.data() + at, out.r.data() + at, 64, c); // no denormal guard
            const double resting = 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            std::cout << "      at rest " << resting << " %\n";
            CHECK (resting < 4 * 0.3 * rate / 48000);
        }
}

TEST ("unique", "new pedals: the same at every block size, whatever is turned")
{
    const auto x = song();
    for (const auto& t : places())
    {
        const auto render = [&] (int block)
        {
            const auto p = make (t, {}, kRate, 1024);
            Stereo out { x, x };
            tkt::Rng rng (4);
            run (*p, out, x, kRate, block, [&] (std::size_t at, Context&)
            {
                if (at % 4096 != 0) return;
                const int k = static_cast<int> (rng.uniform() * static_cast<float> (kPedalSlots));
                const float to = rng.uniform();
                p->setParam (k, k < kMaxKnobs ? to : menuValue (static_cast<int> (to * 14)));
            });
            return out;
        };
        const auto steady = render (1024);
        bool same = true;
        for (const int block : { 1, 16, 64, 512 }) { const auto heard = render (block); same = same && heard.l == steady.l && heard.r == steady.r; }
        std::cout << "    " << nameOf (t) << (same ? ": the same to the last bit\n" : ": DIFFERS\n");
        CHECK (same);
    }
}

TEST ("unique", "new pedals: strokes are heard at every rate alike")
{
    for (const int higher : { 0, 2, 5, -1, 3 })
    {
        std::vector<double> first;
        for (const double rate : { 48000.0, 44100.0, 96000.0, 192000.0 })
        {
            ear::Strokes hand;
            hand.prepare (rate);
            std::vector<double> at;
            const auto& x = song (rate, higher);
            for (std::size_t i = 0; i < x.size(); ++i) { hand.write (x[i]); if (hand.takeStruck()) at.push_back (static_cast<double> (i) / rate); }
            if (first.empty()) { first = at; std::cout << "    " << at.size() << " strokes in a song with 13\n"; for (double t : at) std::cout << " " << t; std::cout << "\n"; }
            bool same = at.size() == first.size();
            for (std::size_t i = 0; same && i < at.size(); ++i) same = std::abs (at[i] - first[i]) < 0.002;
            if (! same) { std::cout << "      at " << rate << " Hz " << at.size() << ":"; for (double t : at) std::cout << " " << t; std::cout << "\n"; }
            CHECK (same);
        }
    }
}

TEST ("unique", "new pedals: the same sound at every rate")
{
    for (const auto& t : places())
    {
        std::vector<measure::Band> first;
        for (const double rate : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            // The same song in five keys, so that not everything hangs on where a few beats between strings meet a frame.
            // Kantele's key is given: when it finds one by itself is as fine as its frames.
            auto x = song (rate);
            for (const int higher : { 2, 5, -1, 3 }) x.insert (x.end(), song (rate, higher).begin(), song (rate, higher).end());
            const auto bands = measure::thirdOctaves (middle (both (*make (t, { { blendOf (t.type), 1 }, { menuIndex (1), 2 } }, rate), x, rate)), rate);
            if (first.empty()) { first = bands; continue; }
            double most = 0, where = 0, top = -200;
            for (const auto& b : first) top = std::max (top, b.db);
            for (std::size_t i = 0; i < std::min (bands.size(), first.size()); ++i)
                if (bands[i].hz > 75 && bands[i].hz < 7000 && first[i].db > top - 45)
                    if (const double by = std::abs (bands[i].db - first[i].db); by > most) { most = by; where = bands[i].hz; }
            CHECK_NEAR (nameOf (t) + " at " + std::to_string (static_cast<int> (rate)) + " Hz: most a third of an octave differs, dB (at " + std::to_string (static_cast<int> (where)) + " Hz)", most, 0, 1.5);
        }
    }
}

TEST ("unique", "new pedals: anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
        for (const auto& t : places())
        {
            const auto p = make (t, {}, rate, 512);
            CHECK (p->latencySamples() == 0);
            tkt::Rng rng (static_cast<std::uint64_t> (rate));
            Buffer l (512), r (512), clean (512);
            double peak = 0;
            int bad = 0, allocations = 0;
            double turn = 0.01;
            for (int done = 0; done < 20 * rate;)
            {
                const int n = static_cast<int> (rng.uniform() * 513);
                const float loud = rng.uniform() < 0.05f ? 16.0f : rng.uniform() < 0.3f ? 1.0f : rng.uniform() < 0.3f ? 0.0f : 0.1f;
                if (rng.uniform() < 0.05f) turn = 2 * kPi * hzOf (40 + static_cast<int> (rng.uniform() * 48)) / rate; // a note of the scale, for the strings
                const bool tone = rng.uniform() < 0.7f;
                for (std::size_t i = 0; i < 512; ++i) l[i] = clean[i] = loud * (tone ? static_cast<float> (std::sin (turn * static_cast<double> (done + static_cast<int> (i)))) : rng.bipolar()), r[i] = tone ? l[i] : loud * rng.bipolar();
                if (rng.uniform() < 0.01f) l[0] = std::numeric_limits<float>::quiet_NaN(), r[0] = std::numeric_limits<float>::infinity();
                if (rng.uniform() < 0.01f) clean[0] = std::numeric_limits<float>::quiet_NaN();
                {
                    const AllocationCounter counter;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (kPedalSlots));
                    p->setParam (k, rng.uniform() < 0.01f ? std::numeric_limits<float>::quiet_NaN() : k < kMaxKnobs ? rng.uniform() : menuValue (static_cast<int> (rng.uniform() * 14)));
                    Context c;
                    c.sampleRate = rate;
                    c.clean = clean.data();
                    p->process (l.data(), r.data(), n, c);
                    allocations += counter.count();
                }
                for (int i = 0; i < n; ++i)
                    for (const float s : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] })
                        if (! std::isfinite (s)) ++bad; else peak = std::max (peak, std::abs (static_cast<double> (s)));
                done += n;
            }
            std::cout << "    " << nameOf (t) << " at " << rate << " Hz: peak " << 20 * std::log10 (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
            CHECK (bad == 0 && allocations == 0 && peak < 200);
        }
}

TEST ("unique", "new pedals: a twin goes on exactly as the first one, and reset() makes it new")
{
    const auto x = song();
    for (const auto& t : places())
    {
        const auto a = make (t), b = make (t);
        const auto first = both (*a, x);
        double micros = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            const AllocationCounter counter;
            const auto start = std::chrono::steady_clock::now();
            CHECK (b->copyStateFrom (*a));
            micros = std::min (micros, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - start).count());
            CHECK (counter.count() == 0);
        }
        const auto one = both (*a, x), two = both (*b, x);
        CHECK (one.l == two.l && one.r == two.r);
        a->reset();
        const auto again = both (*a, x);
        CHECK (again.l == first.l && again.r == first.r);
        std::cout << "    " << nameOf (t) << ": copied in " << micros << " us\n";
        CHECK (micros < 4 * 330); // a block of 64 samples at 192 kHz
    }
}

TEST ("unique", "new pedals: no click on strokes, and none while knobs and menus are turned")
{
    const auto strokes = song();
    auto held = silence (8);
    for (std::size_t i = 0; i < held.size(); ++i) held[i] = 0.15f * static_cast<float> (std::sin (2 * kPi * 220 * static_cast<double> (i) / kRate) * std::min (1.0, static_cast<double> (i) / 4800));
    const auto print = [] (const std::vector<measure::Click>& found) { for (std::size_t i = 0; i < std::min<std::size_t> (4, found.size()); ++i) std::cout << "      at " << found[i].seconds << " s, " << found[i].stepDb << " dBFS\n"; };
    std::cout << "    clicks in what goes in: " << measure::clicks (strokes, kRate).size() << "\n";
    for (const auto& t : places())
    {
        const auto wet = both (*make (t, { { blendOf (t.type), 1 } }), strokes);
        const auto found = measure::clicks (wet.l, kRate);
        CHECK_NEAR (nameOf (t) + ", all wet, chords and notes: clicks", static_cast<double> (found.size()), 0, 0);
        print (found);
        const auto& info = pedalInfo (t.type);
        for (int k = 0; k < info.numKnobs + info.numMenus; ++k)
        {
            const bool menu = k >= info.numKnobs;
            const int slot = menu ? menuIndex (k - info.numKnobs) : k;
            for (const Buffer* x : std::initializer_list<const Buffer*> { &held, &strokes })
            {
                const auto p = make (t, { { blendOf (t.type), 0.7 } });
                Stereo out { *x, *x };
                int place = t.mode;
                run (*p, out, *x, kRate, 64, [&] (std::size_t at, Context&)
                {
                    const double s = static_cast<double> (at) / kRate;
                    if (menu) { if (at > 0 && at % 33600 == 0) p->setParam (slot, menuValue (++place % info.menus[static_cast<std::size_t> (k - info.numKnobs)].count)); }
                    else if (s >= 1 && s < 4) p->setParam (slot, static_cast<float> (0.5 + 0.5 * std::sin (2 * kPi * 2 * s)));
                    else if (s >= 4 && at % 9600 == 0) p->setParam (slot, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
                });
                const auto clicks = measure::clicks (measure::Signal (out.l).subspan (4800), kRate);
                if (! clicks.empty()) std::cout << "    " << nameOf (t) << ", " << (menu ? info.menus[static_cast<std::size_t> (k - info.numKnobs)].name : info.knobs[static_cast<std::size_t> (k)].name) << (x == &held ? ", a held tone" : ", a song") << ": " << clicks.size() << " clicks\n";
                print (clicks);
                CHECK (clicks.empty());
            }
        }
    }
}

TEST ("unique", "new pedals: on, off and moved on a real board, without a click")
{
    auto x = song();
    for (const auto& t : places())
    {
        Engine e;
        e.setParam (ParamId::AmpOn, 0);
        e.setParam (ParamId::CabOn, 0);
        const std::string id (pedalInfo (t.type).id);
        e.setBoard (board ("| " + id + ".1 napa.1"));
        e.setPedalParam (findPedalParam ("ped_" + id + "_1_mode"), static_cast<float> (t.mode));
        e.prepare (kRate, 64);
        Stereo out { x, x };
        int on = 1, moves = 0;
        for (std::size_t at = 0; at < x.size(); at += 64)
        {
            if (at % 38400 == 19200) e.setPedalParam (findPedalParam ("ped_" + id + "_1_on"), static_cast<float> (on = 1 - on));
            if (at % 38400 == 0 && at > 0) { e.setBoard (board (++moves % 2 == 0 ? "| " + id + ".1 napa.1" : "| napa.1 " + id + ".1")); e.collect(); }
            e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (std::min<std::size_t> (64, x.size() - at)), {});
        }
        const auto found = measure::clicks (out.l, kRate);
        CHECK_NEAR (nameOf (t) + ": clicks at 11 switches and 11 moves", static_cast<double> (found.size()), 0, 0);
        for (std::size_t i = 0; i < std::min<std::size_t> (4, found.size()); ++i) std::cout << "      at " << found[i].seconds << " s, " << found[i].stepDb << " dBFS\n";
        CHECK (rmsDb (out.l) > rmsDb (x) - 6);
    }
}

//==============================================================================
// Kaamos

namespace {
const Place kRises { PedalType::Kaamos, 0 }, kHolds { PedalType::Kaamos, 1 };
/** The loudest 5 ms in a stretch, dB. */
double front (const Buffer& x, double from, double to) { double most = -200; for (double t = from; t < to; t += 0.0025) most = std::max (most, level (x, t, t + 0.005)); return most; }
}

TEST ("unique", "Kaamos: the pick is gone, and every chord rises as Rise says")
{
    for (const double rise : { 0.2, 0.4, 0.8 })
    {
        auto x = silence (7);
        chord (x, 0.5, 2.9, { 45, 52, 57, 60, 64 });
        chord (x, 3.5, 3, { 43, 50, 55, 59, 62 });
        for (const double blend : { pedalInfo (PedalType::Kaamos).knobs[4].def + 0.0, 1.0 })
        {
            const auto out = both (*make (kRises, { { 0, rise }, { 4, blend }, { 1, 0 } }), x).l;
            // The first 25 ms of a stroke against what it has become after three quarters of a second
            const auto pick = [&] (const Buffer& y, double at) { return front (y, at, at + 0.025) - level (y, at + 0.75, at + 1.0); };
            const double removed = pick (x, 0.5) - pick (out, 0.5);
            std::cout << "    Rise " << rise << ", Blend " << blend << ": the pick stands " << pick (x, 0.5) << " dB over the chord in front of the pedal and " << pick (out, 0.5) << " dB behind it, so " << removed << " dB less\n";
            CHECK (removed > (blend < 1 ? 16 : 28));
            if (blend < 1) continue;
            double half = 0;
            const double top = level (out, 1.5 + 2 * rise, 1.6 + 2 * rise);
            for (double t = 0.5; t < 6 && half == 0; t += 0.005) if (level (out, t, t + 0.02) > top - 6) half = t - 0.5;
            std::cout << "      half as loud as it gets after " << half << " s\n";
            CHECK (half > 0.25 * 0.09 * std::pow (30, rise) && half < 0.018 + 0.09 * std::pow (30, rise));
        }
    }
}

TEST ("unique", "Kaamos: the pick is gone in real playing too")
{
    // A pick is where the sound over 3 kHz jumps by 12 dB within 10 ms, found with a look at what comes after. Not only the middle one counts: one pick in fifty may
    // still jump by over 6 dB behind the pedal.
    const auto high = [] (const Buffer& x)
    {
        tkt::tone::Biquad a, b;
        a.c = tkt::tone::highPass (3000, 0.54, kRate);
        b.c = tkt::tone::highPass (3000, 1.31, kRate);
        auto y = x;
        for (auto& v : y) v = static_cast<float> (b (a (tkt::tone::D2 (static_cast<double> (v)))).left());
        return y;
    };
    const auto jumps = [&] (const Buffer& x, std::vector<double>& was)
    {
        const auto in3 = high (x), out3 = high (both (*make (kRises, { { 4, 1 }, { 2, 0 } }), x).l);
        std::vector<double> left;
        const double top = rmsDb (in3), seconds = static_cast<double> (x.size()) / kRate;
        for (double t = 0.3; t + 0.1 < seconds; t += 0.005)
            if (const double now = level (in3, t, t + 0.005); now > top && now > level (in3, t - 0.045, t - 0.01) + 12) { was.push_back (now - level (in3, t - 0.045, t - 0.01)); left.push_back (front (out3, t + 0.018, t + 0.045) - level (out3, t - 0.027, t + 0.008)); t += 0.1; }
        std::sort (was.begin(), was.end());
        std::sort (left.begin(), left.end());
        return left;
    };
    const auto tell = [] (const std::string& name, const std::vector<double>& was, const std::vector<double>& left)
    {
        const auto over = std::count_if (left.begin(), left.end(), [] (double v) { return v > 6; });
        std::cout << "    " << name << ", " << left.size() << " picks over 3 kHz stand " << was[was.size() / 2] << " dB over what was there before (the middle one); behind the pedal " << left[left.size() / 2] << " dB, nine of ten under " << left[left.size() * 9 / 10]
                  << " dB, the highest " << left.back() << " dB, over 6 dB " << over << "\n";
        return static_cast<double> (over);
    };
    // By a formula: chords whose highs are gone long before the next one, each with a bright noise of the pick
    for (const double each : { 0.24, 0.33, 0.7 })
    {
        auto x = silence (20);
        tkt::Rng rng (6);
        for (auto& v : x) v = 2e-4f * rng.gaussian(); // what a pickup gives by itself
        for (int k = 0; 0.2 + each * (k + 1) < 20; ++k)
        {
            const double at = 0.2 + each * k;
            for (const int note : { 45, 52, 57, 61 })
                for (int n = 1; n * hzOf (note) < 5000; ++n)
                {
                    const double hz = n * hzOf (note + k % 3), phase = static_cast<double> (rng.uniform()), falls = std::min (2.0, 40 / hz);
                    for (std::size_t i = 0; static_cast<double> (i) < each * kRate; ++i) { const double t = static_cast<double> (i) / kRate; x[static_cast<std::size_t> (at * kRate) + i] += static_cast<float> (0.08 / n * std::exp (-t / falls) * std::sin (2 * kPi * (hz * t + phase)) * std::min ({ 1.0, t / 0.001, (each - t) / 0.004 })); }
                }
            for (std::size_t i = 0; i < 4800 && static_cast<std::size_t> (at * kRate) + i < x.size(); ++i) x[static_cast<std::size_t> (at * kRate) + i] += static_cast<float> (0.06 * std::exp (-static_cast<double> (i) / kRate / 0.012)) * rng.bipolar();
        }
        std::vector<double> was;
        const auto left = jumps (x, was);
        CHECK (left.size() > 15 && tell ("chords every " + std::to_string (each) + " s", was, left) <= 0.02 * static_cast<double> (left.size()));
    }
    if (std::getenv ("POLJIN_DI") == nullptr) { std::cout << "    no recordings here\n"; return; }
    double over = 0, count = 0;
    for (const auto& take : takes())
    {
        std::vector<double> was;
        const auto left = jumps (take.x, was);
        if (left.empty()) continue;
        over += tell (take.name, was, left);
        count += static_cast<double> (left.size());
        CHECK (left[left.size() / 2] < 6);
    }
    std::cout << "    all: " << over << " of " << count << " jump by over 6 dB\n";
    CHECK (over <= 0.02 * count);
}

TEST ("unique", "Kaamos: a new chord rises while the old one fades, without a hole or a bump between them")
{
    // A minor, then F sharp major: they share no note, so each can be measured by itself.
    const std::vector<int> a { 45, 52, 57, 60, 64 }, b { 42, 49, 54, 58, 61 };
    auto x = silence (6);
    chord (x, 0.5, 2, a);
    chord (x, 2.5, 3, b);
    const auto out = both (*make (kRises, { { 4, 1 }, { 2, 0 } }), x).l;
    const auto of = [&] (const std::vector<int>& notes, double at)
    {
        const auto p = powers (out, at - 0.085, 32768, 8192);
        double sum = 1e-30;
        for (const int n : notes) for (std::size_t i = static_cast<std::size_t> ((hzOf (n) - 4) / kRate * 32768); static_cast<double> (i) * kRate / 32768 < hzOf (n) + 4; ++i) sum += p[i];
        return 10 * std::log10 (sum);
    };
    const double before = of (a, 2.3);
    std::cout << "    seconds after the second chord: the old one / the new one, dB against the old one before\n";
    for (const double t : { 0.1, 0.2, 0.4, 0.8, 1.5 }) std::cout << "      " << t << ": " << of (a, 2.5 + t) - before << " / " << of (b, 2.5 + t) - before << "\n";
    CHECK (of (a, 2.55) - before > -4);        // still there while the new one is dark
    CHECK (of (a, 4) - before < -20);          // and gone later
    CHECK (of (b, 3.2) - before > -4);
    // From the strings to the oscillators: a chord that rings on evenly while the clean string says that there is a stroke. Right after
    // it the output has to be the same as if there had been none, wave for wave.
    auto even = silence (3);
    for (const int n : a) for (std::size_t i = 0; i < even.size(); ++i) for (int k = 1; k < 5; ++k) even[i] += static_cast<float> (0.06 / k * std::sin (2 * kPi * k * hzOf (n) * static_cast<double> (i) / kRate + n));
    auto clean = even;
    pluck (clean, 2, 0.05, 2000);
    Stereo played { even, even };
    const auto p = make (kRises, { { 4, 1 }, { 2, 0 }, { 1, 1 }, { 3, 1 } });
    run (*p, played, clean, kRate, 64, [] (std::size_t, Context&) {});
    Stereo without { even, even };
    run (*make (kRises, { { 4, 1 }, { 2, 0 }, { 1, 1 }, { 3, 1 } }), without, even, kRate, 64, [] (std::size_t, Context&) {});
    double own = 0, off = 0;
    for (std::size_t i = 96700; i < 98200; ++i) { const auto a0 = static_cast<double> (played.l[i]), b0 = static_cast<double> (without.l[i]); own += b0 * b0; off += (a0 - b0) * (a0 - b0); }
    std::cout << "    a chord goes from the strings to the oscillators, and 15 to 45 ms after a stroke it is " << 10 * std::log10 (off / own) << " dB away from one without a stroke\n";
    CHECK (10 * std::log10 (off / own) < -15);
}

TEST ("unique", "Kaamos: the held chord stays, in tune and as loud, under single notes that pass it by")
{
    const std::vector<int> notes { 45, 52, 57, 60, 64 };
    for (const bool solo : { false, true })
    {
        auto x = silence (16);
        chord (x, 0.2, 1.6, notes);
        if (solo) for (int k = 0; k < 24; ++k) pluck (x, 2.2 + 0.5 * k, 0.49 + (k % 3 == 0 ? 0.3 : 0), hzOf (std::array { 69, 71, 72, 74, 76, 79, 81 }[static_cast<std::size_t> (k * 3 % 7)]));
        const auto out = both (*make (kHolds, { { 2, 0 } }), x).l;
        auto pad = out;
        const double dry = 1;
        for (std::size_t i = 0; i < x.size(); ++i) pad[i] -= static_cast<float> (dry) * x[i];
        double least = 99, most = -99;
        for (double t = 3; t < 13; t += 0.5) { const double y = level (pad, t, t + 0.5); least = std::min (least, y); most = std::max (most, y); }
        std::cout << "    " << (solo ? "under a solo" : "alone") << ": the pad stands at " << level (pad, 3, 13) << " dBFS, the chord was " << level (x, 0.3, 1.5) << "\n";
        CHECK_NEAR ("      how far its level moves in 10 s, dB", most - least, 1, 1);
        double joint = 0;
        for (double t = 3; t < 13; t += 0.01) joint = std::max (joint, std::abs (level (pad, t, t + 0.04) - level (pad, t + 0.04, t + 0.08)));
        std::cout << "      largest change between two stretches of 40 ms: " << joint << " dB\n";
        // Pitch of each note at the start and ten seconds later
        for (const int n : notes)
        {
            const auto at = [&] (double from)
            {
                const auto p = powers (pad, from, 1 << 18, 96000);
                const double per = kRate / static_cast<double> (1 << 18);
                std::size_t best = static_cast<std::size_t> (hzOf (n) / 1.02 / per);
                for (auto i = best; static_cast<double> (i) * per < hzOf (n) * 1.02; ++i) if (p[i] > p[best]) best = i;
                return 1200 * std::log2 (static_cast<double> (best) * per / hzOf (n));
            };
            CHECK_NEAR ("      note " + std::to_string (n) + ", cents off after 3 s", at (3), 0, 3);
            CHECK_NEAR ("        drift in the next 9 s, cents", at (12) - at (3), 0, 1.5);
        }
    }
    // Another chord does replace it
    auto x = silence (6);
    chord (x, 0.2, 1.8, notes);
    chord (x, 2.2, 1.5, { 42, 49, 54, 58, 61 });
    const auto out = both (*make (kHolds, { { 4, 1 } }), x).l;
    const auto p = powers (out, 4.5, 65536, 65536);
    const auto of = [&] (int n) { double s = 0; for (std::size_t i = static_cast<std::size_t> ((hzOf (n) - 2) / kRate * 65536); static_cast<double> (i) * kRate / 65536 < hzOf (n) + 2; ++i) s += p[i]; return 10 * std::log10 (s + 1e-30); };
    std::cout << "    after a new chord: its root " << of (54) << " dB, that of the old one " << of (57) << " dB\n";
    CHECK (of (54) > of (57) + 40);
}

namespace {
/** Which tones a held chord has, 100 Hz to 2 kHz, as sizes. */
std::vector<double> tonesOf (const Buffer& pad, double from)
{
    auto p = powers (pad, from, 32768, 32768);
    p.resize (1366);
    for (auto& v : p) v = std::sqrt (v);
    return { p.begin() + 68, p.end() };
}
double alike (const std::vector<double>& a, const std::vector<double>& b)
{
    double ab = 0, aa = 1e-30, bb = 1e-30;
    for (std::size_t i = 0; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
    return ab / std::sqrt (aa * bb);
}
/** What Hold adds to the input, with the knob Hold all up. */
Buffer padOver (const Buffer& x, int block = 64)
{
    auto pad = both (*make (kHolds, { { 1, 1 }, { 2, 0 } }), x, block).l;
    for (std::size_t i = 0; i < x.size(); ++i) pad[i] -= x[i];
    return pad;
}
}

TEST ("unique", "Kaamos: a lead whose notes ring into each other leaves the held chord alone, and a strum takes over at once")
{
    for (const auto& [name, first, lead] : { std::tuple { "over E minor", std::vector<int> { 52, 59, 64, 67 }, std::vector<int> { 64, 66, 67, 71, 69, 67, 74, 71, 76, 74, 71, 67 } },
                                             std::tuple { "over an open A", std::vector<int> { 45, 52, 57, 60, 64 }, std::vector<int> { 60, 61, 62, 64, 67, 69, 72, 71, 69, 64, 62, 57 } } })
    {
        auto x = silence (20);
        chord (x, 0.2, 1.8, first);
        for (int k = 0; k < 24; ++k) pluck (x, 2.2 + 0.4 * k, 1.1, hzOf (lead[static_cast<std::size_t> (k) % lead.size()]), [] (double) { return 0.0; }, kRate, 0.09f); // three sound at any time
        const auto pad = padOver (x);
        const auto held = tonesOf (pad, 1.8);
        double least = 1;
        for (double t = 2.6; t < 11.6; t += 0.3) least = std::min (least, alike (held, tonesOf (pad, t)));
        std::cout << "    " << name << ", under 24 overlapping notes the held chord is alike to at least " << least << "\n";
        CHECK (least > 0.9);
    }
    // Any of these takes over, in time
    for (const auto& next : { std::vector<int> { 42, 49, 54, 58, 61 }, std::vector<int> { 43, 50 }, std::vector<int> { 60, 63, 68 }, std::vector<int> { 50, 57, 62, 65 } })
        for (const double wait : { 0.0, 0.031, 0.062 })
        {
            auto x = silence (6);
            chord (x, 0.2, 1.8, { 45, 52, 57, 60, 64 });
            chord (x, 2.4 + wait, 1.5, next);
            const auto pad = padOver (x);
            const auto old = tonesOf (pad, 1.5), now = tonesOf (pad, 4.5);
            std::cout << "    a chord on " << next[0] << ": alike to the old one " << alike (old, now) << "\n";
            CHECK (alike (old, now) < 0.5);
            if (next[0] != 50) continue;
            // When it is there: the D above is far enough from every tone of the old one
            const auto size = [&] (double middle)
            {
                std::complex<double> sum;
                const auto from = static_cast<std::size_t> ((middle - 0.05) * kRate);
                for (std::size_t i = 0; i < 4800; ++i) sum += static_cast<double> (pad[from + i]) * (0.5 - 0.5 * std::cos (2 * tkt::tone::kPi * static_cast<double> (i) / 4800)) * std::polar (1.0, -2 * tkt::tone::kPi * hzOf (62) / kRate * static_cast<double> (i));
                return std::abs (sum);
            };
            const double end = size (4.5);
            double t = 2.4 + wait;
            while (t < 4 && size (t) < 0.1 * end) t += 0.005;
            std::cout << "      it starts " << 1000 * (t - 2.4 - wait) << " ms after its first string\n";
            CHECK (t - 2.4 - wait < 0.35); // two looks have to agree
        }
}

namespace {
/** When a held chord became another one: from then on it is so for half a second at least. */
std::vector<double> changesOf (const Buffer& pad, double from)
{
    std::vector<double> all;
    auto held = tonesOf (pad, from);
    for (double t = from + 0.25, since = -1; t < static_cast<double> (pad.size()) / kRate - 1; t += 0.25)
    {
        auto now = tonesOf (pad, t);
        if (alike (held, now) >= 0.7) { since = -1; continue; }
        if (since < 0) { since = t; continue; }
        all.push_back (since - from);
        held = std::move (now);
        since = -1;
    }
    return all;
}
}

TEST ("unique", "Kaamos: single notes of every kind leave the held chord alone")
{
    // Each by a formula, so that this is heard without recordings too. `partials`: how much louder than 1 / k the odd ones are.
    const auto string = [] (Buffer& x, double at, double seconds, double hz, double bend, double partials)
    {
        std::array<double, 12> phase {};
        for (std::size_t i = 0; static_cast<double> (i) < seconds * kRate; ++i)
        {
            const double t = static_cast<double> (i) / kRate, now = hz * std::exp2 (bend / 12 * steam::smoothstep (0.02, 0.35, t)) / kRate;
            double y = 0;
            for (std::size_t k = 0; k < phase.size(); ++k)
            {
                const double n = static_cast<double> (k + 1);
                phase[k] += now * n;
                y += (k == 0 ? 1 : k == 2 || k == 4 ? partials / n : 0.5 / n) * std::sin (2 * kPi * phase[k]) * std::exp (-t * (0.4 + 0.15 * n));
            }
            x[static_cast<std::size_t> (at * kRate) + i] += static_cast<float> (0.13 * y * std::min ({ 1.0, t / 0.002, (seconds - t) / 0.02 }));
        }
    };
    const auto noise = [] (Buffer& x, double at, double loud, double lasts, tkt::Rng& rng) { for (std::size_t i = 0; i < 4800; ++i) x[static_cast<std::size_t> (at * kRate) + i] += static_cast<float> (loud * std::exp (-static_cast<double> (i) / kRate / lasts)) * rng.bipolar(); };
    struct Scene { const char* name; double bend, partials; bool touches; };
    for (const auto& scene : { Scene { "bends by a whole tone", 2, 0.5, false }, Scene { "bends by two tones", 4, 0.5, false }, Scene { "squeals: partials as loud as their note", 0, 2.8, false }, Scene { "stopped notes, and a hand that touches the strings between them", 0, 0.5, true } })
    {
        tkt::Rng rng (5);
        auto x = silence (22);
        for (auto& v : x) v = 1e-4f * rng.gaussian(); // what a pickup gives by itself
        chord (x, 0.2, 1.8, { 45, 52, 57, 60, 64 });
        for (int k = 0; k < 22; ++k)
        {
            const double at = 2.4 + 0.8 * k;
            string (x, at, scene.touches ? 0.3 : 0.7, hzOf (std::array { 45, 50, 52, 55, 57, 59, 62, 64, 67 }[static_cast<std::size_t> (k * 5 % 9)]), scene.bend, scene.partials);
            noise (x, at, 0.05, 0.003, rng);
            if (scene.touches) for (const double later : { 0.40, 0.55 }) noise (x, at + later, 0.004, 0.02, rng);
        }
        const auto all = changesOf (padOver (x), 1.6);
        std::cout << "    " << scene.name << ": " << all.size() << " changes in 20 s\n";
        CHECK (all.empty());
    }
    if (std::getenv ("POLJIN_DI") == nullptr) { std::cout << "    no recordings here\n"; return; }
    // The last chord of one take is held under every other one
    const auto all = takes();
    const auto chords = std::find_if (all.begin(), all.end(), [] (const Take& t) { return t.name == "P3_09"; });
    if (chords == all.end()) return;
    std::vector<std::future<std::vector<double>>> work;
    const double lead = static_cast<double> (chords->x.size()) / kRate;
    for (const auto& t : all) work.push_back (std::async (std::launch::async, [&] { auto x = chords->x; x.insert (x.end(), t.x.begin(), t.x.end()); return changesOf (padOver (x), lead - 0.3); }));
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const auto& name = all[i].name;
        const auto changes = work[i].get();
        const double minutes = static_cast<double> (all[i].x.size()) / kRate / 60;
        const bool single = name == "P2_Bendings" || name == "P2_Vibrato" || name == "P2_Harmonics" || name == "P2_PinchHarmonics" || name == "P3_10";
        std::cout << "    the last chord of P3_09 under " << name << (single ? ", single notes" : "") << ", " << 60 * minutes << " s: " << changes.size() << " changes:";
        for (const double t : changes) std::cout << " " << t;
        std::cout << "\n";
        if (single) CHECK (static_cast<double> (changes.size()) <= std::max (1.0, minutes));
        if (name == "P3_01" || name == "P3_06" || name == "P3_11") CHECK (changes.size() >= 4); // two strings at once and chords, which it has to follow
    }
}

TEST ("unique", "Kaamos: chords and then a lead, both really played")
{
    const char* folder = std::getenv ("POLJIN_DI");
    if (folder == nullptr) { std::cout << "    no recordings here\n"; return; }
    auto x = tkt::readWav (std::string (folder) + "/P3_09.wav").channels[0];
    const double lead = static_cast<double> (x.size()) / kRate;
    const auto more = tkt::readWav (std::string (folder) + "/P3_10.wav").channels[0];
    x.insert (x.end(), more.begin(), more.end());
    const auto pad = padOver (x);
    const auto held = tonesOf (pad, lead + 0.1);
    double least = 1, at = 0;
    for (double t = lead + 0.5; t < static_cast<double> (x.size()) / kRate - 1; t += 0.25) if (const double a = alike (held, tonesOf (pad, t)); a < least) { least = a; at = t - lead; }
    std::cout << "    the last chord of P3_09 under all of P3_10 (" << static_cast<double> (more.size()) / kRate << " s): alike to at least " << least << ", at " << at << " s\n";
    CHECK (least > 0.9);
}

TEST ("unique", "Kaamos: what is held in real playing, and that it ends when the pedal is switched off")
{
    Engine e;
    e.setParam (ParamId::AmpOn, 0);
    e.setParam (ParamId::CabOn, 0);
    e.setBoard (board ("| kaamos.1"));
    e.setPedalParam (findPedalParam ("ped_kaamos_1_mode"), 1);
    e.setPedalParam (findPedalParam ("ped_kaamos_1_hold"), 1);
    e.prepare (kRate, 64);
    auto x = silence (12);
    chord (x, 0.2, 1.6, { 45, 52, 57, 60, 64 });
    for (int k = 0; k < 18; ++k) pluck (x, 2.2 + 0.5 * k, 0.45, hzOf (69 + k % 3));
    Stereo out { x, x };
    for (std::size_t at = 0; at < x.size(); at += 64)
    {
        if (at == 4 * kRate) e.setPedalParam (findPedalParam ("ped_kaamos_1_on"), 0);
        e.process (out.l.data() + at, out.r.data() + at, 64, {});
    }
    // The low A is in the pad only: what is there besides what goes in
    for (std::size_t i = static_cast<std::size_t> (e.latencySamples()); i < x.size(); ++i) out.l[i] -= x[i - static_cast<std::size_t> (e.latencySamples())];
    const auto low = [&] (double from) { const auto p = powers (out.l, from, 32768, 32768); double s = 1e-30; for (std::size_t i = 70; i < 80; ++i) s += p[i]; return 10 * std::log10 (s); };
    std::cout << "    what the pedal adds, dBFS rms:";
    for (double t = 3; t < 8; t += 0.5) std::cout << " " << t << " s " << level (out.l, t, t + 0.5) << ";";
    std::cout << "\n";
    std::cout << "    the low A while it is held " << low (3) << " dB, 3 s after the switch " << low (7) << " dB\n";
    CHECK (low (7) < low (3) - 50);
    CHECK (level (out.l, 6, 11) < -110);
}

//==============================================================================
// Kantele

namespace {
const Place kScale { PedalType::Kantele, 0 }, kChord { PedalType::Kantele, 1 };
constexpr int kC = 2; ///< C major in the key menu
bool inC (int midi) { return (0b101010110101 >> (midi % 12) & 1) != 0; }
/** How much more energy lies within 20 cents of notes for which `own` says yes than elsewhere, dB, 100 Hz to 2 kHz. */
template <typename Own>
double atNotes (const Buffer& x, double from, Own&& own, double rate = kRate)
{
    const std::size_t n = 1 << 18;
    const auto p = powers (x, from, n, static_cast<std::size_t> (2 * rate), rate);
    double in = 1e-30, out = 1e-30;
    for (auto i = static_cast<std::size_t> (100 * n / rate); i < static_cast<std::size_t> (2000 * n / rate); ++i)
    {
        const double note = 69 + 12 * std::log2 (static_cast<double> (i) * rate / static_cast<double> (n) / 440), nearest = std::round (note);
        const bool near = std::abs (note - nearest) < 0.2 || std::abs (std::exp2 ((note - nearest) / 12) - 1) * static_cast<double> (i) * rate / static_cast<double> (n) < 2;
        (near && own (static_cast<int> (nearest)) ? in : out) += p[i];
    }
    return 10 * std::log10 (in / out);
}
}

TEST ("unique", "Kantele: every string is in tune at every rate")
{
    for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        // All of them woken by a crack of noise, once low and once high, and then left alone
        double worst = 0;
        int heard = 0;
        for (const double range : { 0.0, 0.5, 1.0 })
        {
            auto x = silence (8, rate);
            tkt::Rng rng (3);
            for (int k = 0; k < 900; ++k)
            {
                const double hz = 70 * std::exp2 (6 * static_cast<double> (rng.uniform())), phase = static_cast<double> (rng.uniform());
                for (std::size_t i = 0; i < static_cast<std::size_t> (0.03 * rate); ++i) { const double t = static_cast<double> (i) / rate; x[i + 1000] += static_cast<float> (0.02 * std::sin (kPi * t / 0.03) * std::sin (2 * kPi * (hz * t + phase))); }
            }
            const auto out = both (*make (kScale, { { 4, 1 }, { 2, range }, { 0, 0.7 }, { 7, kC } }, rate), x, rate).l;
            const std::size_t n = 1 << 20;
            const auto p = powers (out, 1.5, n, static_cast<std::size_t> (5 * rate), rate);
            const double per = rate / static_cast<double> (n);
            for (int midi = 45; midi <= 93; ++midi)
            {
                if (! inC (midi) || std::abs (midi - 53 - 27 * range) > 11) continue;
                std::size_t best = static_cast<std::size_t> (hzOf (midi - 0.4) / per);
                for (auto i = best; static_cast<double> (i) * per < hzOf (midi + 0.4); ++i) if (p[i] > p[best]) best = i;
                worst = std::max (worst, std::abs (1200 * std::log2 (static_cast<double> (best) * per / hzOf (midi))));
                ++heard;
            }
        }
        CHECK_NEAR (std::to_string (static_cast<int> (rate)) + " Hz, " + std::to_string (heard) + " strings: the worst is off by cents", worst, 0, 2);
    }
}

TEST ("unique", "Kantele: its strings are tuned to the guitar, at every rate")
{
    const std::vector<int> tune { 57, 60, 64, 67, 69, 72, 64, 60 };
    for (const double rate : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        for (const double off : { -33.0, -20.0, 0.0, 12.0, 33.0 })
        {
            if (rate != kRate && std::abs (off) == 20) continue;
            auto x = silence (13, rate);
            for (std::size_t k = 0; k < tune.size(); ++k) pluck (x, 0.2 + 0.6 * static_cast<double> (k), 0.58, hzOf (tune[k] + off / 100), rate);
            const auto pedal = makeKantele();
            pedal->prepare (rate, 64);
            pedal->setParam (kKantelePlace, menuValue (0));
            for (const auto& k : Turns { { 0, 0.7 }, { 4, 1 } }) pedal->setParam (k.knob, static_cast<float> (k.value));
            pedal->reset();
            Stereo out { x, x };
            double before = 0, step = 0;
            const int block = static_cast<int> (rate / 1000);
            run (*pedal, out, x, rate, block, [&] (std::size_t, Context&) { step = std::max (step, std::abs (harpTuned (*pedal) - before)); before = harpTuned (*pedal); });
            // What rings on after the last note, by itself
            const std::size_t n = 1 << 20;
            const auto p = powers (out.l, 5.6, n, static_cast<std::size_t> (4 * rate), rate);
            const double per = rate / static_cast<double> (n);
            double worst = 0;
            for (const int midi : { 57, 60, 64, 67, 69, 72 })
            {
                std::size_t best = static_cast<std::size_t> (hzOf (midi - 0.45) / per);
                for (auto i = best; static_cast<double> (i) * per < hzOf (midi + 0.45); ++i) if (p[i] > p[best]) best = i;
                worst = std::max (worst, std::abs (1200 * std::log2 (static_cast<double> (best) * per / hzOf (midi + off / 100))));
            }
            CHECK_NEAR (std::to_string (static_cast<int> (rate)) + " Hz, a guitar " + std::to_string (static_cast<int> (off)) + " cents off: the worst string is off from it by cents", worst, 0, 2);
            CHECK (step < 0.03); // it glides: 20 cents a second, and a block of a millisecond has one step of 1/3 ms more or less in it
        }
}

TEST ("unique", "Kantele: no beating with a guitar that isn't tuned to 440, and no step while the strings are tuned")
{
    for (const double off : { -20.0, 20.0 })
    {
        // Two notes to learn from, and then one that is held
        auto x = silence (9);
        const double hz = hzOf (57 + off / 100);
        for (int k = 0; k < 4; ++k) pluck (x, 0.2 + 0.7 * k, 0.68, hzOf ((k % 2 == 0 ? 64 : 60) + off / 100));
        pluck (x, 3.2, 5.5, hz);
        const auto swing = [&] (const Buffer& y)
        {
            std::vector<double> size;
            for (double t = 3.6; t < 6; t += 0.01)
            {
                std::complex<double> z;
                constexpr int n = 2400;
                for (int i = 0; i < n; ++i) z += static_cast<double> (y[static_cast<std::size_t> (t * kRate) + static_cast<std::size_t> (i)]) * (0.5 - 0.5 * std::cos (2 * kPi * i / n)) * std::polar (1.0, -2 * kPi * hz * i / kRate);
                size.push_back (20 * std::log10 (std::abs (z)));
            }
            const double falls = (size.back() - size.front()) / static_cast<double> (size.size() - 1);
            double low = 1e9, high = -1e9;
            for (std::size_t i = 0; i < size.size(); ++i) { const double v = size[i] - falls * static_cast<double> (i); low = std::min (low, v); high = std::max (high, v); }
            return high - low;
        };
        const double now = swing (middle (both (*make (kScale, { { 7, kC } }), x)));
        std::cout << "    " << off << " cents: the ground tone of a held note swings by " << now << " dB, without the pedal by " << swing (x) << "\n";
        CHECK (now < 1);
    }
    // A string that rings by itself while the harp is tuned: its size goes on falling as it did.
    kantele::Strings strings;
    strings.prepare (12000);
    const auto set = [&] { for (std::size_t n = 0; n < kantele::Strings::kCount; ++n) strings.set (n, 8, 0, 255); };
    set();
    strings.touch (31, 0.5);
    double last = strings.measure (31), least = 1, most = 0;
    for (int k = 0; k < 175; ++k)
    {
        strings.tune (0.2 * (k + 1)); // 20 cents a second
        set();
        float l = 0, r = 0;
        for (int i = 0; i < 120; ++i) strings.next (0, l, r);
        const double now = strings.measure (31);
        least = std::min (least, now / last);
        most = std::max (most, now / last);
        last = now;
    }
    std::cout << "    a string that is tuned 35 cents up while it rings loses between " << -20 * std::log10 (most) << " and " << -20 * std::log10 (least) << " dB in every 10 ms\n";
    CHECK (most < 1);
    CHECK (-20 * std::log10 (least) < 0.3);
}

TEST ("unique", "Kantele: bends and a wild hand don't take the strings out of tune")
{
    // The same tuning, and every other note bent up by a semitone and back, or shaken
    auto x = silence (16);
    for (int k = 0; k < 14; ++k)
    {
        const double seconds = 1.0;
        pluck (x, 0.2 + 1.1 * k, seconds, hzOf (64 + (k % 3) * 3 - 0.10), [&] (double t) { return k < 4 || k % 2 == 0 ? 0.0 : k % 4 == 1 ? 100 * std::pow (std::sin (kPi * t / seconds), 2) : 40 * std::sin (2 * kPi * 5.5 * t); });
    }
    const auto farthest = [] (const Buffer& in, double from, double truth)
    {
        const auto pedal = makeKantele();
        pedal->prepare (kRate, 64);
        pedal->reset();
        Stereo out { in, in };
        double worst = 0;
        run (*pedal, out, in, kRate, 48, [&] (std::size_t i, Context&) { if (static_cast<double> (i) > from * kRate) worst = std::max (worst, std::abs (harpTuned (*pedal) - truth)); });
        return worst;
    };
    CHECK_NEAR ("bends and vibrato on a guitar 10 cents low: the strings are at most so many cents from it", farthest (x, 3, -10), 0, 5);
    // Real ones, against what was measured from the whole take
    for (const auto& [name, truth] : { std::pair { "P3_01", -12.3 }, { "P3_05", -13.9 }, { "P3_06", -14.8 }, { "P3_09", -5.5 }, { "P3_10", 8.9 }, { "P3_12", -6.0 }, { "P2_Bendings", 3.1 }, { "P2_Vibrato", -1.5 } })
        for (const auto& t : takes()) if (t.name == name) CHECK_NEAR (t.name + ", from 8 s on", farthest (t.x, 8, truth), 0, 7);
}

TEST ("unique", "Kantele: it rings only at the pitches of the key, whatever is played")
{
    // Every note of an octave, in C major
    for (int midi = 57; midi < 69; ++midi)
    {
        auto x = silence (4.5);
        pluck (x, 0.2, 1, hzOf (midi));
        const auto out = middle (both (*make (kScale, { { 4, 1 }, { 7, kC } }), x));
        const double by = atNotes (out, 1.5, [] (int n) { return inC (n); }), loud = level (out, 1.3, 2.3) - level (x, 0.2, 1.2);
        std::cout << "    note " << midi << (inC (midi) ? "" : " (not in C)") << ": at the key's pitches " << by << " dB over the rest, the strings ring at " << loud << " dB against the note\n";
        CHECK (by > 25);
        if (inC (midi)) CHECK (loud > -30);
    }
    // While it is played as well
    for (const auto& take : takes())
    {
        if (take.name.starts_with ("P") && take.name != "P3_09" && take.name != "P3_10") continue;
        const auto out = both (*make (kScale, { { 4, 1 }, { 7, kC } }), take.x).l;
        std::cout << "    " << take.name << ": the strings in C stand at C's pitches by " << atNotes (out, 3, [] (int n) { return inC (n); }) << " dB, what is played by " << atNotes (take.x, 3, [] (int n) { return inC (n); }) << " dB\n";
    }
}

TEST ("unique", "Kantele: in Chord only what was last played rings, and then the next")
{
    auto x = silence (9);
    chord (x, 0.2, 1.8, { 45, 52, 57, 60, 64 }); // A minor
    chord (x, 3.5, 1.8, { 43, 50, 55, 59, 62 }); // G major
    const auto out = both (*make (kChord, { { 4, 1 } }), x).l;
    const auto of = [] (std::array<int, 3> pcs) { return [pcs] (int n) { return std::find (pcs.begin(), pcs.end(), n % 12) != pcs.end(); }; };
    const double first = atNotes (out, 1.3, of ({ 9, 0, 4 })), second = atNotes (out, 5.4, of ({ 7, 11, 2 }));
    std::cout << "    A minor rings by " << first << " dB over everything else, then G major by " << second << " dB\n";
    CHECK (first > 20 && second > 20);
    CHECK (level (out, 5.5, 6.5) > level (x, 3.5, 5) - 30);
}

TEST ("unique", "Kantele: Follow finds the key, also from chords, and Hold keeps it")
{
    // D major, not where it begins
    auto x = silence (16);
    chord (x, 0.2, 1.4, { 50, 57, 62, 66 });
    chord (x, 1.7, 1.4, { 43, 50, 55, 59, 62 });
    chord (x, 3.2, 1.4, { 45, 52, 57, 61, 64 });
    chord (x, 4.7, 1.4, { 50, 57, 62, 66 });
    for (int k = 0; k < 12; ++k) pluck (x, 6.4 + 0.4 * k, 0.38, hzOf (std::array { 62, 64, 66, 67, 69, 71, 73, 74 }[static_cast<std::size_t> (k % 8)]));
    const auto inD = [] (int n) { return inC (n + 10); };
    const auto p = make (kScale, { { 4, 1 }, { 1, 0.7 } });
    const auto out = both (*p, x).l;
    const double by = atNotes (out, 11.5, inD);
    std::cout << "    after D, G, A, D and a scale the strings stand at D major's pitches by " << by << " dB\n";
    CHECK (by > 25);
    p->setParam (menuIndex (1), menuValue (1));
    p->reset();
    auto y = silence (5);
    pluck (y, 0.2, 1, hzOf (61)); // C sharp is in D major and not in G or C
    const auto held = both (*p, y).l;
    CHECK (level (held, 1.5, 2.5) > level (y, 0.2, 1.2) - 30);
}

TEST ("unique", "Kantele: Ring, Touch and Range do what they say, strokes count more, and nothing runs away")
{
    auto x = silence (12);
    pluck (x, 0.2, 0.8, hzOf (64));
    const auto wet = [&] (Turns turns, const Buffer& in) { turns.push_back ({ 4, 1 }); turns.push_back ({ 7, kC }); return both (*make (kScale, turns), in).l; };
    double was = 0;
    for (const double ring : { 0.0, 0.5, 1.0 })
    {
        const auto out = wet ({ { 0, ring } }, x);
        const double seconds = 60 * (ring < 0.2 ? 0.3 : 1) / (level (out, 1.3, 1.5) - level (out, ring < 0.2 ? 1.6 : 2.3, ring < 0.2 ? 1.8 : 2.5));
        std::cout << "    Ring " << ring << ": " << seconds << " s for 60 dB\n";
        CHECK (seconds > 2 * was);
        was = seconds;
    }
    double loud = -99;
    for (const double touch : { 0.0, 0.5, 1.0 })
    {
        const double now = level (wet ({ { 1, touch } }, x), 1.2, 2.2) - level (x, 0.2, 1);
        std::cout << "    Touch " << touch << ": the strings ring at " << now << " dB against the note\n";
        CHECK (now > loud + 5);
        loud = now;
    }
    for (const double range : { 0.0, 1.0 })
    {
        const auto p = powers (wet ({ { 2, range } }, x), 1.5, 65536, 65536);
        double low = 1e-30, high = 1e-30;
        for (std::size_t i = 100; i < 5000; ++i) (static_cast<double> (i) * kRate / 65536 < 370 ? low : high) += p[i];
        std::cout << "    Range " << range << ": under F#4 against over it " << 10 * std::log10 (low / high) << " dB\n";
        CHECK ((low > high) == (range < 0.5));
    }
    // A note that swells in without a stroke against the same with one
    Buffer swell = silence (3), struck = silence (3);
    pluck (struck, 0.2, 1.5, hzOf (64));
    for (std::size_t i = 0; i < swell.size(); ++i) { const double t = static_cast<double> (i) / kRate; swell[i] = struck[i] * static_cast<float> (std::clamp ((t - 0.2) / 0.8, 0.0, 1.0)); }
    const double strokes = level (wet ({}, struck), 0.5, 0.9) - level (struck, 0.5, 0.9), without = level (wet ({}, swell), 0.7, 1.3) - level (swell, 0.7, 1.3);
    std::cout << "    against what goes in: after a stroke " << strokes << " dB, without one " << without << " dB\n";
    CHECK (strokes > without + 4);
    // A string's own note, for half a minute at full scale
    for (const double hz : { hzOf (45), hzOf (69) })
    {
        auto tone = silence (30);
        for (std::size_t i = 0; i < tone.size(); ++i) tone[i] = static_cast<float> (std::sin (2 * kPi * hz * static_cast<double> (i) / kRate));
        double top = 0;
        for (const float v : wet ({ { 0, 1 }, { 1, 1 } }, tone)) top = std::max (top, std::abs (static_cast<double> (v)));
        std::cout << "    " << hz << " Hz at full scale for 30 s, Ring and Touch at the top: the strings never pass " << 20 * std::log10 (top) << " dBFS\n";
        CHECK (top < 5);
    }
}

//==============================================================================
// Järvenjää

namespace {
const Place kStrokes { PedalType::Jarvenjaa, 0 }, kAlways { PedalType::Jarvenjaa, 1 };
enum { Crack, Ice, Distance, Repeats, IceTone, IceBlend };
/** Eight swings of a tone in a smooth envelope, whose middle can be found. */
void ping (Buffer& x, double at, double hz, double loud, double rate = kRate)
{
    const double lasts = 8 / hz;
    for (std::size_t i = 0; i < static_cast<std::size_t> (lasts * rate); ++i)
    {
        const double t = static_cast<double> (i) / rate;
        x[static_cast<std::size_t> (at * rate) + i] += static_cast<float> (loud * std::pow (std::sin (kPi * t / lasts), 2) * std::sin (2 * kPi * hz * t));
    }
}
/** Seconds to the middle of the energy of what is near `hz`, from sample 0 to `until`. */
double middleOf (const Buffer& x, double hz, double until, double rate = kRate)
{
    // How large the tone is around each moment, from its product with a wave
    std::complex<double> sum;
    const auto width = static_cast<std::size_t> (4 / hz * rate);
    std::vector<std::complex<double>> all { 0 };
    for (std::size_t i = 0; static_cast<double> (i) < until * rate && i < x.size(); ++i) { sum += static_cast<double> (x[i]) * std::polar (1.0, -2 * kPi * hz * static_cast<double> (i) / rate); all.push_back (sum); }
    double power = 0, at = 0;
    for (std::size_t i = width; i < all.size(); ++i) { const double p = std::pow (std::norm (all[i] - all[i - width]), 2); power += p; at += p * (static_cast<double> (i) - 0.5 * static_cast<double> (width)) / rate; }
    return at / power;
}
}

TEST ("unique", "Jarvenjaa: highs first and lows later, on the curve of the ice, at every rate")
{
    for (const double rate : { 48000.0, 44100.0, 192000.0 })
        for (const double ice : { 0.0, 0.5, 1.0 })
        {
            // The clean string says that nobody plays, so there is no stroke and all of it is a filter: its group delay from its answer to one sample.
            Buffer x (static_cast<std::size_t> (2.5 * rate)), quiet = x;
            x[0] = 0.01f;
            Stereo out { x, x };
            run (*make (kAlways, { { Ice, ice }, { Distance, 0 }, { Repeats, 0 }, { IceBlend, 1 }, { IceTone, 1 } }, rate), out, quiet, rate, 64, [] (std::size_t, Context&) {});
            const auto answer = middle (out);
            std::vector<double> hz { 150, 220, 330, 500, 750, 1100, 1700, 2500, 3700, 5000 }, late;
            for (const double f : hz)
            {
                std::complex<double> all, slow;
                for (std::size_t i = 0; i < answer.size(); ++i)
                {
                    const auto y = static_cast<double> (answer[i]) * std::polar (1.0, -2 * kPi * f * static_cast<double> (i) / rate);
                    all += y;
                    slow += y * (static_cast<double> (i) / rate);
                }
                late.push_back ((slow / all).real());
            }
            // The straight line through the delays over 1 / sqrt (f). Its slope is the ice, and where it begins is only a few milliseconds of distance.
            double mx = 0, my = 0, xx = 0, xy = 0, worst = 0;
            const auto count = static_cast<double> (hz.size());
            for (std::size_t i = 0; i < hz.size(); ++i) { mx += std::sqrt (100 / hz[i]) / count; my += late[i] / count; }
            for (std::size_t i = 0; i < hz.size(); ++i) { const double u = std::sqrt (100 / hz[i]) - mx; xx += u * u; xy += u * (late[i] - my); }
            const double slope = xy / xx, begins = my - slope * mx;
            if (rate == 48000) std::cout << "    Ice " << ice << ", ms late:";
            for (std::size_t i = 0; i < hz.size(); ++i)
            {
                worst = std::max (worst, std::abs (late[i] - begins - slope * std::sqrt (100 / hz[i])));
                if (rate == 48000) std::cout << " " << hz[i] << " Hz " << 1000 * late[i];
            }
            if (rate == 48000) std::cout << "\n";
            const auto name = std::to_string (static_cast<int> (rate)) + " Hz, Ice " + std::to_string (ice);
            CHECK_NEAR (name + ": the line's slope, ms, against the formula's", 1000 * slope, 1000 * sweepSeconds (ice), 50 * sweepSeconds (ice));
            CHECK_NEAR ("      farthest from the line, % of the sweep", 100 * worst / (late.front() - late.back()), 0, 3);
        }
}

TEST ("unique", "Jarvenjaa: a stroke sends a chirp, and what rings on between strokes does not")
{
    auto x = silence (4);
    pluck (x, 0.5, 3, hzOf (52));
    const auto of = [&] (const Place& at, Turns turns) { turns.push_back ({ IceBlend, 1 }); turns.push_back ({ Repeats, 0 }); turns.push_back ({ Distance, 0 }); return middle (both (*make (at, turns), x)); };
    const auto out = of (kStrokes, {}), all = of (kAlways, {});
    const double chirp = front (out, 0.5, 0.75), later = front (out, 1.2, 3);
    std::cout << "    Strokes: the chirp reaches " << chirp << " dBFS, the held note after it " << later << " dBFS; Always: " << front (all, 0.5, 0.75) << " and " << front (all, 1.2, 3) << "\n";
    CHECK (chirp > level (x, 0.6, 0.9) - 14);
    CHECK (later < chirp - 60);
    CHECK (front (all, 1.2, 3) > front (all, 0.5, 0.75) - 25);
    // Its pitch falls: the middle of the energy of the octaves
    double before = -1;
    std::cout << "    the chirp passes";
    for (const double f : { 4000.0, 2000.0, 1000.0, 500.0, 250.0 })
    {
        tkt::tone::Biquad a, b;
        a.c = b.c = tkt::tone::bilinear (0, 1 / 1.5, 0, 1, 1 / 1.5, 1, f, kRate);
        double power = 0, at = 0;
        for (std::size_t i = kRate / 2; i < kRate; ++i) { const double y = b (a (tkt::tone::D2 (static_cast<double> (out[i])))).left(); power += y * y; at += y * y * static_cast<double> (i); }
        const double t = 1000 * (at / power / kRate - 0.5);
        std::cout << " " << f << " Hz after " << t << " ms,";
        CHECK (t > before + 3);
        before = t;
    }
    std::cout << "\n";
    double loud = -99;
    for (const double crack : { 0.0, 0.5, 1.0 }) { const double now = front (of (kStrokes, { { Crack, crack } }), 0.5, 0.75); std::cout << "    Crack " << crack << ": " << now << " dBFS\n"; CHECK (now > loud + 8); loud = now; }
}

TEST ("unique", "Jarvenjaa: Distance is a plain delay, and every repeat is a longer chirp")
{
    const auto of = [] (Turns turns)
    {
        auto x = silence (4);
        ping (x, 0.1, 700, 0.1);
        turns.push_back ({ IceBlend, 1 });
        return middle (both (*make (kAlways, turns), x));
    };
    const double near = middleOf (of ({ { Repeats, 0 }, { Distance, 0 } }), 700, 2), far = middleOf (of ({ { Repeats, 0 }, { Distance, 0.6 } }), 700, 2);
    CHECK_NEAR ("Distance 0.6, ms", 1000 * (far - near), 950 * 0.36, 1);
    // The distance from high to low in the first, second and third
    std::vector<double> gap;
    for (int k = 0; k < 3; ++k)
    {
        std::array<double, 2> at {};
        for (std::size_t f = 0; f < 2; ++f)
        {
            const double hz = f == 0 ? 2000 : 200;
            auto x = silence (5);
            ping (x, 0.1, hz, 0.1);
            const auto out = middle (both (*make (kAlways, { { Repeats, 0.8 }, { Distance, 0.8 }, { Ice, 0.3 }, { IceTone, 1 }, { IceBlend, 1 } }), x));
            const double each = 0.95 * 0.64 + sweepSeconds (0.3) * std::sqrt (100 / hz), first = 0.1 + 4 / hz + each;
            auto one = out;
            for (std::size_t i = 0; i < one.size(); ++i) if (std::abs (static_cast<double> (i) / kRate - first - k * each) > 0.3) one[i] = 0;
            at[f] = middleOf (one, hz, 5) - 4 / hz;
        }
        gap.push_back (at[1] - at[0]);
    }
    std::cout << "    200 Hz comes after 2 kHz by " << 1000 * gap[0] << " ms, in the repeats by " << 1000 * gap[1] << " and " << 1000 * gap[2] << " ms\n";
    CHECK_NEAR ("the second against the first", gap[1] / gap[0], 2, 0.15);
    CHECK_NEAR ("the third against the first", gap[2] / gap[0], 3, 0.25);
}

TEST ("unique", "Jarvenjaa: no chirp stands more than 3 dB over the highest peak that went in, at any setting")
{
    std::vector<std::pair<std::string, Buffer>> all;
    auto x = silence (6);
    for (int k = 0; k < 8; ++k) { if (k % 3 == 0) chord (x, 0.2 + 0.5 * k, 0.45, { 40, 47, 52, 56, 59, 64 }); else pluck (x, 0.2 + 0.5 * k, 0.45, hzOf (45 + 5 * k)); }
    for (auto& v : x) v *= 4; // hot
    all.push_back ({ "picks and strums", x });
    for (const auto& t : takes()) if (t.name == "P3_09" || t.name == "P3_10" || t.name == "P3_12") all.push_back ({ t.name, t.x });
    const auto peak = [] (const Buffer& b) { float most = 0; for (const float v : b) most = std::max (most, std::abs (v)); return 20 * std::log10 (static_cast<double> (most)); };
    for (const auto& [name, in] : all)
    {
        double most = -99, usual = -99;
        for (const Place& at : { kStrokes, kAlways })
            for (const auto& turns : { Turns {}, Turns { { Crack, 1 } }, Turns { { Crack, 1 }, { Ice, 0 }, { Distance, 0 }, { IceTone, 1 } }, Turns { { Crack, 1 }, { Ice, 1 }, { Repeats, 1 } }, Turns { { Crack, 1 }, { Ice, 0 }, { Distance, 0 }, { Repeats, 1 }, { IceTone, 1 } } })
            {
                auto wet = turns;
                wet.push_back ({ IceBlend, 1 });
                const auto out = both (*make (at, wet), in);
                const double by = std::max (peak (out.l), peak (out.r)) - peak (in);
                most = std::max (most, by);
                if (turns.empty()) usual = std::max (usual, by);
            }
        std::cout << "    " << name << ", peak " << peak (in) << " dBFS: the chirps' peaks against it, default " << usual << " dB, at the most " << most << " dB\n";
        CHECK (most < 3);
        CHECK (most > -6); // and Crack is still one
    }
}

TEST ("unique", "Jarvenjaa: Crack all the way up makes no holes in the chirps")
{
    // What keeps the peaks down turns the whole wet sound down, so where it works hard in the middle of a chirp there is a hole.
    std::vector<std::pair<std::string, Buffer>> all;
    for (const double each : { 0.19, 0.31, 0.5 })
    {
        auto x = silence (8);
        for (int k = 0; 0.2 + each * (k + 1) < 7; ++k)
        {
            if (k % 3 == 0) chord (x, 0.2 + each * k, 0.9 * each, { 40, 47, 52, 56, 59, 64 });
            else pluck (x, 0.2 + each * k, 0.9 * each, hzOf (45 + (5 * k) % 24));
        }
        for (auto& v : x) v *= 2;
        all.push_back ({ "a stroke every " + std::to_string (each) + " s", x });
    }
    for (const auto& t : takes()) if (t.name[1] == '3') all.push_back ({ t.name, t.x });
    for (const auto& [name, in] : all)
    {
        int holes = 0;
        double least = 0, fast = 0;
        for (const Place& at : { kStrokes, kAlways })
            for (const double ice : { 0.0, 0.45 })
            {
                const auto pedal = makeJarvenjaa();
                pedal->prepare (kRate, 64);
                pedal->setParam (kIcePlace, menuValue (at.mode));
                for (const auto& k : Turns { { Crack, 1 }, { Ice, ice }, { IceBlend, 1 } }) pedal->setParam (k.knob, static_cast<float> (k.value));
                pedal->reset();
                Stereo out { in, in };
                std::vector<double> down;
                run (*pedal, out, in, kRate, 48, [&] (std::size_t, Context&) { down.push_back (20 * std::log10 (iceHeldDown (*pedal))); });
                bool within = false;
                for (std::size_t i = 0; i < down.size(); ++i)
                {
                    if (! within && down[i] < -6) { within = true; ++holes; }
                    if (down[i] > -2) within = false;
                    least = std::min (least, down[i]);
                    if (i >= 10) fast = std::max (fast, std::abs (down[i] - down[i - 10]));
                }
            }
        std::cout << "    " << name << ", Strokes and Always, two sheets: holes over 6 dB " << holes << ", the deepest " << least << " dB, at most " << fast << " dB in 10 ms\n";
        CHECK (holes == 0);
        CHECK (fast < 6);
    }
}

TEST ("unique", "Jarvenjaa: Repeats end, also at the top")
{
    auto x = silence (45);
    for (int k = 0; k < 10; ++k) pluck (x, 0.2 + 0.3 * k, 0.28, hzOf (45 + 3 * k));
    const auto out = both (*make (kAlways, { { Repeats, 1 }, { Crack, 1 }, { IceBlend, 1 }, { IceTone, 1 } }), x).l;
    std::cout << "    5 s after the last note " << level (out, 8, 9) << " dBFS, 25 s after it " << level (out, 28, 29) << ", at the loudest " << front (out, 0, 8) << "\n";
    CHECK (level (out, 28, 29) < level (out, 8, 9) - 30);
    CHECK (front (out, 0, 8) < 12);
}

TEST ("unique", "new pedals: how long a tail lasts is told right")
{
    const auto told = [] (PedalType t, const Turns& turns)
    {
        std::array<float, static_cast<std::size_t> (kPedalSlots)> set {};
        for (int k = 0; k < pedalInfo (t).numKnobs; ++k) set[static_cast<std::size_t> (k)] = pedalInfo (t).knobs[static_cast<std::size_t> (k)].def;
        for (const auto& k : turns) set[static_cast<std::size_t> (k.knob)] = k.knob >= kMaxKnobs ? menuValue (static_cast<int> (k.value)) : static_cast<float> (k.value);
        return tailSeconds (t, set);
    };
    for (const auto t : { PedalType::Kaamos, PedalType::Kantele, PedalType::Jarvenjaa }) CHECK (told (t, { { pedalInfo (t).numKnobs - 1, 0 } }) == 0);
    struct Case { Place at; Turns turns; };
    for (const auto& c : { Case { kRises, { { 0, 0.2 }, { 1, 0.3 } } }, Case { kRises, { { 0, 0.6 }, { 1, 0.7 } } }, Case { kHolds, { { 1, 0 } } }, Case { kHolds, { { 1, 0.4 } } },
                           Case { kScale, { { 0, 0.3 } } }, Case { kScale, { { 0, 0.8 } } }, Case { kAlways, { { Repeats, 0 }, { Ice, 1 } } }, Case { kAlways, { { Repeats, 0.8 }, { Distance, 0.5 } } }, Case { kStrokes, { { Repeats, 0.9 }, { Distance, 0.7 }, { Ice, 0.8 } } } })
    {
        auto set = c.turns;
        set.push_back ({ menuIndex (0), static_cast<double> (c.at.mode) });
        const double seconds = told (c.at.type, set);
        CHECK (std::isfinite (seconds) && seconds > 0);
        // A chord that rings down with a hand on it 0.6 s after the stroke
        auto x = silence (1 + seconds + 1.5);
        chord (x, 0.3, 0.6, { 45, 52, 57, 60, 64 });
        auto turns = c.turns;
        turns.push_back ({ pedalInfo (c.at.type).numKnobs - 1, 1 });
        const auto out = both (*make (c.at, turns), x).l;
        const double end = 0.95, loud = front (out, 0.3, end + 0.3), then = front (out, end + seconds, end + seconds + 0.4), before = front (out, end + 0.4 * seconds, end + 0.4 * seconds + 0.4);
        std::cout << "    " << pedalInfo (c.at.type).name << ": told " << seconds << " s; there it is " << then - loud << " dB, and at two fifths of it " << before - loud << " dB\n";
        CHECK (then - loud < -45 && before - loud > -52);
    }
}
