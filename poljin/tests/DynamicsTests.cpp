// Paine's classics, Railo's harmony and pitch bend, the tuner and the input step.
// With POLJIN_DI=<folder of recorded guitar, wav, 48 kHz> they are also measured on real playing.
#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include <tkt/DenormalGuard.h>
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

} // namespace

//==============================================================================
TEST ("dynamics", "at their defaults the new modes are as loud as the guitar that goes in")
{
    for (const auto m : { kCountry, kOpto, kFet })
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
        CHECK_NEAR ("least dB", low, 0, 1);
        CHECK_NEAR ("most dB", high, 0, 1);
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
// What the contract asks of every pedal.

static const std::vector<Mode> modes { kCountry, kOpto, kFet };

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
            CHECK_NEAR (nameOf (m) + (most ? ", full squeeze, fastest" : ", defaults") + ", breaks made", made, 0, most ? 10 : 0); // the FET's fastest attack is one or two samples long, and as sharp as the pick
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
