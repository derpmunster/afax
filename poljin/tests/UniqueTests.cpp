#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include "unique/Steams.h"
#include <tkt/DenormalGuard.h>
#include <chrono>
#include <complex>
#include <filesystem>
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
const char* const versions[] { "A", "B", "C" };

struct Turn { int knob; double value; };
using Turns = std::vector<Turn>;
const Turn kWet { Blend, 1 }, kNoWhistle { Whistle, 0 }, kNoValve { Valve, 0 }, kNoSteam { Amount, 0 }, kLoco { 6, 1 };

std::unique_ptr<Processor> make (int version, const Turns& turns, double rate = kRate, int block = 512)
{
    auto p = makePedal (PedalType::Hoyry);
    p->prepare (rate, block);
    p->setParam (menuIndex (1), menuValue (version));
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
const std::string& named (int v) { static const std::string n[] { "A", "B", "C" }; return n[v]; }

} // namespace

TEST ("unique", "silence in, silence out, and an end after a note")
{
    for (int v = 0; v < 3; ++v)
        for (const bool loco : { false, true })
        {
            const auto p = make (v, { { 6, loco ? 1.0 : 0.0 }, { Amount, 1 }, { Whistle, 1 }, { Valve, 1 } });
            const auto quiet = silence (3);
            CHECK (play (*p, quiet) == quiet);
            auto x = silence (6);
            pluck (x, 0.5, 2, 220);
            const auto out = play (*p, x);
            std::size_t last = 0;
            for (std::size_t i = 0; i < out.size(); ++i) if (out[i] != 0) last = i;
            const double after = static_cast<double> (last) / kRate - 2.5;
            CHECK_NEAR (named (v) + (loco ? ", Locomotive" : ", Kettle") + ": s until every sample is 0", after, 0.5, 0.5);
        }
}

TEST ("unique", "blend: the untouched sound is on time, and no comb with the steam")
{
    auto x = silence (13);
    for (int k = 0; k < 12; ++k) pluck (x, k, 0.98, 110 * std::exp2 (k * 5 % 24 / 12.0));
    for (int v = 0; v < 3; ++v)
    {
        CHECK (play (*make (v, { { Blend, 0 } }), x) == x);
        const auto wet = play (*make (v, { kWet, { Amount, 1 }, kNoWhistle, kNoValve }), x), both = play (*make (v, { { Blend, 0.5 }, { Amount, 1 }, kNoWhistle, kNoValve }), x);
        double most = 0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, std::abs (static_cast<double> (both[i] - wet[i] - x[i])));
        CHECK_NEAR (named (v) + ": both together less the steam and the input, largest", most, 0, 2e-6);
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
        CHECK_NEAR (named (v) + ": most alike at any distance within 40 ms", like / std::sqrt (aa * bb), 0, 0.12);
    }
}

TEST ("unique", "the steam stands on the note's harmonics")
{
    for (int v = 0; v < 3; ++v)
        for (const int note : { 40, 45, 52, 57, 64, 70, 76, 83, 88 })
        {
            const double hz = 440 * std::exp2 ((note - 69) / 12.0);
            auto x = silence (6.5);
            pluck (x, 0.1, 6.3, hz);
            const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve }), x);
            std::vector<double> partials, sum (32768);
            const int count = std::min (20, static_cast<int> (8000 / hz));
            for (int k = 1; k <= count; ++k) partials.push_back (k * hz);
            for (const double from : { 1.0, 1.7, 2.4, 3.1, 3.8, 4.5 }) { const auto p = powers (wet, from, 65536, 65536); for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += p[i]; }
            const double by = inTune (sum, partials, 0.5 * hz, (count + 0.5) * hz);
            std::cout << "    " << versions[v] << ", " << hz << " Hz: within 30 cents " << by << " dB over between (target 10)" << (by < 10 ? "  FAILED" : "") << "\n";
            CHECK (by >= 10);
        }
}

