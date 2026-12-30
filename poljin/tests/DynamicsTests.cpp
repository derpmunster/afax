// Paine's classics, Railo's harmony and pitch bend, the tuner and the input step.
// With POLJIN_DI=<folder of recorded guitar, wav, 48 kHz> they are also measured on real playing.
#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "dynamics/Dynamics.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include <tkt/DenormalGuard.h>
#include <atomic>
#include <chrono>
#include <complex>
#include <filesystem>
#include <limits>
#include <numbers>
#include <optional>
#include <thread>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

namespace {

constexpr int kRate = 48000;
constexpr double kTau = 2 * std::numbers::pi;
enum { Squeeze, Attack, Release, PaineBlend, PaineLevel };
enum { Down, Up, Dry, Tone };

struct Turn { int knob; double value; };
using Turns = std::vector<Turn>;
struct Mode { PedalType type; int place; };

std::string nameOf (Mode m) { return std::string (pedalInfo (m.type).name) + " " + std::string (pedalInfo (m.type).menus[0].places[static_cast<std::size_t> (m.place)]); }

/** A mode as the board has it, with Voiced around it. */
std::unique_ptr<Processor> make (Mode m, const Turns& turns = {}, double rate = kRate, int block = 512)
{
    auto p = makePedal (m.type);
    p->prepare (rate, block);
    p->setParam (menuIndex (0), menuValue (m.place));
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
        each (at);
        Context c;
        c.sampleRate = rate;
        c.clean = clean.data() + at;
        p.process (out.l.data() + at, out.r.data() + at, static_cast<int> (std::min (out.l.size() - at, static_cast<std::size_t> (block))), c);
    }
}
Stereo play (Processor& p, const Buffer& x, double rate = kRate, int block = 64)
{
    Stereo out { x, x };
    run (p, out, x, rate, block, [] (std::size_t) {});
    return out;
}

std::size_t samples (double seconds, double rate = kRate) { return static_cast<std::size_t> (std::lround (seconds * rate)); }
Buffer sine (double hz, double seconds, double peak, double rate = kRate)
{
    Buffer x (samples (seconds, rate));
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = static_cast<float> (peak * std::sin (kTau * hz * static_cast<double> (i) / rate) * std::min (1.0, static_cast<double> (i) / (0.01 * rate)));
    return x;
}
double level (const Buffer& x, double from, double to, double rate = kRate)
{
    return measure::rmsDb (measure::Signal (x).subspan (samples (from, rate), samples (to - from, rate)));
}
double db (double gain) { return 20 * std::log10 (std::abs (gain) + 1e-12); }
double gainOf (double decibels) { return std::pow (10, decibels / 20); }

struct Take { std::string name; Buffer x; };
/** How loud it is while it plays, in dBFS rms: pauses don't count, as in ÄfÄX's src/SetLevel.h. */
double playingDb (const Buffer& x)
{
    std::vector<double> power;
    for (std::size_t at = 0; at + 4800 <= x.size(); at += 4800) power.push_back (std::pow (10, measure::rmsDb (measure::Signal (x).subspan (at, 4800)) / 10));
    const auto over = [&] (double least) { double sum = 0; int n = 0; for (const double p : power) if (p > least) { sum += p; ++n; } return sum / std::max (1, n); };
    return 10 * std::log10 (over (0.1 * over (1e-5)));
}
/** The recordings, each at -18 dBFS rms while it plays, or a string by a formula where there are none. */
const std::vector<Take>& takes()
{
    static const auto all = []
    {
        std::vector<Take> t;
        if (const char* folder = std::getenv ("POLJIN_DI"))
            for (const auto& f : std::filesystem::directory_iterator (folder))
                if (f.path().extension() == ".wav") t.push_back ({ f.path().stem().string(), tkt::readWav (f.path().string()).channels[0] });
        if (t.empty()) t.push_back ({ "a string by a formula", guitar (12) });
        std::sort (t.begin(), t.end(), [] (const Take& a, const Take& b) { return a.name < b.name; });
        for (auto& one : t)
        {
            const auto gain = static_cast<float> (gainOf (-18 - playingDb (one.x)));
            for (auto& v : one.x) v *= gain;
        }
        return t;
    }();
    return all;
}

constexpr Mode kCountry { PedalType::Paine, 1 }, kOpto { PedalType::Paine, 2 }, kFet { PedalType::Paine, 3 };
constexpr Mode kHarmony { PedalType::Railo, 1 }, kBend { PedalType::Railo, 2 };

static const std::vector<Mode> modes { kCountry, kOpto, kFet, kHarmony, kBend };

} // namespace

//==============================================================================
TEST ("dynamics", "at their defaults the new modes are as loud as the guitar that goes in")
{
    for (const auto m : modes)
    {
        double low = 99, high = -99, sum = 0;
        for (const auto& t : takes())
        {
            const double by = rmsDb (play (*make (m), t.x).l) - rmsDb (t.x);
            if (std::getenv ("POLJIN_VERBOSE")) std::cout << "      " << t.name << " " << by << "\n";
            low = std::min (low, by);
            high = std::max (high, by);
            sum += by;
        }
        std::cout << "    " << nameOf (m) << ", " << takes().size() << " takes, mean " << sum / static_cast<double> (takes().size()) << " dB\n";
        const double room = std::getenv ("POLJIN_DI") != nullptr ? 1 : 2.5; // a string by a formula is not a guitar, as in EngineTests.cpp
        CHECK_NEAR ("least dB", low, 0, room);
        CHECK_NEAR ("most dB", high, 0, room);
    }
}

//==============================================================================
TEST ("dynamics", "Paine's classics: the static curve")
{
    // 1 kHz for two seconds at each level, Blend at 1. Published for these classes: the pedal limits (over 8:1), the opto
    // cell takes 3:1 to 4:1 over a wide knee, the FET unit 4:1 to 20:1 over a narrow one.
    struct Want { Mode m; double lowest, highest; };
    for (const auto& w : { Want { kCountry, 8, 20 }, Want { kOpto, 2.5, 4.5 }, Want { kFet, 8, 20 } })
    {
        std::vector<double> out;
        for (int in = -60; in <= 0; in += 6)
            out.push_back (level (play (*make (w.m, { { PaineBlend, 1 } }), sine (1000, 2, gainOf (in))).l, 1.5, 2) + 3.01);
        std::cout << "    " << nameOf (w.m) << ", in -60 to 0 dBFS peak in steps of 6, out:";
        for (const double o : out) std::cout << " " << std::round (10 * o) / 10;
        const double ratio = 12 / (out[10] - out[8]);
        std::cout << "\n";
        CHECK_NEAR ("  ratio from -12 to 0 dBFS", ratio, 0.5 * (w.lowest + w.highest), 0.5 * (w.highest - w.lowest));
        CHECK_NEAR ("  under the threshold a line, dB over 12", out[2] - out[0], 12, 0.1);
        for (std::size_t i = 1; i < out.size(); ++i) CHECK (out[i] > out[i - 1]);
    }
}

TEST ("dynamics", "Paine's classics: attack and release")
{
    // A steady value instead of a tone shows the gain at every sample. It steps from -40 to -6 dBFS and back.
    const auto times = [] (Mode m, double attack, double release, double held, double skip = 0) // `skip`: ms in which a filter sees the step, not the gain
    {
        const double rate = 192000; // so that microseconds can be seen
        auto p = make (m, { { PaineBlend, 1 }, { Attack, attack }, { Release, release } }, rate);
        Buffer x (samples (1 + held + 12, rate), 0.01f);
        const std::size_t up = samples (1, rate), down = samples (1 + held, rate);
        std::fill (x.begin() + static_cast<std::ptrdiff_t> (up), x.begin() + static_cast<std::ptrdiff_t> (down), 0.5f);
        const auto y = play (*p, x, rate).l;
        const auto gain = [&] (std::size_t i) { return db (static_cast<double> (y[i]) / static_cast<double> (x[i])); };
        const double open = gain (up - 1), shut = gain (down - 1);
        // The first bite may go past where it settles, so the attack is counted to 63 % of what is settled.
        const std::size_t past = samples (0.001 * skip, rate);
        std::size_t a = up + past, h = down + past, r = down + past;
        while (a < down && gain (a) > open + 0.63 * (shut - open)) ++a;
        while (h + 1 < x.size() && gain (h) < shut + 0.5 * (open - shut)) ++h;
        while (r + 1 < x.size() && gain (r) < shut + 0.9 * (open - shut)) ++r;
        double deepest = shut;
        for (std::size_t i = up + past; i < down; ++i) deepest = std::min (deepest, gain (i));
        return std::array<double, 5> { 1000 * static_cast<double> (a - up + 1) / rate, 1000 * static_cast<double> (h - down) / rate, 1000 * static_cast<double> (r - down) / rate, open - shut, shut - deepest };
    };
    const auto print = [] (const char* what, const std::array<double, 5>& t)
    { std::cout << "    " << what << ": attack " << t[0] << " ms (63 %), release " << t[1] << " ms (half) and " << t[2] << " ms (90 %), " << t[3] << " dB taken, " << t[4] << " dB more at first\n"; };

    auto t = times (kCountry, 0.4, 0.4, 2, 0.5);
    print ("Country squash, defaults", t);
    CHECK (t[0] > 2 && t[0] < 15 && t[2] > 300 && t[2] < 2500); // published: a few ms, and about a second
    CHECK (t[4] > 1.5); // the bloom: the note swells after the stroke
    t = times (kOpto, 0.4, 0.4, 0.3);
    print ("Studio opto, defaults, held 0.3 s", t);
    CHECK_NEAR ("  attack, ms (published: 10)", t[0], 10, 4);
    CHECK_NEAR ("  half of it back, ms (published: about 60)", t[1], 60, 25);
    CHECK (t[2] > 200);
    const auto longer = times (kOpto, 0.4, 0.4, 10);
    print ("Studio opto, defaults, held 10 s", longer);
    CHECK (longer[2] > 2 * t[2] && longer[2] < 8000); // published: 0.5 to 5 s for the rest, by how long and hard it has worked
    t = times (kFet, 0, 0, 1);
    print ("Studio FET, Attack 0, Release 0", t);
    CHECK (t[0] <= 0.080); // published: 0.02. A gain that falls within one sample would be a tick, so it is eased over 25 us
    CHECK_NEAR ("  release 63 % is published as 50 ms; half, ms", t[1], 35, 20);
    t = times (kFet, 1, 1, 1);
    print ("Studio FET, Attack 1, Release 1", t);
    CHECK_NEAR ("  attack, ms (published: 0.8)", t[0], 0.8, 0.2);
    CHECK_NEAR ("  half, ms, for a published 1100 at 63 %", t[1], 760, 350);
    t = times (kFet, 0.4, 0.4, 1);
    print ("Studio FET, defaults", t);
}

TEST ("dynamics", "Paine's opto: a loud first note after a rest doesn't jump out")
{
    // The takes begin after two seconds of nothing, their highest peak at 0 dBFS, and so does a chord that is there at once.
    auto all = takes();
    all.push_back ({ "a chord at once", {} });
    for (std::size_t i = 0; i < samples (1); ++i)
    {
        double v = 0;
        for (const double hz : { 82.41, 123.47, 164.81, 207.65 }) v += std::sin (kTau * hz * static_cast<double> (i) / kRate) * std::exp (-static_cast<double> (i) / (0.6 * kRate));
        all.back().x.push_back (static_cast<float> (v));
    }
    double most = -99, settled = 99;
    for (const auto& t : all)
    {
        Buffer x (samples (2), 0.0f);
        x.insert (x.end(), t.x.begin(), t.x.begin() + static_cast<std::ptrdiff_t> (std::min (t.x.size(), samples (6))));
        const auto gain = static_cast<float> (gainOf (-measure::samplePeakDb (x)));
        for (auto& v : x) v *= gain;
        for (const double squeeze : { 0.5, 1.0 })
            for (const double attack : { 0.4, 1.0 })
            {
                const double peak = measure::samplePeakDb (play (*make (kOpto, { { Squeeze, squeeze }, { Attack, attack }, { PaineBlend, 1 } }), x).l);
                if (peak > 2.5) std::cout << "    " << t.name << ", Squeeze " << squeeze << ", Attack " << attack << ": " << peak << " dBFS\n";
                most = std::max (most, peak);
                settled = std::min (settled, peak);
            }
    }
    CHECK_NEAR ("highest peak out for 0 dBFS in, dB", most, 0, 2.5); // a sound that is there from one sample to the next gets a little past
    CHECK (settled > -8); // and the stroke still stands out over the -10 dBFS where the cell settles
}

TEST ("dynamics", "Paine's classics: distortion")
{
    for (const auto m : { kCountry, kOpto, kFet })
        for (const double hz : { 110.0, 1000.0 })
        {
            const double f = std::round (hz * 65536 / kRate) * kRate / 65536;
            const auto y = play (*make (m, { { PaineBlend, 1 } }), sine (f, 4, gainOf (-12))).l;
            std::vector<std::complex<double>> z (65536);
            for (std::size_t i = 0; i < z.size(); ++i) z[i] = static_cast<double> (y[y.size() - z.size() + i]);
            measure::fft (z);
            const auto at = [&] (int h) { return std::abs (z[static_cast<std::size_t> (std::lround (f * h * 65536 / kRate))]); };
            double sum = 0;
            for (int h = 2; h < 20; ++h) sum += at (h) * at (h);
            const double thd = 100 * std::sqrt (sum) / at (1);
            std::cout << "    " << nameOf (m) << ", " << f << " Hz at -12 dBFS: " << thd << " %, second " << db (at (2) / at (1)) << " dB, third " << db (at (3) / at (1)) << " dB\n";
            CHECK (thd < (m.place == 2 ? 1 : 5));
            if (m.place == 3) CHECK (thd > 0.3);
        }
}

//==============================================================================
/** A note with twelve partials, like a string that never dies. */
static Buffer steady (const std::vector<double>& notes, double seconds, double peak = 0.2)
{
    Buffer x (samples (seconds), 0.0f);
    for (const double hz : notes)
        for (int h = 1; h <= 12 && h * hz < 6000; ++h)
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] += static_cast<float> (peak / h / h * std::sin (kTau * h * hz * static_cast<double> (i) / kRate + h * h) * std::min (1.0, static_cast<double> (i) / (0.01 * kRate)));
    return x;
}
/** The power spectrum of the last 2^17 samples with a window whose sides fall under -90 dB at once. */
static std::vector<double> spectrum (const Buffer& x)
{
    const std::size_t n = 1u << 17;
    std::vector<std::complex<double>> z (n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = kTau * static_cast<double> (i) / static_cast<double> (n);
        z[i] = static_cast<double> (x[x.size() - n + i]) * (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t));
    }
    measure::fft (z);
    std::vector<double> p (n / 2);
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = std::norm (z[i]);
    return p;
}
static double bendTo (double semitones) { return std::abs (semitones) / 12; }
static Turns bent (double semitones, double dry = 0) { return { { Down, semitones < 0 ? bendTo (semitones) : 0 }, { Up, semitones > 0 ? bendTo (semitones) : 0 }, { Dry, dry }, { Tone, 1 } }; }

TEST ("dynamics", "Railo's bend: in tune, and what a steady tone brings with it")
{
    double worst = 0, loudest = -200;
    for (const double hz : { 82.41, 146.83, 329.63, 659.26, 1000.0 })
        for (const double by : { -12.0, -7.0, -2.0, 2.0, 5.0, 12.0 })
        {
            const auto y = play (*make (kBend, bent (by)), sine (hz, 5, 0.2)).l;
            const double due = hz * std::exp2 (by / 12);
            const auto p = spectrum (y);
            const double bin = kRate / (2.0 * static_cast<double> (p.size()));
            std::size_t top = 1;
            for (std::size_t i = 1; i < p.size(); ++i) if (p[i] > p[top]) top = i;
            const double a = std::log (p[top - 1]), b = std::log (p[top]), c = std::log (p[top + 1]);
            const double off = measure::cents ((static_cast<double> (top) + 0.5 * (a - c) / (a - 2 * b + c)) * bin, due);
            double other = 0, where = 0;
            for (std::size_t i = static_cast<std::size_t> (20 / bin); i < p.size(); ++i)
                if (std::abs (static_cast<double> (i) * bin - due) > 3 && p[i] > other) { other = p[i]; where = static_cast<double> (i) * bin; }
            const double down = 10 * std::log10 (other / p[top]);
            worst = std::max (worst, std::abs (off));
            loudest = std::max (loudest, down);
            if (std::abs (off) > 1 || down > -45) std::cout << "    " << hz << " Hz by " << by << ": " << off << " cents, the strongest false tone " << down << " dB at " << where << " Hz\n";
        }
    CHECK_NEAR ("30 tones, farthest off, cents", worst, 0, 3);
    CHECK_NEAR ("strongest false tone, dB (target -40)", loudest, -70, 30);
}