TEST ("unique", "the steam follows a bend and a vibrato")
{
    // Many of the same, so that the noise evens out. The steam's pitch every 10 ms, from windows of 43 ms.
    for (int v = 0; v < 3; ++v)
        for (const double hz : { 196.0, 440.0 })
            for (const bool vibrato : { false, true })
            {
                const auto cents = [&] (double t) { return vibrato ? 50 * std::sin (2 * kPi * 5.5 * std::max (0.0, t - 0.3)) : 200 * steam::smoothstep (0.4, 0.65, t) - 200 * steam::smoothstep (0.9, 1.1, t); };
                constexpr int times = 24;
                constexpr double each = 1.4;
                auto x = silence (times * each);
                for (int k = 0; k < times; ++k) pluck (x, k * each, 1.38, hz, cents);
                const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve }), x);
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
                const auto name = named (v) + ", " + std::to_string (static_cast<int> (hz)) + " Hz, " + (vibrato ? "vibrato" : "bend");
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
        const auto wet = play (*make (0, { kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
        const auto p = powers (wet, 3, 1 << 18, 65536);
        const auto top = static_cast<double> (std::max_element (p.begin(), p.end()) - p.begin()) * kRate / (1 << 18);
        const double times = std::round (top / hz);
        CHECK_NEAR ("on harmonic " + std::to_string (static_cast<int> (times)) + " of " + std::to_string (hz) + " Hz, cents", 1200 * std::log2 (top / (times * hz)), 0, 10);
    }
    // Legato: the next note comes without a stroke
    auto x = silence (7);
    pluck (x, 0.1, 6.8, 330, [] (double t) { return t < 3 ? 0.0 : 300.0; });
    const auto wet = play (*make (0, { kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
    double before = level (wet, 2.8, 3.0), least = 0, quickest = 0, was = before;
    for (double t = 3.0; t < 3.6; t += 0.005) { const double now = level (wet, t, t + 0.005); least = std::min (least, now - before); quickest = std::max (quickest, was - now); was = now; }
    std::cout << "    a note changes: the whistle falls by " << -least << " dB, at most " << quickest << " dB in 5 ms, and is back at " << level (wet, 4.6, 5.0) - before << " dB\n";
    CHECK (least < -35 && quickest < 25);
    CHECK_NEAR ("clicks", static_cast<double> (measure::clicks (wet, kRate).size()), 0, 0);
}

TEST ("unique", "the steam steps back for the pick")
{
    for (int v = 0; v < 3; ++v)
        for (const double gap : { 0.0, 0.25 })
        {
            auto x = silence (17);
            const double notes[] { 220, 262, 330, 294, 440, 392 };
            for (int k = 0; k < 16; ++k) pluck (x, 0.2 + k, 1 - gap, notes[k % 6]);
            const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve }), x);
            double first = 0, later = 0;
            for (int k = 1; k < 16; ++k) { first += std::pow (10, level (wet, 0.2 + k, 0.23 + k) / 10); later += std::pow (10, level (wet, 0.4 + k, 0.65 + k) / 10); }
            const double by = 10 * std::log10 (first / later);
            std::cout << "    " << versions[v] << (gap > 0 ? ", after a rest" : ", tied") << ": the first 30 ms are " << by << " dB against 200 to 450 ms (target -9)\n";
            CHECK (by <= -9);
        }
}

TEST ("unique", "pressure grows while a note is held and leaks in a rest")
{
    for (int v = 0; v < 3; ++v)
    {
        double before = 99;
        for (const double knob : { 0.0, 0.5, 1.0 })
        {
            // How much louder the steam gets against the note, the mean of eight
            std::vector<double> steam (48);
            constexpr double each = 8;
            auto x = silence (4 * each);
            for (int k = 0; k < 4; ++k) pluck (x, k * each, 5, 247);
            const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve, { Pressure, knob } }), x);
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
            std::cout << "    " << versions[v] << ", Pressure " << knob << ": from " << start << " to " << end << " dB against the note, there after about " << full << " s\n";
            CHECK (end - start > 5 && full < before && full > 0.2 && full < 3.6);
            before = full;
        }
        // After rests of different length
        std::cout << "    " << versions[v] << ", steam of the next note after a rest of";
        double last = 99;
        for (const double rest : { 0.05, 0.3, 1.0 })
        {
            double sum = 0;
            for (int k = 0; k < 6; ++k)
            {
                auto x = silence (4);
                pluck (x, 0.01 * k, 2, 247);
                pluck (x, 2 + 0.01 * k + rest, 0.6, 262);
                const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve }), x);
                sum += std::pow (10, level (wet, 2.1 + rest + 0.01 * k, 2.3 + rest + 0.01 * k) / 10);
            }
            const double now = 10 * std::log10 (sum / 6);
            std::cout << " " << rest << " s: " << now << " dBFS";
            CHECK (now < last + 0.3);
            last = now;
        }
        std::cout << "\n";
    }
}