TEST ("dynamics", "Railo's bend on chords: every note where it should be, and the rest under it")
{
    struct Chord { const char* name; std::vector<double> notes; };
    for (const auto& c : { Chord { "E5", { 82.41, 123.47, 164.81 } }, Chord { "E minor, open", { 82.41, 123.47, 164.81, 196.0, 246.94, 329.63 } }, Chord { "A minor seventh", { 110, 164.81, 196, 261.63, 329.63 } }, Chord { "a third", { 329.63, 415.3 } } })
        for (const double by : { -12.0, -5.0, -1.0, 2.0, 12.0, -12.01, 12.01 }) // the last two are the first mode's octaves, to compare with
        {
            const auto p = spectrum (play (std::abs (by) > 12 ? *make ({ PedalType::Railo, 0 }, bent (by)) : *make (kBend, bent (by)), steady (c.notes, 5, 0.1)).l);
            const double bin = kRate / (2.0 * static_cast<double> (p.size()));
            double right = 0, all = 0;
            for (std::size_t i = static_cast<std::size_t> (20 / bin); i < p.size(); ++i)
            {
                all += p[i];
                const double hz = static_cast<double> (i) * bin / std::exp2 (by / 12);
                bool near = false;
                for (const double n : c.notes) { const double h = std::max (1.0, std::round (hz / n)); near = near || (h <= 12 && std::abs (hz - h * n) < 3); }
                if (near) right += p[i];
            }
            std::cout << "    " << c.name << " by " << by << ": all that is not the chord " << 10 * std::log10 ((all - right) / right) << " dB\n";
        }
}

TEST ("dynamics", "Railo's new modes: the untouched sound isn't late, and the voice starts within 15 ms")
{
    for (const auto m : { kHarmony, kBend })
    {
        Buffer click (4800, 0.0f);
        click[1000] = 0.5f;
        const auto y = play (*make (m), click).l;
        std::size_t first = 0;
        while (first < y.size() && std::abs (y[first]) < 0.1f) ++first;
        CHECK_NEAR (nameOf (m) + ", samples late", static_cast<double> (first) - 1000, 0, 0);
        for (const double hz : { 41.2, 82.41, 196.0, 659.26 })
            for (const double by : { -12.0, -5.0, 4.0, 12.0 })
            {
                // Another note rings before, as in playing.
                Buffer x = steady ({ 110 }, 1.5, 0.02);
                const auto note = steady ({ hz }, 0.5, 0.3);
                const std::size_t at = samples (1);
                for (std::size_t i = 0; i < note.size(); ++i) x[at + i] = note[i];
                const Turns harmony { { Down, by < 0 ? (by < -10 ? 1 : 0.5) : 0 }, { Up, by > 0 ? (by > 10 ? 1 : 1.0 / 6) : 0 }, { Dry, 0 }, { Tone, 1 } };
                const auto voice = play (*make (m, m.place == 1 ? harmony : bent (by)), x).l;
                const double full = level (voice, 1.2, 1.4);
                double starts = 99;
                for (int ms = 0; ms < 60; ++ms) if (level (voice, 1 + 0.001 * ms, 1.004 + 0.001 * ms) > full - 15) { starts = ms + 2; break; }
                if (starts > 12) std::cout << "    " << nameOf (m) << ", " << hz << " Hz by " << by << ": " << starts << " ms\n";
                CHECK (starts <= 15);
            }
    }
}

/** Plucked strings, one after the other, with what a hand does to the pitch: `bend (note, seconds)` in semitones. */
template <typename Bend>
static Buffer melody (const std::vector<int>& notes, double each, Bend&& bend)
{
    Buffer x (samples (each * static_cast<double> (notes.size())), 0.0f);
    for (std::size_t k = 0; k < notes.size(); ++k)
    {
        const std::size_t from = samples (each * static_cast<double> (k)), n = samples (each);
        std::array<double, 12> phase {};
        for (std::size_t i = 0; i < n && from + i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / kRate, hz = 440 * std::exp2 ((notes[k] - 69 + bend (k, t)) / 12);
            const double ends = std::min (1.0, (each - t) / 0.01);
            for (std::size_t h = 0; h < phase.size(); ++h)
            {
                const double order = static_cast<double> (h + 1);
                phase[h] += kTau * hz * order * std::sqrt (1 + 0.0001 * order * order) / kRate;
                x[from + i] += static_cast<float> (0.25 / order * std::exp (-t * (1.5 + 0.8 * order)) * std::min (1.0, t / 0.0008) * ends * std::sin (phase[h]));
            }
        }
    }
    return x;
}
static double noteOf (double hz) { return 69 + 12 * std::log2 (hz / 440); }
/** The pitch of the voice, or nothing, `at` seconds. */
static std::optional<double> heard (const Buffer& x, double at, double window = 0.06)
{
    const std::size_t from = samples (at - 0.5 * window), n = samples (window);
    if (at < window || from + n > x.size()) return {};
    const auto hz = measure::pitch (measure::Signal (x).subspan (from, n), kRate);
    return hz ? std::optional (noteOf (*hz)) : std::nullopt;
}
/** `steps` places up or down in the major key of `root`, written here again on its own. Nothing for a note outside. */
static std::optional<int> inKey (int root, int note, int steps)
{
    std::vector<int> scale;
    for (int n = -36; n < 164; ++n) for (const int d : { 0, 2, 4, 5, 7, 9, 11 }) if (((n - root) % 12 + 12) % 12 == d) scale.push_back (n);
    const auto at = std::find (scale.begin(), scale.end(), note);
    return at == scale.end() ? std::nullopt : std::optional (*(at + steps));
}

TEST ("dynamics", "Railo's harmony: a scale, with a third above and a sixth below, and it learns the key")
{
    // Up and down the scale of each key, with hardly anything to go by at first
    int right = 0, all = 0, early = 0, earlyAll = 0;
    double most = 0;
    for (const int root : { 0, 2, 4, 7, 9, 10 })
        for (const bool up : { true, false })
        {
            std::vector<int> notes;
            for (const int d : { 0, 2, 4, 5, 7, 9, 11, 12, 11, 9, 7, 5, 4, 2, 0, 4, 7, 12, 9, 5, 2, 7, 0 }) notes.push_back (50 + (root + 10) % 12 + d);
            const auto x = melody (notes, 0.3, [] (std::size_t, double) { return 0.0; });
            const auto p = make (kHarmony, { { Down, up ? 0 : 4.0 / 6 }, { Up, up ? 1.0 / 6 : 0 }, { Dry, 0 }, { Tone, 1 } });
            const auto y = play (*p, x).l;
            for (std::size_t k = 0; k < notes.size(); ++k)
            {
                const auto got = heard (y, 0.3 * static_cast<double> (k) + 0.2, 0.12);
                const int due = *inKey (root, notes[k], up ? 2 : -5);
                const bool ok = got && std::abs (*got - due) < 0.3;
                (k < 7 ? early : right) += ok;
                (k < 7 ? earlyAll : all) += 1;
                const auto own = heard (x, 0.3 * static_cast<double> (k) + 0.2, 0.12);
                if (ok && own) most = std::max (most, 100 * std::abs (*got - *own - (due - notes[k])));
            }
        }
    CHECK_NEAR ("the first seven notes ever, % right", 100.0 * early / earlyAll, 85, 15);
    CHECK_NEAR ("the notes after that, % right", 100.0 * right / all, 100, 1);
    CHECK_NEAR ("farthest from the interval, cents", most, 0, 3);
}

TEST ("dynamics", "Railo's key: Hold keeps it, Follow goes along")
{
    const auto song = [] (int root)
    {
        std::vector<int> notes;
        for (int k = 0; k < 2; ++k) for (const int d : { 0, 2, 4, 5, 7, 9, 11, 12, 7, 4, 0 }) notes.push_back (52 + (root + 8) % 12 + d);
        return melody (notes, 0.3, [] (std::size_t, double) { return 0.0; });
    };
    const auto p = makeHarmony();
    p->prepare (kRate, 512);
    p->reset();
    play (*p, song (0));
    CHECK (keyOf (*p) == 0);
    p->setParam (kKeyParam, 1.0f / (kKeyPlaces - 1));
    play (*p, song (6));
    CHECK (keyOf (*p) == 0);
    p->setParam (kKeyParam, 0);
    int bars = 0;
    while (keyOf (*p) != 6 && bars < 8) { play (*p, song (6)); ++bars; }
    std::cout << "    after 13 s in C, a change to F sharp is followed within " << 6.6 * bars << " s\n";
    CHECK (bars < 5);
}

TEST ("dynamics", "Railo's key: Hold keeps it through a reset, a new rate and a visit to Bend")
{
    std::vector<int> notes;
    for (int k = 0; k < 3; ++k) for (const int d : { 0, 2, 4, 5, 7, 9, 11, 12 }) notes.push_back (60 + d); // C major, not the G it begins with
    const auto p = make (kHarmony, { { Down, 0 }, { Up, 1.0 / 6 }, { Dry, 0 }, { Tone, 1 } });
    play (*p, melody (notes, 0.4, [] (std::size_t, double) { return 0.0; }));
    p->setParam (menuIndex (1), menuValue (1));
    // F is in C and not in G: a third above it is A, four semitones up. Over D it is F, three.
    const auto third = [&] (const char* when)
    {
        const auto y = play (*p, melody ({ 65, 62 }, 0.6, [] (std::size_t, double) { return 0.0; })).l;
        const auto a = heard (y, 0.4, 0.12), b = heard (y, 1.0, 0.12);
        CHECK_NEAR (std::string ("over F4, ") + when, a ? *a - 65 : 99, 4, 0.3);
        CHECK_NEAR (std::string ("over D4, ") + when, b ? *b - 62 : 99, 3, 0.3);
    };
    third ("learned");
    p->reset();
    third ("after reset()");
    p->prepare (kRate, 512);
    p->reset();
    third ("after prepare()");
    p->setParam (menuIndex (0), menuValue (2));
    play (*p, Buffer (samples (1), 0.0f));
    p->setParam (menuIndex (0), menuValue (1));
    play (*p, Buffer (samples (1), 0.0f));
    third ("after a visit to Bend");
    p->setParam (menuIndex (1), menuValue (0));
    p->reset(); // bypassed while it followed
    p->setParam (menuIndex (1), menuValue (1));
    third ("after reset() in Follow");
}