TEST ("unique", "a chord gets steam at its own partials, and no whistle")
{
    const std::vector<std::vector<int>> chords { { 40, 47, 52 }, { 40, 47, 52, 56, 59, 64 }, { 45, 52, 57, 60, 64 }, { 52, 59 }, { 55, 59, 62 }, { 57, 62 }, { 60, 64, 67 }, { 50, 57, 62, 65 } };
    const auto hz = [] (int n) { return 440 * std::exp2 ((n - 69) / 12.0); };
    const auto whistle = [&] (const std::vector<int>& notes)
    {
        auto x = silence (4);
        for (const int n : notes) pluck (x, 0.1 + 0.004 * (n % 5), 3.8, hz (n));
        const auto wet = play (*make (0, { kWet, kNoSteam, kNoValve, { Whistle, 1 } }), x);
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
        for (int v = 0; v < 3; ++v)
        {
            const auto wet = play (*make (v, { kWet, kNoWhistle, kNoValve }), x);
            std::vector<double> sum (32768);
            for (const double from : { 1.0, 1.7, 2.4, 3.1, 3.8, 4.5 }) { const auto p = powers (wet, from, 65536, 65536); for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += p[i]; }
            // White noise would give this:
            const double flat = inTune (std::vector<double> (32768, 1.0), partials, 100, 3000), by3 = inTune (sum, partials, 100, 3000);
            double least = 99, most = -99;
            for (double t = 1; t < 5; t += 0.15) { const double d = level (wet, t, t + 0.15) - level (x, t, t + 0.15); least = std::min (least, d); most = std::max (most, d); }
            std::cout << "      " << versions[v] << ": near the chord's partials " << by3 << " dB over between them (white noise " << flat << "), steam moves by " << most - least << " dB\n";
            CHECK (by3 > flat + 6);
        }
    }
}

TEST ("unique", "the locomotive's puffs are in time")
{
    // At 90 bpm, and from second 6 at 140. Where the steam jumps up, against the song's eighths.
    for (int v = 0; v < 3; ++v)
    {
        std::map<int, std::vector<double>> rise;
        std::vector<double> grid;
        for (int k = 0; 6.0 * k / 18 < 5.99; ++k) grid.push_back (k / 3.0);
        for (double t = 6; t < 11.8; t += 60 / 140.0 / 2) grid.push_back (t);
        std::vector<double> power (static_cast<std::size_t> (12 * 1000));
        for (int seed = 0; seed < 12; ++seed)
        {
            auto x = silence (12);
            pluck (x, 0.01 * seed, 11.9, 200 + 10 * seed);
            const auto p = make (v, { kWet, kNoWhistle, kNoValve, kLoco });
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
        CHECK_NEAR (named (v) + ": farthest puff from its eighth, ms, over a change from 90 to 140 bpm", worst, 0, 5);
        std::cout << "      " << used << " puffs, " << deep / used << " dB between a puff and the gap before it\n";
    }
}

TEST ("unique", "as loud as what goes in, at the default knobs")
{
    const auto all = takes();
    for (int v = 0; v < 3; ++v)
        for (const bool loco : { false, true })
        {
            double low = 99, high = -99;
            for (const auto& t : all)
            {
                const double by = rmsDb (play (*make (v, { { 6, loco ? 1.0 : 0.0 } }), t.x)) - rmsDb (t.x);
                low = std::min (low, by);
                high = std::max (high, by);
            }
            CHECK_NEAR (named (v) + (loco ? ", Locomotive" : ", Kettle") + ", " + std::to_string (all.size()) + " takes: least dB", low, 0, 1);
            CHECK_NEAR ("  most dB", high, 0, 1);
        }
    // How loud the steam is against the note, all of it and over 2 kHz
    for (const auto& t : all)
    {
        if (all.size() > 1 && t.name != "P3_10" && t.name != "P3_09" && t.name != "P2_Bendings" && t.name != "P2_Vibrato") continue;
        std::cout << "    " << t.name << ", steam against the input, dB (over 2 kHz):";
        const auto over = [] (const Buffer& x) { double s = 0; for (const auto& b : measure::thirdOctaves (x, kRate)) if (b.hz > 1900) s += std::pow (10, b.db / 10); return 10 * std::log10 (s); };
        for (int v = 0; v < 3; ++v)
        {
            const auto wet = play (*make (v, { kWet }), t.x);
            std::cout << "  " << versions[v] << " " << rmsDb (wet) - rmsDb (t.x) << " (" << over (wet) - over (t.x) << ")";
        }
        std::cout << "\n";
    }
}

TEST ("unique", "cost, and rest in silence")
{
    for (int v = 0; v < 3; ++v)
    {
        const auto p = make (v, {}, kRate, 64);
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
            std::cout << "    " << versions[v] << (chords ? ", a chord: " : ", a note: ") << 100 * best << " % of a core (target 1.5), the longest block " << 100 * block * 750 << " % of its time\n";
            CHECK (100 * best < 4 * 1.5);
        }
        const auto quiet = silence (4);
        play (*p, quiet);
        Stereo out { quiet, quiet };
        const auto start = std::chrono::steady_clock::now();
        Context c;
        c.clean = quiet.data();
        for (std::size_t at = 0; at < quiet.size(); at += 64) p->process (out.l.data() + at, out.r.data() + at, 64, c); // no denormal guard
        std::cout << "    " << versions[v] << ", at rest without a denormal guard: " << 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() << " %\n";
    }
}

TEST ("unique", "no false tones")
{
    // Only one curve in the three versions bends a tone: B's overtones. (A multiplies noise with sines, and C's hiss is noise at
    // every frequency.) It is measured without the noise, together with the tone that it is added to.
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
            std::cout << "    B at " << rate << " Hz, a tone of " << hz << " Hz: worst " << found.worstDb << " dB at " << found.worstHz << " Hz (target -70)\n";
            CHECK (found.worstDb < -70);
        }
}

TEST ("unique", "the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    for (int v = 0; v < 3; ++v)
    {
        const auto render = [&] (int block)
        {
            const auto p = make (v, {}, kRate, 1024);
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
            CHECK_NEAR (named (v) + ", " + std::to_string (block) + ": largest difference", most, 0, 1e-5);
        }
    }
}

TEST ("unique", "the same character at every rate")
{
    for (int v = 0; v < 3; ++v)
    {
        std::vector<measure::Band> first;
        for (const double rate : { 48000.0, 44100.0, 192000.0 })
        {
            auto x = silence (60, rate); // long, because narrow noise needs time to show its mean
            for (int k = 0; k < 40; ++k) pluck (x, 1.5 * k, 1.45, 440 * std::exp2 ((k * 7 % 24 - 17) / 12.0), rate);
            const auto wet = play (*make (v, { kWet, kNoWhistle }, rate), x, rate);
            const auto bands = measure::thirdOctaves (wet, rate);
            if (first.empty()) { first = bands; continue; }
            double most = 0, where = 0;
            for (std::size_t i = 0; i < std::min (bands.size(), first.size()); ++i)
                if (bands[i].hz > 400 && bands[i].hz < 11000)
                    if (const double by = std::abs (bands[i].db - first[i].db); by > most) { most = by; where = bands[i].hz; }
            CHECK_NEAR (named (v) + " at " + std::to_string (static_cast<int> (rate)) + " Hz: most a third of an octave differs from 48 kHz, dB (at " + std::to_string (static_cast<int> (where)) + " Hz)", most, 0, 2);
        }
    }
}

TEST ("unique", "anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
    {
        const auto p = make (0, {}, rate, 512);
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
    for (int v = 0; v < 3; ++v)
    {
        const Turns turns { { Whistle, 1 }, { Valve, 1 } };
        const auto a = make (v, turns), b = make (v, turns);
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
}

TEST ("unique", "no click while the knobs and menus are swept")
{
    // A held tone. In the steam alone a click would hide, so the noise is as low as at the default, and the untouched tone is there.
    auto x = silence (8);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.15f * static_cast<float> (std::sin (2 * kPi * 220 * static_cast<double> (i) / kRate) * std::min (1.0, static_cast<double> (i) / 4800));
    for (int v = 0; v < 3; ++v)
    {
        const auto count = [&] (auto&& each)
        {
            const auto p = make (v, {});
            Stereo out { x, x };
            run (*p, out, x, kRate, 64, [&] (std::size_t at, Context&) { each (*p, at); });
            return static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size());
        };
        const double still = count ([] (Processor&, std::size_t) {});
        std::cout << "    " << versions[v] << ": clicks that are found while nothing is turned: " << still << "\n";
        for (int k = 0; k < 6; ++k)
            CHECK_NEAR (named (v) + " " + std::string (pedalInfo (PedalType::Hoyry).knobs[static_cast<std::size_t> (k)].name) + ", clicks", count ([&] (Processor& p, std::size_t at)
            {
                const double s = static_cast<double> (at) / kRate;
                if (s >= 2 && s < 5) p.setParam (k, static_cast<float> (0.5 + 0.5 * std::sin (2 * kPi * 2 * s)));
                else if (s >= 5 && at % 9600 == 0) p.setParam (k, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
            }), 0, 0);
        for (int m = 0; m < 2; ++m)
        {
            int place = 0;
            CHECK_NEAR (named (v) + (m == 0 ? " Mode, clicks" : " Version, clicks"), count ([&] (Processor& p, std::size_t at) { if (at > 0 && at % 33600 == 0) p.setParam (menuIndex (m), menuValue (place++ % (2 + m))); }), 0, 0);
        }
    }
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