TEST ("dynamics", "Railo's key: one that is chosen is right from the first note, whatever is played")
{
    for (const int root : { 0, 3, 11 })
    {
        const auto pedal = makePedal (PedalType::Railo);
        const float place = menuValue (root + 2);
        for (const auto& [i, v] : { std::pair { menuIndex (0), menuValue (1) }, std::pair { menuIndex (1), place }, std::pair<int, float> { Down, 0 }, std::pair<int, float> { Up, 1.0f / 6 }, std::pair<int, float> { Dry, 0 }, std::pair<int, float> { Tone, 1 } })
            pedal->setParam (i, v);
        pedal->prepare (kRate, 512);
        pedal->reset();
        std::vector<int> notes;
        for (const int d : { 11, 9, 5, 2, 0, 4, 7 }) notes.push_back (50 + (root + 10) % 12 + d);
        const auto y = play (*pedal, melody (notes, 0.3, [] (std::size_t, double) { return 0.0; })).l;
        for (std::size_t k = 0; k < notes.size(); ++k)
        {
            const auto got = heard (y, 0.3 * static_cast<double> (k) + 0.2, 0.12);
            CHECK (got && std::abs (*got - *inKey (root, notes[k], 2)) < 0.3);
        }
    }
}

TEST ("dynamics", "Railo's harmony: low strings down to B0 get their own interval at every rate")
{
    // The third above in C major. Where the listener hears no note, the voice stands an octave up.
    for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        int wrong = 0, count = 0;
        for (const int note : { 23, 24, 26, 28, 29, 31, 33, 35, 36, 38, 40 })
        {
            Buffer x (samples (2, rate));
            const double hz = 440 * std::exp2 ((note - 69) / 12.0);
            for (int h = 1; h <= 25 && h * hz < 6000; ++h)
                for (std::size_t i = 0; i < x.size(); ++i)
                {
                    const double t = static_cast<double> (i) / rate;
                    x[i] += static_cast<float> (0.1 * (h == 1 ? 0.5 : 1) / h * std::exp (-t * (0.3 + 0.2 * h)) * std::min (1.0, t / 0.001) * std::sin (kTau * h * hz * t + h));
                }
            const auto y = play (*make (kHarmony, { { menuIndex (1), 2 }, { Down, 0 }, { Up, 1.0 / 6 }, { Dry, 0 }, { Tone, 1 } }, rate), x, rate).l;
            // Which of the semitones up to an octave has the most power on its first three partials, in the last 1.4 s
            int best = 0;
            double most = 0;
            for (int by = 0; by <= 12; ++by)
            {
                double power = 0;
                for (int h = 1; h <= 3; ++h)
                {
                    std::complex<double> sum;
                    const std::size_t n = samples (1.4, rate), from = y.size() - n;
                    const auto turn = std::polar (1.0, -kTau * h * hz * std::exp2 (by / 12.0) / rate);
                    std::complex<double> at = 1;
                    for (std::size_t i = 0; i < n; ++i, at *= turn) sum += static_cast<double> (y[from + i]) * (0.5 - 0.5 * std::cos (kTau * static_cast<double> (i) / static_cast<double> (n))) * at;
                    power += std::norm (sum);
                }
                if (power > most) { most = power; best = by; }
            }
            ++count;
            if (best == *inKey (0, note, 2) - note) continue;
            ++wrong;
            std::cout << "    " << rate << " Hz, note " << note << ": " << best << " semitones up\n";
        }
        CHECK_NEAR ("at " + std::to_string (static_cast<int> (rate)) + " Hz, wrong of " + std::to_string (count), wrong, 0, 0);
    }
}

TEST ("dynamics", "Railo's bend: at rest it is a wire, and it lands on a semitone")
{
    const auto x = guitar (3);
    const auto same = play (*make (kBend, bent (0)), x).l;
    double most = 0;
    for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, std::abs (static_cast<double> (same[i] - x[i])));
    CHECK_NEAR ("Up and Down at 0, largest difference", most, 0, 1e-6);
    // Up glides from 0 to 0.42, a hair over a fourth (5.04 semitones), and to 0.625, which is meant to be between two notes.
    const auto tone = sine (220, 5, 0.2);
    const auto p = make (kBend, bent (0));
    Stereo out { tone, tone };
    run (*p, out, tone, kRate, 64, [&] (std::size_t at)
    {
        const double t = static_cast<double> (at) / kRate;
        p->setParam (Up, static_cast<float> (t < 1 ? 0 : t < 2.5 ? 0.42 * std::min (1.0, (t - 1) / 0.4) : 0.625));
    });
    CHECK_NEAR ("Up at 0.42, semitones", *heard (out.l, 2.2, 0.2) - 57, 5, 0.01);
    CHECK_NEAR ("Up at 0.625, semitones", *heard (out.l, 4, 0.2) - 57, 7.5, 0.01);
    CHECK_NEAR ("clicks", static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size()), 0, 0);
}

TEST ("dynamics", "Railo's harmony: vibrato and bends")
{
    const std::vector<int> scale { 64, 67, 69, 71, 74, 76, 74, 71, 69, 67, 64, 62 }; // E minor
    auto notes = scale;
    notes.insert (notes.end(), { 69, 71, 74, 69 });
    const auto shake = [&] (std::size_t k, double t)
    {
        if (k < scale.size()) return 0.0;
        if (k < 14) return 0.45 * std::sin (kTau * 5.5 * t) * std::min (1.0, 3 * t);           // vibrato, 45 cents to each side
        return 2 * std::clamp ((t - 0.25) / 0.15, 0.0, 1.0);                                    // bent up by a whole tone: D to E, A to B
    };
    const auto x = melody (notes, 0.8, shake);
    const auto y = play (*make (kHarmony, { { Down, 0 }, { Up, 1.0 / 6 }, { Dry, 0 }, { Tone, 1 } }), x).l;
    double low = 99, high = -99;
    for (std::size_t k = 12; k < 14; ++k)
        for (double t = 0.2; t < 0.7; t += 0.02)
        {
            // The voice is a little behind, so the two are compared where they are most alike.
            const auto own = heard (x, 0.8 * static_cast<double> (k) + t, 0.03);
            double best = 99;
            for (double late = 0; own && late < 0.035; late += 0.004)
                if (const auto got = heard (y, 0.8 * static_cast<double> (k) + t + late, 0.03); got && std::abs (*got - *own - (k == 12 ? 3 : 3)) < std::abs (best)) best = *got - *own - 3;
            low = std::min (low, best);
            high = std::max (high, best);
        }
    std::cout << "    in vibrato the interval strays from " << 100 * low << " to " << 100 * high << " cents (short windows and the delay are in it)\n";
    CHECK (low > -0.25 && high < 0.25);
    for (const std::size_t k : { 14u, 15u })
    {
        const auto before = heard (y, 0.8 * static_cast<double> (k) + 0.17, 0.08), after = heard (y, 0.8 * static_cast<double> (k) + 0.65, 0.12);
        CHECK (before && after);
        if (! before || ! after) continue;
        CHECK_NEAR ("  before the bend, a third above", *before, *inKey (7, notes[k], 2), 0.2);
        CHECK_NEAR ("  after it", *after, *inKey (7, notes[k] + 2, 2), 0.2);
    }
}

TEST ("dynamics", "Railo's harmony on recordings: the share of notes that are right")
{
    for (const auto& t : takes())
    {
        if (t.name != "P3_10" && t.name != "P2_Vibrato") continue;
        const auto p = makeHarmony();
        p->prepare (kRate, 512);
        for (const auto& k : Turns { { Down, 0 }, { Up, 1.0 / 6 }, { Dry, 0 }, { Tone, 1 } }) p->setParam (k.knob, static_cast<float> (k.value));
        p->reset();
        Stereo out { t.x, t.x };
        std::vector<int> roots; // the key it goes by, every 64 samples: one recording is a run through all twelve notes
        run (*p, out, t.x, kRate, 64, [&] (std::size_t) { roots.push_back (keyOf (*p)); });
        int all = 0, third = 0, octave = 0, none = 0;
        for (double at = 1; at < static_cast<double> (t.x.size()) / kRate - 0.1; at += 0.05)
        {
            // One clear pitch for the measure that knows nothing of the pedal's own listener: the same in three windows on end
            const auto a = heard (t.x, at - 0.03), b = heard (t.x, at), c = heard (t.x, at + 0.03);
            if (level (t.x, at - 0.03, at + 0.03) < -45 || ! a || ! b || ! c || std::abs (*a - *b) > 0.3 || std::abs (*c - *b) > 0.3) continue;
            ++all;
            bool three = false, twelve = false, some = false;
            for (const double late : { 0.0, 0.01, 0.02, 0.03 })
                if (const auto got = heard (out.l, at + late))
                {
                    some = true;
                    const double by = *got - *b;
                    const int root = roots[samples (at + late) / 64];
                    // For a note in the key the third of the key, and for another one the partner of a neighbour, also in the key
                    for (const int note : { static_cast<int> (std::floor (*b)), static_cast<int> (std::ceil (*b)) })
                        for (const int own : { 2, 3, 4, 5 })
                            if (std::abs (by - own) < 0.35 && inKey (root, note + own, 0) && (! inKey (root, note, 0) || *inKey (root, note, 2) == note + own)) three = true;
                    twelve = twelve || std::abs (by - 12) < 0.35;
                }
            third += three;
            octave += ! three && twelve;
            none += ! some;
        }
        std::cout << "    " << t.name << ": " << all << " moments with a clear pitch; a third above " << 100.0 * third / std::max (1, all) << " %, the octave (more than one string rings) "
                  << 100.0 * octave / std::max (1, all) << " %, no clear pitch " << 100.0 * none / std::max (1, all) << " %, at the end the major key of " << roots.back() << " (0 is C)\n";
        CHECK_NEAR ("  in the key, a third or the octave, %", 100.0 * (third + octave) / std::max (1, all), 95, 5);
    }
}

TEST ("dynamics", "Railo's new modes: no clicks at the jumps")
{
    for (const auto m : { kHarmony, kBend })
        for (const double by : { -12.0, -5.0, 4.0, 12.0 })
        {
            const Turns harmony { { Down, by < 0 ? (by < -10 ? 1 : 0.5) : 0 }, { Up, by > 0 ? (by > 10 ? 1 : 1.0 / 6) : 0 }, { Dry, 0 }, { Tone, 1 } };
            const auto p = [&] { return make (m, m.place == 1 ? harmony : bent (by)); };
            const auto tone = play (*p(), steady ({ 82.41, 123.47, 207.65 }, 10, 0.1)).l, strings = play (*p(), guitar (10)).l;
            CHECK_NEAR (nameOf (m) + " by about " + std::to_string (static_cast<int> (by)) + ", a chord that stands", static_cast<double> (measure::clicks (measure::Signal (tone).subspan (4800), kRate).size()), 0, 0);
            int elsewhere = 0;
            for (const auto& c : measure::clicks (strings, kRate)) // a string by a formula begins with a jump, and the voice plays that too
                if (std::abs (std::remainder (c.seconds, 0.45)) > 0.001) { ++elsewhere; std::cout << "      at " << c.seconds << " s, " << c.stepDb << " dB\n"; }
            CHECK_NEAR ("  plucked strings, away from the strokes", elsewhere, 0, 0);
        }
    // Recordings are full of places that look like clicks. A voice an octave up reads them all twice as fast, so it is compared with the count.
    for (const auto& t : takes())
        if (t.name == "P3_10" || t.name == "P3_08" || t.name == "P3_02")
            std::cout << "    " << t.name << ": " << measure::clicks (t.x, kRate).size() << " places in the recording, a fifth up " << measure::clicks (play (*make (kBend, bent (7)), t.x).l, kRate).size()
                      << ", an octave up " << measure::clicks (play (*make (kBend, bent (12)), t.x).l, kRate).size() << ", down " << measure::clicks (play (*make (kBend, bent (-12)), t.x).l, kRate).size() << "\n";
}

TEST ("dynamics", "Railo's new modes: no click when a string is struck, wherever the voice is in a jump")
{
    // The strokes are heard in the clean string only, and the sound itself stands. So every break is the voice's own.
    int clicks = 0;
    for (const auto m : { kHarmony, kBend })
        for (const double by : { -12.0, 4.0, 12.0 })
            for (const double rate : { 44100.0, 48000.0, 96000.0 })
            {
                Buffer x (samples (20, rate)), clean (x.size(), 0.0f);
                for (std::size_t i = 0; i < x.size(); ++i)
                    for (const double hz : { 82.41, 123.47, 207.65 }) x[i] += static_cast<float> (0.1 * std::sin (kTau * hz * static_cast<double> (i) / rate + hz));
                tkt::Rng rng (3);
                int strokes = 0;
                for (double at = 0.5; at < 19.5; at += 0.075 + 0.05 * static_cast<double> (rng.uniform()), ++strokes)
                    for (std::size_t i = 0; i < samples (0.07, rate); ++i) clean[samples (at, rate) + i] = static_cast<float> (0.3 * std::exp (-static_cast<double> (i) / (0.004 * rate))) * rng.bipolar();
                const Turns harmony { { Down, by < 0 ? 1.0 : 0.0 }, { Up, by > 0 ? (by > 10 ? 1.0 : 1.0 / 6) : 0.0 }, { Dry, 0 }, { Tone, 1 } };
                Stereo out { x, x };
                run (*make (m, m.place == 1 ? harmony : bent (by), rate), out, clean, rate, 64, [] (std::size_t) {});
                const auto found = measure::clicks (measure::Signal (out.l).subspan (samples (0.3, rate)), rate);
                double worst = -200;
                for (const auto& c : found) worst = std::max (worst, c.stepDb);
                clicks += static_cast<int> (found.size());
                if (! found.empty()) std::cout << "    " << nameOf (m) << " by about " << by << " at " << rate << " Hz: " << found.size() << " clicks at " << strokes << " strokes, the largest step " << worst << " dBFS\n";
            }
    CHECK_NEAR ("clicks", clicks, 0, 0);
}

//==============================================================================
/** A plucked string that is stiff: partial h stands at h f sqrt (1 + B h^2). Its pitch is that of the first. `ground`: how strong the first is. */
static Buffer stiff (double hz, double stiffness, double seconds, double ground = 1, double hiss = 0.0002, double rate = kRate)
{
    Buffer x (samples (seconds, rate));
    tkt::Rng rng (5);
    const double base = hz / std::sqrt (1 + stiffness);
    for (int h = 1; h <= 25; ++h)
    {
        const double f = base * h * std::sqrt (1 + stiffness * h * h), slower = 1 / std::sqrt (hz / 80);
        if (f > 0.4 * rate) break;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / rate;
            x[i] += static_cast<float> (0.2 * (h == 1 ? ground : 1) / h * std::exp (-t * (0.5 + 0.3 * h) / std::max (0.3, slower)) * std::min (1.0, t / 0.001) * std::sin (kTau * f * t + h));
        }
    }
    for (auto& v : x) v += static_cast<float> (hiss) * rng.bipolar();
    return x;
}

TEST ("dynamics", "tuner: B0 to E6 within half a cent, on strings that are stiff")
{
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        double worst = 0, slowest = 0;
        int wrong = 0, count = 0;
        tkt::Rng rng (3);
        for (int note = 23; note <= 88; note += rate == 48000 ? 1 : 5)
        {
            const double off = 80 * static_cast<double> (rng.uniform()) - 40, hz = 440 * std::exp2 ((note - 69 + 0.01 * off) / 12);
            // Wound strings are stiffer the thicker they are; a bass's first partial hardly comes out of a bridge pickup.
            const auto x = stiff (hz, note < 40 ? 0.00025 : 0.0001, 1.5, note < 40 ? 0.15 : 0.7, 0.0002, rate);
            Tuner t;
            t.prepare (rate);
            double at = 99;
            for (std::size_t i = 0; i + 64 <= x.size(); i += 64)
            {
                t.listen (x.data() + i, 64);
                const auto r = t.read();
                const double now = static_cast<double> (i + 64) / rate, error = r.hz > 0 ? measure::cents (static_cast<double> (r.hz), hz) : 999;
                if (std::abs (error) < 3 && r.confidence > 0.5f) at = std::min (at, now);
                if (now < 0.6) continue;
                worst = std::max (worst, std::abs (error));
                if (r.note != note || std::abs (static_cast<double> (r.cents) - off) > 0.5 || r.confidence < 0.5f) ++wrong;
                ++count;
            }
            slowest = std::max (slowest, at);
        }
        std::cout << "    " << rate << " Hz, from 0.6 s after the stroke\n";
        CHECK_NEAR ("farthest off, cents", worst, 0, 0.5);
        CHECK_NEAR ("wrong readings of " + std::to_string (count), wrong, 0, 0);
        CHECK_NEAR ("the slowest note, seconds until it is within 3 cents", slowest, 0.15, 0.15);
    }
}

TEST ("dynamics", "tuner: how often, and what it says of recordings, noise and silence")
{
    // A string that is slowly tuned up gives a new answer each time.
    Buffer x (samples (4));
    double phase = 0;
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float> (0.2 * std::sin (phase += kTau * 110 * (1 + 0.01 * static_cast<double> (i) / kRate) / kRate));
    Tuner t;
    t.prepare (kRate);
    int news = 0;
    float last = 0;
    for (std::size_t i = 0; i + 64 <= x.size(); i += 64) { t.listen (x.data() + i, 64); if (const float hz = t.read().hz; hz != last) { last = hz; ++news; } }
    CHECK_NEAR ("answers in a second", news / 4.0, 20, 3);

    const Buffer quiet (samples (1), 0.0f);
    t.listen (quiet.data(), static_cast<int> (quiet.size()));
    CHECK (t.read().hz <= 0 && t.read().confidence <= 0);
    tkt::Rng rng (1);
    int sure = 0;
    Buffer noise (4800);
    for (int k = 0; k < 100; ++k) { for (auto& v : noise) v = 16 * rng.bipolar(); t.listen (noise.data(), 4800); sure += t.read().confidence > 0.5f; CHECK (std::isfinite (t.read().hz)); }
    CHECK_NEAR ("of 100 looks at noise, sure of a note", sure, 0, 3);
    noise[7] = std::numeric_limits<float>::quiet_NaN();
    t.listen (noise.data(), 4800);
    for (int k = 0; k < 20; ++k) t.listen (x.data() + 4800 * k, 4800);
    CHECK_NEAR ("after a NaN, cents off A2", static_cast<double> (t.read().hz) > 0 ? measure::cents (static_cast<double> (t.read().hz), 110 * 1.0195) : 999, 0, 6);

    for (const auto& take : takes())
    {
        if (take.name != "P2_Vibrato" && take.name != "P3_10") continue;
        t.reset();
        std::vector<double> off;
        int sureOf = 0, octaves = 0;
        for (std::size_t i = 0; i + 2400 <= take.x.size(); i += 2400)
        {
            t.listen (take.x.data() + i, 2400);
            const double at = static_cast<double> (i + 2400) / kRate - 0.18; // the middle of what it looks at
            const auto a = heard (take.x, at - 0.06), b = heard (take.x, at, 0.2), c = heard (take.x, at + 0.06);
            if (! a || ! b || ! c || std::abs (*a - *c) > 0.05 || t.read().confidence < 0.8f) continue; // a steady note
            ++sureOf;
            const double by = noteOf (static_cast<double> (t.read().hz)) - *b;
            if (std::abs (by) > 0.5) ++octaves; else off.push_back (100 * std::abs (by));
        }
        if (off.empty()) continue;
        std::sort (off.begin(), off.end());
        std::cout << "    " << take.name << ": " << sureOf << " looks at a steady note, " << octaves << " at another note than the other measure says; from it, in cents: middle " << off[off.size() / 2] << ", 95 % within " << off[off.size() * 95 / 100] << "\n";
        if (take.name == "P2_Vibrato") CHECK (off[off.size() / 2] < 1.5); // in the other one two strings ring most of the time
    }
}

TEST ("dynamics", "tuner: in the engine it mutes with a fade, and costs nothing when it is off")
{
    Engine e;
    e.setBoard (board ("pakkanen.1 | kaiku.1"));
    e.prepare (kRate, 512);
    const auto x = stiff (110, 0.0001, 6);
    Stereo out { x, x };
    const std::size_t on = samples (2) / 64 * 64, offAt = samples (4) / 64 * 64;
    int allocations = 0;
    for (std::size_t at = 0; at + 64 <= x.size(); at += 64)
    {
        const AllocationCounter counter;
        if (at == on) e.setParam (ParamId::Tuner, 1);
        if (at == offAt) e.setParam (ParamId::Tuner, 0);
        e.process (out.l.data() + at, out.r.data() + at, 64, {});
        allocations += counter.count();
        if (at + 64 == on) CHECK (e.tuner().read().hz <= 0);
        if (at + 64 == samples (3)) { CHECK (e.tuner().read().note == 45); CHECK_NEAR ("cents", static_cast<double> (e.tuner().read().cents), 0, 0.5); }
    }
    CHECK (allocations == 0);
    std::size_t silent = on;
    while (silent < offAt && std::abs (out.l[silent]) > 0) ++silent;
    CHECK_NEAR ("ms until it is silent", 1000 * static_cast<double> (silent - on) / kRate, 20, 0.5);
    double most = 0;
    for (std::size_t i = silent; i < offAt; ++i) most = std::max (most, std::abs (static_cast<double> (out.l[i])));
    CHECK_NEAR ("loudest sample while it is on", most, 0, 0);
    CHECK (level (out.l, 5, 5.5) > -70);
    CHECK_NEAR ("clicks", static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size()), 0, 0);

    Tuner t;
    t.prepare (kRate);
    double best = 1e9, longest = 1e9;
    for (int k = 0; k < 10; ++k)
    {
        const auto start = std::chrono::steady_clock::now();
        double one = 0;
        for (std::size_t at = 0; at + 64 <= samples (1); at += 64)
        {
            const auto from = std::chrono::steady_clock::now();
            t.listen (x.data() + at, 64);
            one = std::max (one, std::chrono::duration<double> (std::chrono::steady_clock::now() - from).count());
        }
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
        longest = std::min (longest, one);
    }
    std::cout << "    it takes " << 100 * best << " % of a core while it is on (target 1), and the longest block of 64 samples " << 100 * longest * kRate / 64 << " % of its time\n";
    CHECK (100 * best < 4);
}

TEST ("dynamics", "tuner: no block has to do all the work, and the blocks change nothing")
{
    for (const double rate : { 48000.0, 192000.0 })
    {
        const auto x = stiff (110, 0.0001, 1.5, 1, 0.0002, rate);
        std::vector<double> least; // of each block, the shortest of many runs: other programs on the machine only ever add
        std::vector<float> first;
        for (int k = 0; k < 24; ++k)
        {
            Tuner t;
            t.prepare (rate);
            std::vector<float> said;
            for (std::size_t at = 0, i = 0; at + 32 <= x.size(); at += 32, ++i)
            {
                const auto from = std::chrono::steady_clock::now();
                t.listen (x.data() + at, 32);
                const double one = std::chrono::duration<double> (std::chrono::steady_clock::now() - from).count();
                if (k == 0) least.push_back (one); else least[i] = std::min (least[i], one);
                said.push_back (t.read().hz);
            }
            if (k == 0) first = said;
        }
        const double longest = 100 * *std::max_element (least.begin(), least.end()) * rate / 32;
        std::cout << "    at " << rate << " Hz the dearest block of 32 samples takes " << longest << " % of its time\n";
        CHECK (longest < 12);
        for (const std::size_t block : { 1u, 96u, 4096u })
        {
            Tuner t;
            t.prepare (rate);
            int differ = 0;
            for (std::size_t at = 0; at + block <= x.size(); at += block)
            {
                t.listen (x.data() + at, static_cast<int> (block));
                if ((at + block) % 32 == 0) differ += std::abs (t.read().hz - first[(at + block) / 32 - 1]) > 0;
            }
            CHECK_NEAR ("  in blocks of " + std::to_string (block) + ", readings that differ", differ, 0, 0);
        }
    }
}

TEST ("dynamics", "input step: any guitar comes to where the drives expect it")
{
    double heardFor = 0; // seconds
    const auto measured = [&heardFor] (InputStep& s, const Buffer& x, double rate = kRate)
    {
        s.prepare (rate);
        s.start();
        CHECK (s.state() == InputStep::State::Listening);
        float before = 0;
        const AllocationCounter counter;
        for (std::size_t at = 0; at + 64 <= x.size() && s.state() == InputStep::State::Listening; at += 64)
        {
            s.listen (x.data() + at, x.data() + at, 64);
            heardFor = static_cast<double> (at + 64) / rate;
            if (s.progress() < before) return -99.0;
            before = s.progress();
        }
        CHECK (counter.count() == 0);
        return s.state() == InputStep::State::Done ? static_cast<double> (s.gainDb()) : -99.0;
    };
    // Every recording is brought to a level that is wrong by a known amount, and one part of it is measured.
    double worst = 0, highest = -99, lowest = 99;
    int count = 0;
    for (const auto& t : takes())
        for (const double wrong : { -14.0, 0.0, 9.0 })
        {
            InputStep s;
            auto x = t.x;
            for (auto& v : x) v *= static_cast<float> (gainOf (wrong));
            const double gain = measured (s, x);
            const std::size_t part = std::max (samples (1), std::min (x.size(), samples (heardFor)));
            Buffer first (x.begin(), x.begin() + static_cast<std::ptrdiff_t> (part));
            const double level = playingDb (first) + gain;
            std::vector<double> peaks;
            for (std::size_t at = 0; at + 4800 <= part; at += 4800) peaks.push_back (measure::samplePeakDb (measure::Signal (first).subspan (at, 4800)) + gain);
            std::sort (peaks.begin(), peaks.end());
            if (std::getenv ("POLJIN_VERBOSE")) std::cout << "      " << t.name << " " << wrong << " dB: gain " << gain << ", then " << level << " dBFS rms, peaks " << peaks[peaks.size() * 19 / 20] << "\n";
            CHECK (gain > -90);
            worst = std::max (worst, std::abs (level + 18));
            highest = std::max (highest, peaks[peaks.size() * 19 / 20]);
            lowest = std::min (lowest, peaks[peaks.size() * 19 / 20]);
            ++count;
        }
    std::cout << "    " << count << " measurements; peaks end between " << lowest << " and " << highest << " dBFS\n";
    CHECK_NEAR ("farthest from -18 dBFS rms in what was measured, dB", worst, 0, 2);
    CHECK (highest < -1);

    InputStep s;
    const auto strum = guitar (3); // the hand stops early
    Buffer x (samples (9), 0.0f);
    std::copy (strum.begin(), strum.end(), x.begin());
    CHECK (measured (s, x) > -90);
    CHECK (measured (s, Buffer (samples (13), 0.0f)) < -90);
    CHECK (s.state() == InputStep::State::Nothing);
    s.start();
    s.cancel();
    s.listen (x.data(), x.data(), 4800);
    CHECK (s.state() == InputStep::State::Idle);
    CHECK_NEAR ("the same at 192 kHz, dB", measured (s, guitar (6, 192000), 192000), measured (s, guitar (6)), 1.5);

    // In the engine it hears what comes in, whatever the input knob is set to.
    std::array<double, 2> gains {};
    for (const std::size_t k : { 0u, 1u })
    {
        Engine e;
        e.setParam (ParamId::Input, k == 0 ? 0.0f : 12.0f);
        e.prepare (kRate, 512);
        e.inputStep().start();
        testtools::play (e, guitar (6), 64);
        CHECK (e.inputStep().state() == InputStep::State::Done);
        gains[k] = static_cast<double> (e.inputStep().gainDb());
    }
    CHECK_NEAR ("with the input knob 12 dB up, another answer by, dB", gains[1] - gains[0], 0, 0);
}

TEST ("dynamics", "input step: hum and hiss are not a guitar, and a quiet guitar over them is one")
{
    // What it says of `x`: the gain in dB, or nothing, and after how many seconds
    const auto ask = [] (const Buffer& x, double& seconds) -> std::optional<double>
    {
        InputStep s;
        s.prepare (kRate);
        s.start();
        std::size_t at = 0;
        for (; at + 64 <= x.size() && s.state() == InputStep::State::Listening; at += 64) s.listen (x.data() + at, x.data() + at, 64);
        seconds = static_cast<double> (at) / kRate;
        CHECK (s.state() == InputStep::State::Done || s.state() == InputStep::State::Nothing);
        return s.state() == InputStep::State::Done ? std::optional (static_cast<double> (s.gainDb())) : std::nullopt;
    };
    enum { Pure, Buzz, Hiss, Turning };
    const auto noise = [] (int kind, double hz, double decibels, double length)
    {
        Buffer x (samples (length));
        tkt::Rng rng (8);
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / kRate, turn = kTau * hz * t;
            double v = 0;
            if (kind == Buzz) for (int h = 1; h < 40; ++h) v += std::sin (h * turn + h * h) / h; else v = std::sin (turn);
            if (kind == Hiss) v = static_cast<double> (rng.gaussian());
            if (kind == Turning) v *= gainOf (6 * std::sin (kTau * 0.4 * t)); // somebody walks about with the guitar on
            x[i] = static_cast<float> (v);
        }
        const double gain = gainOf (decibels - rmsDb (x));
        for (auto& v : x) v *= static_cast<float> (gain);
        return x;
    };
    double seconds = 0;
    const char* names[] { "hum", "buzz", "hiss", "hum that comes and goes" };
    for (const int kind : { Pure, Buzz, Hiss, Turning })
        for (const double hz : { 50.0, 60.0 })
            for (const double level : { -58.0, -50.0, -40.0 })
            {
                const bool heard = ask (noise (kind, hz, level, 16), seconds).has_value();
                if (heard) std::cout << "    " << names[kind] << " of " << hz << " Hz at " << level << " dBFS rms was taken for a guitar\n";
                CHECK (! heard);
                CHECK_NEAR (std::string (names[kind]) + ", seconds until it gives up", seconds, 12, 0.2);
            }
    // Weak pickups, played softly: 26 dB too quiet, with hum 14 dB under them, from the start or after somebody has read the text first
    double worst = 0;
    for (const auto& t : takes())
        for (const double late : { 0.0, 6.0 })
        {
            auto x = noise (Buzz, 50, -58, 20);
            for (std::size_t i = 0; i < t.x.size() && samples (late) + i < x.size(); ++i) x[samples (late) + i] += static_cast<float> (gainOf (-26)) * t.x[i];
            const auto gain = ask (x, seconds);
            CHECK (gain.has_value());
            if (gain && std::getenv ("POLJIN_VERBOSE")) std::cout << "      " << t.name << ", " << late << " s late: " << *gain << " dB after " << seconds << " s\n";
            if (gain) worst = std::max (worst, std::abs (*gain - 24));
        }
    CHECK_NEAR ("a quiet guitar is brought up by 24 dB, the most there is; farthest from it, dB", worst, 0, 6);
}

TEST ("dynamics", "input step: a run that is started as another one ends is a run of its own")
{
    // The new start() falls into the very block in which the old run ends. The sound's thread takes only the blocks that it is given, so
    // however the threads are run, the new one can't have come to an end of its own.
    for (const bool plays : { false, true })
    {
        const auto block = [&] (int k)
        {
            std::array<float, 64> y {};
            if (plays) for (std::size_t i = 0; i < y.size(); ++i) y[i] = (k % 4 == 0 ? 0.5f : 0.1f) * (i % 2 == 0 ? 1.0f : -1.0f);
            return y;
        };
        InputStep s;
        s.prepare (1000);
        s.start();
        int length = 0;
        while (s.state() == InputStep::State::Listening) { const auto y = block (length++); s.listen (y.data(), y.data(), 64); }
        CHECK (s.state() == (plays ? InputStep::State::Done : InputStep::State::Nothing));

        std::atomic<int> given { 0 }, taken { 0 };
        std::atomic<bool> quit { false };
        std::thread sound ([&]
        {
            for (int k = 0; ! quit;)
            {
                if (taken == given) { if (++k % 4096 == 0) std::this_thread::yield(); continue; }
                const auto y = block (taken);
                s.listen (y.data(), y.data(), 64);
                ++taken;
            }
        });
        const auto wait = [&] { while (taken != given) std::this_thread::yield(); };
        tkt::Rng rng (3);
        int wrong = 0;
        for (int k = 0; k < 5000; ++k)
        {
            s.start();
            given = given + length - 1;
            wait();
            given = given + 1;
            for (int j = static_cast<int> (rng.uniform() * 400); j > 0; --j) std::atomic_signal_fence (std::memory_order_seq_cst);
            s.start();
            wait();
            given = given + 2;
            wait();
            if (s.state() != InputStep::State::Listening || s.progress() > 0.2f) ++wrong;
            given = (given + 3) / 4 * 4; // the guitar strikes again at the same places
            wait();
        }
        quit = true;
        sound.join();
        CHECK_NEAR (plays ? "a guitar, wrong answers in 5000" : "silence, wrong answers in 5000", wrong, 0, 0);
    }
}

//==============================================================================
// What the contract asks of every pedal.

TEST ("dynamics", "contract: the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    for (const auto m : modes)
    {
        const auto render = [&] (int block)
        {
            const auto p = make (m, {}, kRate, 1024);
            Stereo out { x, x };
            for (std::size_t i = 0; i < x.size(); ++i) out.r[i] *= 0.6f;
            tkt::Rng rng (4);
            run (*p, out, x, kRate, block, [&] (std::size_t at) { if (at % 4096 == 0) p->setParam (static_cast<int> (rng.uniform() * static_cast<float> (pedalInfo (m.type).numKnobs)), rng.uniform()); });
            return out;
        };
        const auto steady = render (1024);
        for (const int block : { 1, 16, 64, 512 }) { const auto heard = render (block); CHECK (heard.l == steady.l && heard.r == steady.r); }
    }
}

TEST ("dynamics", "contract: anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
        for (const auto type : { PedalType::Paine, PedalType::Railo })
        {
            const auto p = make ({ type, 1 }, {}, rate);
            CHECK (p->latencySamples() == 0);
            tkt::Rng rng (static_cast<std::uint64_t> (rate));
            Buffer l (512), r (512), clean (512);
            double peak = 0;
            int bad = 0, allocations = 0;
            for (int done = 0; done < 10 * rate;)
            {
                const int n = static_cast<int> (rng.uniform() * 513);
                const float loud = rng.uniform() < 0.1f ? 16.0f : rng.uniform() < 0.3f ? 1.0f : rng.uniform() < 0.3f ? 0.0f : 0.1f;
                for (std::size_t i = 0; i < 512; ++i) l[i] = clean[i] = loud * rng.bipolar(), r[i] = loud * rng.bipolar();
                if (rng.uniform() < 0.01f) l[0] = std::numeric_limits<float>::quiet_NaN(), r[0] = std::numeric_limits<float>::infinity();
                if (rng.uniform() < 0.01f) clean[0] = std::numeric_limits<float>::quiet_NaN();
                {
                    const AllocationCounter counter;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (kPedalSlots));
                    p->setParam (k, rng.uniform() < 0.01f ? std::numeric_limits<float>::quiet_NaN() : k < kMaxKnobs ? rng.uniform() : menuValue (static_cast<int> (rng.uniform() * 4)));
                    Context c;
                    c.sampleRate = rate;
                    c.clean = clean.data();
                    p->process (l.data(), r.data(), n, c);
                    allocations += counter.count();
                }
                for (int i = 0; i < n; ++i)
                    for (const float v : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] })
                        if (! std::isfinite (v)) ++bad; else peak = std::max (peak, std::abs (static_cast<double> (v)));
                done += n;
            }
            std::cout << "    " << pedalInfo (type).name << " at " << rate << " Hz: peak " << db (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
            CHECK (bad == 0 && allocations == 0 && peak <= 23); // two circuits that are faded may add up to a little over 16
        }
}

TEST ("dynamics", "contract: no click while the knobs are swept, and none in a steady tone")
{
    for (const auto m : modes)
        for (int k = -1; k < pedalInfo (m.type).numKnobs; ++k)
        {
            const auto x = sine (220, 8, 0.15);
            const auto p = make (m);
            Stereo out { x, x };
            run (*p, out, x, kRate, 64, [&] (std::size_t at)
            {
                const double s = static_cast<double> (at) / kRate;
                if (k < 0) return;
                if (s >= 2 && s < 5) p->setParam (k, static_cast<float> (0.5 + 0.5 * std::sin (kTau * 2 * s)));
                else if (s >= 5 && at % 9600 == 0) p->setParam (k, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
            });
            const auto found = measure::clicks (measure::Signal (out.l).subspan (4800), kRate);
            CHECK_NEAR (nameOf (m) + ", " + (k < 0 ? "nothing" : std::string (pedalInfo (m.type).knobs[static_cast<std::size_t> (k)].name)) + " turned, clicks", static_cast<double> (found.size()), 0, 0);
            for (std::size_t i = 0; i < std::min<std::size_t> (3, found.size()); ++i) std::cout << "      at " << found[i].seconds + 0.1 << " s, " << found[i].stepDb << " dB\n";
        }
}

/** Breaks that a compressor has made. The recordings are full of sharp places of their own, and one counts only if it is sharper
    than the same place was before, times the gain there. */
static int breaksMade (const std::string& name, const Buffer& x, const Buffer& y)
{
    const auto sharp = [] (const Buffer& v, std::size_t at)
    {
        double most = 0;
        for (std::size_t i = at - 6; i <= at + 6; ++i) most = std::max (most, std::abs (static_cast<double> (v[i - 2]) - 4 * static_cast<double> (v[i - 1]) + 6 * static_cast<double> (v[i]) - 4 * static_cast<double> (v[i + 1]) + static_cast<double> (v[i + 2])));
        return most;
    };
    const auto gain = [&] (std::size_t at)
    {
        double before = 0, after = 0;
        for (std::size_t i = at - 8; i <= at + 8; ++i) { before += static_cast<double> (x[i]) * static_cast<double> (x[i]); after += static_cast<double> (y[i]) * static_cast<double> (y[i]); }
        return std::sqrt (after / (before + 1e-15));
    };
    int made = 0;
    for (const auto& c : measure::clicks (y, kRate))
    {
        const auto at = samples (c.seconds);
        if (at < 200 || at + 200 > y.size() || sharp (y, at) < 1.5 * gain (at) * sharp (x, at)) continue;
        ++made;
        std::cout << "      " << name << " at " << c.seconds << " s, " << c.stepDb << " dB\n";
    }
    return made;
}
TEST ("dynamics", "Paine's classics: no pumping clicks in played guitar")
{
    for (const auto m : { kCountry, kOpto, kFet })
        for (const bool most : { false, true })
        {
            int made = 0;
            const Turns turns = most ? Turns { { Squeeze, 1 }, { Attack, 0 }, { Release, 0 }, { PaineBlend, 1 } } : Turns {};
            for (const auto& t : takes()) made += breaksMade (t.name, t.x, play (*make (m, turns), t.x).l);
            std::cout << "    " << nameOf (m) << (most ? ", full squeeze, fastest" : ", defaults") << ", breaks made: " << made << "\n";
            // The FET's fastest attack is one or two samples long, and as sharp as a pick that sets off from one sample to the next.
            if (! most || m.place != 3) CHECK (made == 0);
        }
}

TEST ("dynamics", "contract: a twin goes on exactly as the first one, and after reset() it is as new")
{
    const auto x = guitar (4);
    for (const auto m : modes)
    {
        const auto a = make (m, {}, kRate, 64), b = make (m, {}, kRate, 64);
        const auto first = play (*a, x);
        a->reset();
        const auto again = play (*a, x);
        CHECK (first.l == again.l && first.r == again.r);
        a->setParam (0, 0.8f);
        play (*a, x);
        {
            const AllocationCounter counter;
            CHECK (b->copyStateFrom (*a));
            CHECK (counter.count() == 0);
        }
        b->setParam (0, 0.8f);
        const auto one = play (*a, x), two = play (*b, x);
        CHECK (one.l == two.l && one.r == two.r);
    }
}

TEST ("dynamics", "contract: after reset() it is as new, wherever the knobs were turned before")
{
    const auto x = guitar (3);
    for (const auto m : modes)
    {
        int differ = 0;
        for (std::uint64_t trial = 1; trial <= 4; ++trial)
        {
            // Only one has played, but both know the knobs. The key is chosen: one that was learned is kept on purpose.
            const auto a = make (m, { { menuIndex (1), 5 } }, kRate, 64), b = make (m, { { menuIndex (1), 5 } }, kRate, 64);
            const auto turning = [&] (Processor& p, std::uint64_t seed, Processor* also) {
                Stereo out { x, x };
                tkt::Rng rng (seed);
                run (p, out, x, kRate, 64, [&] (std::size_t at)
                {
                    if (at % 2048 != 0) return;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (pedalInfo (m.type).numKnobs));
                    const float v = std::max (0.0f, 1.3f * rng.uniform() - 0.3f); // often 0, where Harmony's voices are off
                    p.setParam (k, v);
                    if (also != nullptr) also->setParam (k, v);
                });
                return out;
            };
            turning (*a, trial, b.get());
            a->reset();
            b->reset();
            const auto one = turning (*a, trial + 50, nullptr), two = turning (*b, trial + 50, nullptr);
            for (std::size_t i = 0; i < x.size(); ++i) differ += std::abs (one.l[i] - two.l[i]) > 0 || std::abs (one.r[i] - two.r[i]) > 0;
        }
        CHECK_NEAR (nameOf (m) + ", samples that differ", differ, 0, 0);
    }
}

TEST ("dynamics", "contract: silent when nothing is played, and cost")
{
    for (const auto m : modes)
    {
        const auto p = make (m, {}, kRate, 64);
        const auto x = guitar (1.8);
        double best = 1e9; // of many short runs: other programs on the machine only ever add
        for (int k = 0; k < 20; ++k)
        {
            const auto start = std::chrono::steady_clock::now();
            play (*p, x);
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 1.8);
        }
        const Buffer quiet (samples (30), 0.0f);
        play (*p, quiet);
        const auto start = std::chrono::steady_clock::now();
        const auto out = play (*p, quiet);
        const double resting = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 30;
        const double target = m.type == PedalType::Paine ? 0.5 : 1.5;
        std::cout << "    " << nameOf (m) << ": " << 100 * best << " % of a core (target " << target << "), resting " << 100 * resting << " %\n";
        CHECK (100 * best < 4 * target);
        CHECK (100 * resting < 4 * 0.3);
        CHECK (out.l == quiet && out.r == quiet);
    }
}
