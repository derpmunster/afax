#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include "engine/Quick.h"
#include "engine/SlowTwin.h"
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

/** One of this lane's circuits: a place in the pedal's menus. */
struct Place { PedalType type; int mode, voice; };
const std::vector<Place>& places()
{
    static const std::vector<Place> all { { PedalType::Kaiku, 0, 1 }, { PedalType::Kaiku, 0, 2 }, { PedalType::Kaiku, 0, 3 }, { PedalType::Usva, 2, 0 }, { PedalType::Usva, 3, 0 }, { PedalType::Usva, 4, 0 }, { PedalType::Usva, 5, 0 },
        { PedalType::Revontuli, 2, 0 }, { PedalType::Revontuli, 3, 0 }, { PedalType::Revontuli, 4, 0 }, { PedalType::Tuisku, 3, 0 } };
    return all;
}
std::string nameOf (const Place& c)
{
    const auto& info = pedalInfo (c.type);
    return std::string (info.name) + " " + std::string (info.numMenus > 1 ? info.menus[1].places[static_cast<std::size_t> (c.voice)] : info.menus[0].places[static_cast<std::size_t> (c.mode)]);
}
int blendOf (PedalType t) { return pedalInfo (t).numKnobs - 1; }
std::unique_ptr<Processor> make (const Place& c, Turns turns, double rate = kRate, int block = 512)
{
    turns.insert (turns.begin(), { { menuIndex (0), static_cast<double> (c.mode) }, { menuIndex (1), static_cast<double> (c.voice) } });
    return make (c.type, turns, rate, block);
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
Buffer noise (double seconds, float loud, double rate = kRate)
{
    tkt::Rng rng (12);
    auto x = silence (seconds, rate);
    for (auto& v : x) v = loud * rng.gaussian();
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

constexpr const char* kVoices[] { "Clean", "Tape", "Bucket", "Drum" };

/** The wet answer of the plate to a click. */
Stereo plateClick (double seconds, Turns turns, double rate = kRate)
{
    turns.push_back (kWetPlate);
    const auto p = make (PedalType::Usva, turns, rate);
    auto x = silence (seconds, rate);
    x[0] = 1;
    return play (*p, x, rate);
}

/** Usva's own places from Plate on: what Decay promises, and how long 4 kHz lasts against that. */
struct Tail { int mode; const char* name; double (*seconds) (double); double share, shareMore; };
constexpr Tail kTails[] { { 2, "Plate", plateSeconds, 0.25, 0.6 }, { 3, "Hall", hallSeconds, 0.32, 0.66 }, { 4, "Hall 1978", oldHallSeconds, 0.25, 0.45 }, { 5, "Spring", springSeconds, 0.45, 0.35 } };
Turn placeOf (const Tail& t) { return { 6, static_cast<double> (t.mode) }; }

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

TEST ("space", "echo: all voices have the same times")
{
    for (const int mode : { 0, 1 })
        for (int k = 0; k <= 12; ++k)
        {
            Buffer sound = silence (0.012);
            ping (sound, 0, 600, 0.2);
            auto x = silence (3);
            ping (x, 0, 600, 0.2);
            double late[4];
            for (const int voice : { 0, 1, 2, 3 })
            {
                const auto p = make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { 6, static_cast<double> (mode) }, { Time, k / 12.0 }, { Repeats, 0 }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho });
                const auto out = play (*p, x);
                late[voice] = lateness (out.l, sound, 1.4, 1.39);
            }
            const double off = std::max ({ std::abs (late[0] - late[1]), std::abs (late[0] - late[2]), std::abs (late[0] - late[3]) });
            CHECK (off < 1);
            if (off >= 1 || k % 6 == 0) std::cout << "    " << (mode == 0 ? "in time" : "free") << ", place " << k << ": clean " << late[0] << " ms, tape " << late[1] << ", bucket " << late[2] << ", drum " << late[3] << " ms\n";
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

TEST ("space", "echo: another time bends the pitch and arrives, without a click")
{
    for (const int voice : { 1, 2, 3 }) for (const auto& [from, to] : { std::pair { 7.0 / 12, 4.0 / 12 }, std::pair { 4.0 / 12, 7.0 / 12 }, std::pair { 1.0, 0.0 }, std::pair { 0.0, 1.0 } })
    {
        const auto x = sine (330, 12, 0.1f);
        const auto p = make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { Time, from }, { Repeats, 0.4 }, { Drift, 0 }, { Tone, 0.6 }, kNoDuck, kWetEcho });
        Stereo out { x, x };
        run (*p, out, x, kRate, 64, 120, [&, to = to] (std::size_t at) { if (at == 3 * kRate / 64 * 64) p->setParam (Time, static_cast<float> (to)); });
        double high = 0, low = 1e9;
        for (double t = 3.1; t < 5; t += 0.05)
            if (const auto hz = measure::pitch (measure::Signal (out.l).subspan (static_cast<std::size_t> (t * kRate), 2400), kRate)) { high = std::max (high, *hz); low = std::min (low, *hz); }
        const auto end = measure::pitch (measure::Signal (out.l).subspan (static_cast<std::size_t> (11.5 * kRate), 9600), kRate);
        std::cout << "    " << kVoices[voice] << ", Time " << from << " to " << to << ": 330 Hz goes from " << low << " to " << high << " Hz, and is " << end.value_or (0) << " Hz in the end\n";
        CHECK (voice == 3 || (to < from ? high > 360 : low < 300)); // three heads at once have no one pitch while they part
        CHECK (std::abs (end.value_or (0) - 330) < 1);
        const auto after = measure::Signal (out.l).subspan (2 * kRate);
        const auto found = measure::clicks (after, kRate);
        for (const auto& c : found) std::cout << "      at " << c.seconds + 2 << " s, " << c.stepDb << " dB, stands out by " << c.sharpness << " dB\n";
        CHECK_NEAR ("clicks", static_cast<double> (found.size()), 0, 0);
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

TEST ("space", "buckets: the first echo after silence has no corner in it")
{
    const double rate = 44100;
    Buffer x (static_cast<std::size_t> (rate));
    int clicks = 0;
    for (const double hz : { 110.0, 220.0, 330.0 })
        for (const double level : { 0.05, 0.15, 0.5 })
            for (const double time : { 0.1, 0.29, 0.4 })
            {
                for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float> (level * std::sin (2 * std::numbers::pi * hz * static_cast<double> (i) / rate));
                auto out = play (*make (Place { PedalType::Kaiku, 1, 2 }, { { Time, time }, { Duck, 0 }, { EchoBlend, 1 } }, rate), x, rate);
                clicks += static_cast<int> (measure::clicks (out.l, rate).size());
            }
    CHECK_NEAR ("clicks", clicks, 0, 0);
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

TEST ("space", "echo: at the top of Repeats the loop sings, and tape, buckets and tubes hold it")
{
    for (const int voice : { 1, 2, 3 }) for (const double repeats : { 0.8, 0.9, 1.0 })
        for (const bool noise : { false, true })
        {
            auto x = silence (40);
            const auto riff = guitar (2);
            std::copy (riff.begin(), riff.end(), x.begin());
            tkt::Rng rng (3);
            if (noise) for (std::size_t i = 0; i < 20 * kRate; ++i) x[i] = rng.bipolar();
            const auto out = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { Repeats, repeats }, kNoDuck, kWetEcho }), x);
            const double early = level (out.l, noise ? 21 : 3, noise ? 23 : 5), late = level (out.l, 37, 39);
            const auto p = powers (out.l, 36, 1 << 17);
            double sum = 0, weighted = 0;
            for (std::size_t i = 1; i < p.size(); ++i) { sum += p[i]; weighted += p[i] * std::log2 (static_cast<double> (i)); }
            std::cout << "    " << kVoices[voice] << ", Repeats " << repeats << (noise ? ", after full-scale noise: " : ", after a riff: ") << early << " dBFS, half a minute later " << late << ", peak " << measure::samplePeakDb (out.l)
                      << ", centered on " << (sum > 0 ? std::exp2 (weighted / sum) : 0.0) * kRate / (1 << 17) << " Hz\n";
            CHECK (measure::samplePeakDb (out.l) < 6);
            CHECK (repeats < 0.85 ? late < early - 20 : repeats < 1 || (late > -30 && late < 0));
        }
}

TEST ("space", "echo: the buckets' time and all three heads of the drum are where the song says")
{
    Buffer sound = silence (0.02);
    ping (sound, 0, 600, 0.2);
    for (const double bpm : { 73.0, 120.0, 180.0 })
        for (const double knob : { 1.0 / 12, 0.5, 7.0 / 12, 10.0 / 12 }) // a sixteenth, a dotted eighth, a quarter, a half
        {
            const double beats = knob < 0.3 ? 0.25 : knob < 0.55 ? 0.75 : knob < 0.7 ? 1 : 2, due = 60000 / bpm * beats;
            auto x = silence (4);
            ping (x, 0.5, 600, 0.2);
            for (const int voice : { 2, 3 })
            {
                const auto out = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { Time, knob }, { Repeats, 0 }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho }), x, kRate, 64, bpm);
                std::cout << "    " << kVoices[voice] << ", " << bpm << " bpm, " << beats << " beats: off by";
                for (const double head : { 0.5, 0.75, 1.0 })
                {
                    if (voice == 2 && head < 1) continue;
                    const double off = lateness (out.l, sound, 0.5 + 0.001 * due * head, 0.006) - 500 - due * head;
                    std::cout << " " << off;
                    CHECK (std::abs (off) < 1);
                }
                std::cout << " ms\n";
            }
        }
    // With Drift: how far the echoes stray
    for (const int voice : { 2, 3 })
    {
        auto x = silence (31);
        for (int k = 0; k < 30; ++k) ping (x, k, 600, 0.2);
        const auto out = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, { Time, 0.5 }, { Repeats, 0 }, { Tone, 1 }, kNoDuck, kWetEcho }), x);
        double sum = 0, most = 0;
        for (int k = 0; k < 30; ++k)
        {
            const double off = lateness (out.l, sound, k + 0.375, 0.006) - 1000 * k - 375;
            sum += off / 30;
            most = std::max (most, std::abs (off));
        }
        std::cout << "    " << kVoices[voice] << ", Drift at its default: the farthest of 30 is " << most << " ms off\n";
        CHECK_NEAR ("  mean error in ms", sum, 0, 0.5);
    }
}

TEST ("space", "echo: what is lost every time round, and the slower the clock the more")
{
    for (const int voice : { 2, 3 })
        for (const double time : { 0.7, 1.0 }) // 0.54 and 2 s
        {
            if (voice == 3 && time < 1) continue; // its heads would be too near to one another to be measured
            const double each = 0.025 * std::pow (80, time);
            auto x = silence (each * 4 + 1);
            x[0] = 0.05f;
            const auto out = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, kFree, { Time, time }, { Repeats, 0.7 }, { Drift, 0 }, kNoDuck, kWetEcho }), x);
            std::array<double, 4> before {};
            for (int k = 1; k <= 4; ++k)
            {
                const auto p = powers (out.l, each * k - 0.17, 16384);
                const std::array<double, 4> now { around (p, 100), around (p, 500), around (p, 2000), around (p, 4000) };
                std::cout << "    " << kVoices[voice] << ", " << each << " s, echo " << k << ": against 500 Hz, 100 Hz " << now[0] - now[1] << ", 2 kHz " << now[2] - now[1] << ", 4 kHz " << now[3] - now[1];
                if (k > 1)
                {
                    std::cout << " dB; 500 Hz fell by " << before[1] - now[1];
                    CHECK (now[0] - now[1] < before[0] - before[1] - 0.5 && now[2] - now[1] < before[2] - before[1] - 0.5);
                    CHECK_NEAR (" dB\n      against Repeats 0.7", before[1] - now[1], -20 * std::log10 (0.98 * 0.7), 1.5);
                }
                else std::cout << " dB\n";
                before = now;
            }
        }
    // The end of the highs against the clock, in one echo
    double was = 99;
    for (const double time : { 0.3, 0.6, 0.8, 1.0 })
    {
        const double each = 0.025 * std::pow (80, time);
        const auto x = noise (6, 0.05f);
        const auto out = play (*make (PedalType::Kaiku, { { 7, 2 }, kFree, { Time, time }, { Repeats, 0 }, { Tone, 1 }, { Drift, 0 }, kNoDuck, kWetEcho }), x);
        const auto a = measure::thirdOctaves (measure::Signal (out.l).subspan (3 * kRate), kRate);
        double middle = 0, end = 0;
        for (const auto& b : a) if (b.hz > 450 && b.hz < 550) middle = b.db - 10 * std::log10 (b.hz);
        for (const auto& b : a) if (b.hz > 550 && end == 0 && b.db - 10 * std::log10 (b.hz) < middle - 6) end = b.hz;
        std::cout << "    Bucket, Tone 1, " << 1000 * each << " ms: 6 dB down at " << end << " Hz\n";
        CHECK ((end == 0 ? 20000 : end) < was * 1000);
        was = (end == 0 ? 20000 : end) / 1000;
    }
}

TEST ("space", "echo: the buckets hiss only under a sound, and squeeze what is loud")
{
    const auto at = [] (float loud)
    {
        const auto out = play (*make (PedalType::Kaiku, { { 7, 2 }, { Repeats, 0 }, { Drift, 0 }, kNoDuck, kWetEcho }), sine (400, 3, loud));
        const auto p = powers (out.l, 1.5, 65536);
        double harmonics = 0;
        for (int k = 2; k <= 5; ++k) harmonics += std::pow (10, band (p, 400 * k - 8, 400 * k + 8) / 10);
        const double tone = band (p, 392, 408);
        // What lies between the harmonics, up to 6 kHz, as if it went on under them
        double between = 0;
        for (int k = 0; k < 15; ++k) between += std::pow (10, band (p, 400 * k + 60, 400 * k + 340) / 10) * 400 / 280;
        return std::array { tone - 20 * std::log10 (loud), 10 * std::log10 (harmonics + 1e-30) - tone, 10 * std::log10 (between + 1e-30) - tone };
    };
    const double small = at (0.003f)[0];
    for (const float loud : { 0.01f, 0.1f, 0.3f, 1.0f })
    {
        const auto [gain, harmonics, hiss] = at (loud);
        std::cout << "    peaks of " << loud << ": level " << gain - small << " dB against a very soft one, harmonics " << harmonics << " dB, hiss " << hiss << " dB under the tone\n";
        CHECK (hiss < -40 && gain - small < 0.6);
    }
    CHECK (at (1.0f)[0] < at (0.1f)[0] - 1);
    auto x = silence (8);
    const auto riff = guitar (1);
    std::copy (riff.begin(), riff.end(), x.begin());
    const auto out = play (*make (PedalType::Kaiku, { { 7, 2 }, { Repeats, 0 }, kNoDuck, kWetEcho }), x);
    std::cout << "    a second after the last echo: " << level (out.l, 2.5, 3) << " dBFS, and with nothing played at all " << rmsDb (play (*make (PedalType::Kaiku, { { 7, 2 } }), silence (1)).l) << " dBFS\n";
    CHECK (level (out.l, 2.5, 3) < -120 && rmsDb (play (*make (PedalType::Kaiku, { { 7, 2 } }), silence (1)).l) < -199);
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
    for (const int v : { 1, 2, 3 })
    {
    std::cout << "    " << kVoices[v] << "\n";
    for (const double blend : { 0.3, 0.5, 1.0 }) CHECK_NEAR ("wet level at Blend " + std::to_string (blend) + " against Clean, dB", wet (0, blend, v) - wet (0, blend, 0), 0, 2);
    for (const double duck : { 0.3, 1.0 }) CHECK_NEAR ("the echoes step back at Duck " + std::to_string (duck) + ", against Clean, dB", (wet (duck, 0.5, v) - wet (0, 0.5, v)) - (wet (duck, 0.5, 0) - wet (0, 0.5, 0)), 0, 2);
    }
}

//==============================================================================
TEST ("space", "tail: Decay is the time for 60 dB, up to over 20 seconds, and highs die sooner")
{
    for (const auto& t : kTails)
        for (const double tone : { 0.4, 1.0 })
            for (const double decay : { 0.0, 0.2, 0.4, 0.6, 0.8, 1.0 })
            {
                if (tone > 0.5 && decay < 0.7) continue;
                const double due = t.seconds (decay);
                const auto out = plateClick (std::min (30.0, 1 + due), { placeOf (t), { Decay, decay }, { PlateTone, tone } });
                const double middle = (rt60 (out.l, 250) + rt60 (out.r, 250) + rt60 (out.l, 500) + rt60 (out.r, 500)) / 4;
                // The old one goes round in half a second or more, so its shortest tails fall in steps.
                const double loose = t.mode == 4 ? (decay < 0.1 ? 0.35 : 0.17) : decay < 0.1 && t.mode == 3 ? 0.25 : 0.1;
                CHECK_NEAR (std::string (t.name) + ", Tone " + std::to_string (tone).substr (0, 3) + ", Decay " + std::to_string (decay).substr (0, 3) + ", 250 and 500 Hz, s", middle, due, loose * due);
                std::cout << "      125 Hz " << rt60 (out.l, 125) << ", 1 kHz " << rt60 (out.l, 1000) << ", 2 kHz " << rt60 (out.l, 2000) << ", 4 kHz " << rt60 (out.l, 4000) << ", 8 kHz " << rt60 (out.l, 8000) << " s\n";
                if (decay > 0.1 || t.mode == 2) CHECK_NEAR ("      4 kHz against the middle", rt60 (out.l, 4000) / due, t.share + t.shareMore * tone, t.mode == 2 && tone < 0.5 ? 0.06 : 0.12);
            }
}

TEST ("space", "tail: how dense it is, and how soon")
{
    // Abel and Huang's echo density: the share of samples outside one deviation in 20 ms, against that of Gaussian noise
    // Plate is dense at once, Hall within a tenth of a second or two, and the old one thickens for longer, as its class does.
    double before = 0;
    for (const auto& t : kTails) for (const double size : { 0.0, 0.45, 1.0 })
    {
        const auto out = plateClick (1.5, { placeOf (t), { Decay, 0.7 }, { Size, size }, { PlateTone, 1 } });
        std::size_t first = 0;
        while (std::abs (out.l[first]) < 1e-5f) ++first;
        double reached = -1;
        if (size == 0) before = 0;
        std::cout << "    " << t.name << ", Size " << size << ":";
        for (std::size_t at = 0; at < 57600; at += 48)
        {
            double weights = 0, power = 0, over = 0;
            constexpr std::size_t n = 960;
            const auto* x = out.l.data() + first + at;
            const auto hann = [] (std::size_t i) { return 0.5 - 0.5 * std::cos (2 * std::numbers::pi * (static_cast<double> (i) + 0.5) / n); };
            for (std::size_t i = 0; i < n; ++i) { weights += hann (i); power += hann (i) * static_cast<double> (x[i]) * static_cast<double> (x[i]); }
            const double sigma = std::sqrt (power / weights);
            for (std::size_t i = 0; i < n; ++i) if (std::abs (static_cast<double> (x[i])) > sigma) over += hann (i);
            const double density = over / weights / std::erfc (1 / std::numbers::sqrt2), middle = 1000.0 * static_cast<double> (at + n / 2) / kRate;
            if (at % (t.mode == 2 ? 480 : 1920) == 0 && at < (t.mode == 2 ? 4800u : 19200u)) std::cout << " " << density;
            if (reached < 0 && density >= 1) reached = middle;
        }
        std::cout << " (every " << (t.mode == 2 ? 10 : 40) << " ms)\n";
        CHECK_NEAR ("  ms until it is as dense as noise", reached, t.mode == 2 || t.mode == 5 ? 50 : t.mode == 3 ? 110 + 140 * size : 550, t.mode == 2 || t.mode == 5 ? 50 : t.mode == 3 ? 90 + 60 * size : 450);
        CHECK (t.mode == 5 || reached > before); // a chirp fills its time from the start, and Spring has a test of its own; a larger one takes longer to fill
        before = reached;
        double peak = -200;
        int when = 0;
        for (int ms = 0; ms < 200; ms += 2)
            if (const double now = measure::rmsDb (measure::Signal (out.l).subspan (first + static_cast<std::size_t> (48 * ms), 480)); now > peak) { peak = now; when = ms; }
        std::cout << "      loudest " << when + 5 << " ms after it began\n";
    }
}

TEST ("space", "tail: no tone stands out of the tail")
{
    // The tail's own fall is taken out first. Then the strongest line of the spectrum from 100 Hz to 8 kHz against the mean over a
    // third of an octave. Noise of the same length has such peaks too, and its number stands beside it.
    const auto worst = [] (Buffer x, double at, double seconds, std::size_t n, int parts, double fall, double end = 8000)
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
        for (auto i = static_cast<std::size_t> (100 / per); i < static_cast<std::size_t> (end / per); ++i)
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
    for (const auto& kind : kTails) for (const double size : { 0.0, 0.45, 0.94 })
        for (const double decay : { 0.4, 1.0 })
        {
            const double t = kind.seconds (decay), long_ = std::clamp (0.7 * t, 1.4, 16.0);
            double once = 0, most = 0, more = 0, where = 0;
            for (int k = 0; k < 4; ++k)
            {
                const auto out = plateClick (long_ + 1, { placeOf (kind), { Size, size + 0.02 * k }, { Decay, decay } });
                for (const auto* x : { &out.l, &out.r })
                {
                    const auto a = worst (*x, 0.3, long_, 1 << 16, 1, t, kind.mode == 5 ? 3500 : 8000), b = worst (*x, 0.3, long_, 1 << 15, 8, t, kind.mode == 5 ? 3500 : 8000);
                    once += a.first / 8;
                    more += b.first / 8;
                    if (a.first > most) { most = a.first; where = a.second; }
                }
            }
            std::cout << "    " << kind.name << ", Size " << size << ", " << t << " s: the strongest of eight " << most << " dB at " << where << " Hz; mean of eight pieces of " << long_ << " s " << more << " dB\n";
            CHECK_NEAR ("  one piece of 1.4 s, dB over the smoothed spectrum", once, kind.mode == 5 ? 17 : 10.5, kind.mode >= 4 ? 4 : 1.5);
            // Spring has one loop, with a tone of its own every 17 Hz or so: that is what is metallic about it. None of them may stand out of the others.
            CHECK (kind.mode == 5 ? most < 22 && more < 18 : kind.mode == 4 ? most < 18 && more < 15 : most < 14 && more < 12); // four parts in a ring have fewer tones of their own than sixteen lines: its class rings a little
        }
}

TEST ("space", "tail: wide, and whole in mono")
{
    for (const auto& t : kTails) for (const double decay : { 0.4, 1.0 })
    {
        // A tail that doesn't fall, for long enough to measure a band of 46 Hz: noise that keeps it going
        tkt::Rng rng (6);
        auto x = silence (32);
        for (auto& v : x) v = 0.1f * rng.gaussian();
        const auto out = play (*make (PedalType::Usva, { placeOf (t), { Decay, decay }, kWetPlate }), x);
        const auto l = measure::Signal (out.l).subspan (2 * kRate), r = measure::Signal (out.r).subspan (2 * kRate);
        CHECK_NEAR (std::string (t.name) + ", Decay " + std::to_string (decay) + ": likeness of left and right", measure::correlation (l, r), 0.1, 0.2);
        Buffer mono (l.size());
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (l[i] + r[i]);
        const auto a = measure::thirdOctaves (l, kRate), b = measure::thirdOctaves (r, kRate), m = measure::thirdOctaves (mono, kRate);
        double most = 0, where = 0;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (a[i].hz > 190 && a[i].hz < 6500)
                if (const double loss = 10 * std::log10 ((std::pow (10, a[i].db / 10) + std::pow (10, b[i].db / 10)) / 2) - m[i].db; loss > most) { most = loss; where = a[i].hz; }
        std::cout << "    the most that a third of an octave loses in (left + right) / 2 is at " << where << " Hz\n";
        CHECK_NEAR ("  dB (two sides with nothing in common lose 3.01)", most, 1.5, 1.5);
        const auto click = plateClick (3, { placeOf (t), { Decay, decay } });
        std::cout << "    likeness in the tail of a click: " << measure::correlation (measure::Signal (click.l).subspan (4800, 96000), measure::Signal (click.r).subspan (4800, 96000)) << "\n";
    }
}

TEST ("space", "tail: it moves, and how far the pitch goes")
{
    for (const auto& t : kTails) for (const double decay : { 0.4, 1.0 })
    {
        auto x = sine (1000, 12, 0.1f);
        for (std::size_t i = 2 * kRate; i < x.size(); ++i) x[i] = 0;
        const auto out = play (*make (PedalType::Usva, { placeOf (t), { Decay, decay }, kWetPlate }), x);
        const double from = decay < 1 ? 2.2 : 6;
        const auto p = powers (out.l, from, 1 << 17);
        const double per = static_cast<double> (kRate) / (1 << 17);
        std::vector<double> sum { 0 };
        const auto low = static_cast<std::size_t> (900 / per);
        for (auto i = low; i < static_cast<std::size_t> (1100 / per); ++i) sum.push_back (sum.back() + p[i]);
        const auto at = [&] (double part) { return static_cast<double> (low + static_cast<std::size_t> (std::lower_bound (sum.begin(), sum.end(), part * sum.back()) - sum.begin()) - 1) * per; };
        const double wide = 1200 * std::log2 (at (0.84) / at (0.16)) / 2;
        std::cout << "    " << t.name << ", Decay " << decay << ": a tone of 1000 Hz is at " << at (0.5) << " Hz " << from - 2 << " s after it ended; two thirds of it is within " << wide << " cents either way\n";
        CHECK (std::abs (at (0.5) - 1000) < (t.mode == 5 ? 12 : t.mode == 4 ? 9 : 3) && wide < (t.mode == 5 ? 45 : t.mode == 4 ? 35 : 10)); // a spring stands still: what is left are its own tones next to that one, 17 Hz apart. // 3 Hz are 5 cents. The old one is meant to be a choir
    }
}

TEST ("space", "tail: Size, Tone, Pre-delay and Blend are Room's")
{
    for (const auto& kind : kTails)
    {
    std::cout << "    " << kind.name << "\n";
    const Turn here = placeOf (kind);
    const auto start = [] (const Stereo& s) { std::size_t i = 0; while (std::abs (s.l[i]) < 1e-4f && std::abs (s.r[i]) < 1e-4f) ++i; return 1000.0 * static_cast<double> (i) / kRate; };
    const double none = start (plateClick (1, { here, { Delay, 0 } }));
    for (const double d : { 0.1, 0.5, 1.0 }) CHECK_NEAR ("Pre-delay " + std::to_string (d) + ", ms", start (plateClick (1, { here, { Delay, d } })) - none, 120 * std::pow (d, 1.2), 0.3);
    double was = -99;
    for (const double t : { 0.0, 0.4, 1.0 })
    {
        const auto p = powers (plateClick (1.5, { here, { PlateTone, t } }).l, 0, 1 << 16);
        const double high = around (p, 5000) - around (p, 500);
        std::cout << "    Tone " << t << ": 5 kHz against 500 Hz " << high << " dB\n";
        CHECK (high > was + 3);
        was = high;
    }
    // A larger one takes longer to fill
    double before = 0;
    for (const double s : { 0.0, 0.45, 1.0 })
    {
        const auto out = plateClick (1, { here, { Size, s }, { Delay, 0 }, { Decay, 0.8 } });
        double power = 0, moment = 0;
        for (std::size_t i = 0; i < 2880; ++i) { const double e = static_cast<double> (out.l[i]) * static_cast<double> (out.l[i]); power += e; moment += e * static_cast<double> (i) / 48; }
        std::cout << "    Size " << s << ": the middle of its start is at " << moment / power << " ms, 250 Hz takes " << rt60 (plateClick (12, { here, { Size, s }, { Decay, 0.7 } }).l, 250) << " s\n";
        CHECK (kind.mode != 2 || moment / power > before + 1); // for the halls the test of density shows it
        before = moment / power;
    }
    const auto x = guitar (6);
    CHECK (play (*make (PedalType::Usva, { here, { PlateBlend, 0 } }), x).l == x);
    for (const double b : { 0.25, 0.5, 1.0 })
    {
        const auto wet = [&] (int mode)
        {
            auto out = play (*make (PedalType::Usva, { { 6, static_cast<double> (mode) }, { PlateBlend, b } }), x).l;
            const double dry = std::min (1.0, 2 - 2 * b);
            for (std::size_t i = 0; i < x.size(); ++i) out[i] -= static_cast<float> (dry) * x[i];
            return rmsDb (out);
        };
        CHECK_NEAR ("wet level at Blend " + std::to_string (b) + " against Room, dB", wet (kind.mode) - wet (0), 0, kind.mode >= 4 ? 4 : 2); // the old one and the spring let no highs through
    }
    }
}

//==============================================================================
TEST ("space", "at their defaults they are as loud as the guitar that goes in")
{
    const char* folder = std::getenv ("POLJIN_DI"); // 48 kHz mono recordings of a direct guitar
    std::vector<std::pair<std::string, Buffer>> takes;
    if (folder != nullptr)
        for (const auto& f : std::filesystem::directory_iterator (folder))
            if (f.path().extension() == ".wav") takes.push_back ({ f.path().stem().string(), tkt::readWav (f.path().string()).channels[0] });
    if (takes.empty()) takes.push_back ({ "a string by a formula", guitar (12) });
    std::sort (takes.begin(), takes.end());
    for (const auto& t : places())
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
        CHECK_NEAR (nameOf (t) + ", least dB", low, 0, 1);
        CHECK_NEAR (nameOf (t) + ", most dB", high, 0, 1);
    }
}

TEST ("space", "cost, and rest after the tail")
{
    for (const auto& t : places())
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
        const auto name = nameOf (t);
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
        const auto again = play (*p, x), fresh = play (*make (t, {}), x);
        CHECK_NEAR (name + ", level after waking, dB", rmsDb (again.l) - rmsDb (fresh.l), 0, t.type == PedalType::Revontuli || t.type == PedalType::Tuisku ? 1.5 : 0.5);
    }
}

TEST ("space", "the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    for (const auto& t : places())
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
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (menus ? kPedalSlots : pedalInfo (t.type).numKnobs));
                    const float v = rng.uniform();
                    p->setParam (k, k < kMaxKnobs ? v : menuValue (static_cast<int> (v * static_cast<float> (kMaxModes))));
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
            CHECK_NEAR (nameOf (t) + (menus ? ", knobs and menus" : ", knobs") + ", largest difference", most, 0, menus ? 1e-5 : 0);
        }
    }
}

TEST ("space", "the same sound at every rate")
{
    // The third octaves of the wet sound of one noise, the noise being under 9 kHz at every rate
    std::vector<std::vector<measure::Band>> first (places().size());
    for (const double rate : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        for (std::size_t c = 0; c < places().size(); ++c)
        {
            const auto& t = places()[c];
            auto x = silence (6, rate);
            tkt::Rng rng (2);
            for (int k = 0; k < 600; ++k) ping (x, 0.008 * k, 60 * std::exp2 (7 * static_cast<double> (rng.uniform())), 0.1, rate);
            const auto p = make (t, { { blendOf (t.type), 1 }, { 1, 0.6 } }, rate);
            const auto out = play (*p, x, rate);
            auto bands = measure::thirdOctaves (out.l, rate);
            auto& reference = first[c];
            if (reference.empty()) { reference = bands; continue; }
            double most = 0, where = 0;
            for (std::size_t i = 0; i < std::min (bands.size(), reference.size()); ++i)
                if (bands[i].hz > 75 && bands[i].hz < (t.type == PedalType::Usva && t.mode == 5 ? 4500 : 7000)) // Spring ends at 4 kHz
                    if (const double by = std::abs (bands[i].db - reference[i].db); by > most) { most = by; where = bands[i].hz; }
            std::cout << "    " << nameOf (t) << " at " << rate << " Hz, at " << where << " Hz\n";
            CHECK_NEAR ("  the most a third of an octave differs from 48 kHz, dB", most, 0, 1);
        }
}

TEST ("space", "anything at any time, at every rate: no allocation, no wild number")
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
            for (int done = 0; done < 15 * rate;)
            {
                const int n = static_cast<int> (rng.uniform() * 513);
                const float loud = rng.uniform() < 0.05f ? 15.8f : rng.uniform() < 0.3f ? 1.0f : rng.uniform() < 0.3f ? 0.0f : 0.1f;
                for (std::size_t i = 0; i < 512; ++i) l[i] = clean[i] = loud * rng.bipolar(), r[i] = loud * rng.bipolar();
                if (rng.uniform() < 0.01f) l[0] = std::numeric_limits<float>::quiet_NaN(), r[0] = std::numeric_limits<float>::infinity();
                if (rng.uniform() < 0.01f) clean[0] = std::numeric_limits<float>::quiet_NaN();
                {
                    const AllocationCounter counter;
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (rng.uniform() < 0.1f ? kPedalSlots : kMaxKnobs));
                    p->setParam (k, rng.uniform() < 0.01f ? std::numeric_limits<float>::quiet_NaN() : k < kMaxKnobs ? rng.uniform() : menuValue (static_cast<int> (rng.uniform() * static_cast<float> (kMaxModes))));
                    if (rng.uniform() < 0.05f) { p->setParam (menuIndex (0), menuValue (t.mode)); p->setParam (menuIndex (1), menuValue (t.voice)); } // home again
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
            std::cout << "    " << nameOf (t) << " at " << rate << " Hz: peak " << 20 * std::log10 (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
            CHECK (bad == 0 && allocations == 0 && peak < 40);
        }
}

TEST ("space", "no click while the knobs are swept")
{
    // A tone, because it hides nothing. Each knob goes through its whole range twice a second, in the steps a host makes, and then jumps.
    for (const auto& t : places())
        for (int k = 0; k < pedalInfo (t.type).numKnobs; ++k)
        {
            const auto x = sine (220, 8, 0.15f);
            const auto p = make (t, { { blendOf (t.type), 0.5 } });
            Stereo out { x, x };
            run (*p, out, x, kRate, 64, 120, [&] (std::size_t at)
            {
                const double s = static_cast<double> (at) / kRate;
                if (s >= 2 && s < 5) p->setParam (k, static_cast<float> (0.5 + 0.5 * std::sin (2 * std::numbers::pi * 2 * s)));
                else if (s >= 5 && at % 9600 == 0) p->setParam (k, at / 9600 % 2 == 0 ? 1.0f : 0.0f);
            });
            const auto found = measure::clicks (measure::Signal (out.l).subspan (4800), kRate);
            CHECK_NEAR (nameOf (t) + " " + std::string (pedalInfo (t.type).knobs[static_cast<std::size_t> (k)].name) + ", clicks", static_cast<double> (found.size()), 0, 0);
            for (std::size_t i = 0; i < std::min<std::size_t> (3, found.size()); ++i) std::cout << "      at " << found[i].seconds + 0.1 << " s, " << found[i].stepDb << " dB\n";
        }
    // And the switches, every 700 ms
    for (const auto& t : places())
        for (int m = 0; m < pedalInfo (t.type).numMenus; ++m)
        {
            const auto x = sine (220, 8, 0.15f);
            const auto p = make (t, {});
            Stereo out { x, x };
            int place = 0;
            run (*p, out, x, kRate, 64, 120, [&] (std::size_t at) { if (at > 0 && at % 33600 == 0) p->setParam (menuIndex (m), menuValue (place++ % pedalInfo (t.type).menus[static_cast<std::size_t> (m)].count)); });
            CHECK_NEAR (nameOf (t) + " " + std::string (pedalInfo (t.type).menus[static_cast<std::size_t> (m)].name) + ", clicks", static_cast<double> (measure::clicks (measure::Signal (out.l).subspan (4800), kRate).size()), 0, 0);
        }
}

TEST ("space", "no click when a mode is switched on, wherever the wave is at that moment")
{
    // From the pedal's first mode into each of these, at 16 places of the wave
    for (const auto& t : places())
        for (const bool most : { false, true }) // the defaults, or all that goes round, and the untouched sound out of the way where it goes
        {
            int clicks = 0;
            double worst = -200;
            for (const double rate : { 44100.0, 48000.0 })
                for (const double hz : { 220.0, 1100.0 })
                    for (int phase = 0; phase < 16; ++phase)
                    {
                        const auto cut = static_cast<std::size_t> (0.4 * rate) / 64 * 64;
                        Buffer x (static_cast<std::size_t> (1.2 * rate));
                        for (std::size_t i = 0; i < x.size(); ++i)
                            x[i] = static_cast<float> (0.15 * std::min (1.0, static_cast<double> (i) / (0.01 * rate)) * std::sin (2 * std::numbers::pi * (hz * (static_cast<double> (i) - static_cast<double> (cut)) / rate + phase / 16.0)));
                        const auto p = make (Place { t.type, 0, 0 }, most ? Turns { { t.type == PedalType::Revontuli ? 2 : 1, 0.9 }, { blendOf (t.type), 1 } } : Turns {}, rate);
                        Stereo out { x, x };
                        run (*p, out, x, rate, 64, 120, [&] (std::size_t at) { if (at == cut) { p->setParam (menuIndex (0), menuValue (t.mode)); p->setParam (menuIndex (1), menuValue (t.voice)); } });
                        const auto before = static_cast<std::size_t> (0.3 * rate);
                        for (const auto& c : measure::clicks (measure::Signal (out.l).subspan (before), rate)) { ++clicks; worst = std::max (worst, c.stepDb); }
                    }
            if (clicks > 0) std::cout << "      the largest step " << worst << " dBFS\n";
            CHECK_NEAR (nameOf (t) + (most ? ", most" : ", defaults") + ", clicks at 64 switches", clicks, 0, 0);
        }
}

TEST ("space", "a twin goes on exactly as the first one")
{
    const auto x = guitar (4);
    for (const auto& t : places())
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

TEST ("space", "a slow twin of a long memory plays the same from its first sample")
{
    const auto x = guitar (3);
    for (const auto& t : places())
    {
        const auto a = make (t, { { 1, 0.7 } }, 192000, 64), b = make (t, {}, 192000, 64);
        play (*a, x, 192000);
        auto* slow = dynamic_cast<SlowTwin*> (b.get());
        CHECK (slow != nullptr && slow->startCopyFrom (*a));
        // Step by step, because the one that is copied from has to be a block ahead and no more
        bool same = true;
        for (std::size_t at = 0; at + 64 <= x.size(); at += 64)
        {
            Buffer al (x.begin() + static_cast<std::ptrdiff_t> (at), x.begin() + static_cast<std::ptrdiff_t> (at) + 64), ar = al, bl = al, br = al;
            Context c;
            c.sampleRate = 192000;
            c.clean = x.data() + at;
            a->process (al.data(), ar.data(), 64, c);
            b->process (bl.data(), br.data(), 64, c);
            same = same && al == bl && ar == br;
            if (at == 64 * 400) slow->finishCopy();
        }
        std::cout << "    " << nameOf (t) << (same ? ": the same\n" : ": DIFFERS\n");
        CHECK (same);
    }
}

TEST ("space", "Kaiku: its first voice is Takatalvi's to the last bit at any tempo and rate, and becomes a twin little by little")
{
    const Place clean { PedalType::Kaiku, 0, 0 };
    /** A knob now and then, a tempo that moves or jumps, and a host that stops. Block `k` of what happens. */
    const auto turn = [] (Processor& p, bool own, std::size_t k)
    {
        if (k % 97 != 50) return;
        tkt::Rng rng (k);
        const int knob = static_cast<int> (rng.uniform() * 7);
        const float to = rng.uniform();
        p.setParam (knob < 6 ? knob : own ? menuIndex (0) : 6, knob < 6 ? to : own ? menuValue (to < 0.5f ? 0 : 1) : to < 0.5f ? 0.0f : 1.0f);
    };
    const auto song = [] (const Buffer& x, std::size_t at, std::size_t k, double rate)
    {
        Context c;
        c.sampleRate = rate;
        c.clean = x.data() + at;
        c.bpm = k % 900 < 300 ? 120 + 0.05 * static_cast<double> (k % 300) : k % 900 < 600 ? 93 : 171;
        c.playing = k % 700 < 500;
        c.beat = static_cast<double> (k) * 0.01;
        return c;
    };
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto x = guitar (rate > 50000 ? 5 : 9, rate);
        const auto original = tkt::makePedal (tkt::PedalType::Kaiku);
        const auto own = make (clean, {}, rate, 96), twin = make (clean, {}, rate, 96);
        original->prepare (rate, 96);
        original->reset();
        auto* slow = dynamic_cast<SlowTwin*> (twin.get());
        CHECK (slow != nullptr);
        bool same = true, asTwin = true;
        std::size_t at = 0;
        for (std::size_t k = 0; at + 96 <= x.size(); ++k)
        {
            const std::size_t n = k % 5 == 0 ? 7 : 96; // blocks of any size
            const Buffer in (x.begin() + static_cast<std::ptrdiff_t> (at), x.begin() + static_cast<std::ptrdiff_t> (at + n));
            auto al = in, ar = in, bl = in, br = in, cl = in, cr = in;
            const auto c = song (x, at, k, rate);
            turn (*original, false, k);
            turn (*own, true, k);
            if (k > 1500) turn (*twin, true, k);
            original->process (al.data(), ar.data(), static_cast<int> (n), c);
            own->process (bl.data(), br.data(), static_cast<int> (n), c);
            same = same && al == bl && ar == br;
            if (k > 1500)
            {
                twin->process (cl.data(), cr.data(), static_cast<int> (n), c);
                asTwin = asTwin && al == cl && ar == cr;
            }
            if (k % 1500 == 0 && k > 0) { const AllocationCounter counter; CHECK (slow->startCopyFrom (*own) && counter.count() == 0); }
            if (k % 1500 == 1400) slow->finishCopy();
            at += n;
        }
        std::cout << "    " << rate << " Hz: " << (same ? "the same" : "DIFFERS") << ", its twin " << (asTwin ? "the same" : "DIFFERS") << "\n";
        CHECK (same && asTwin);
        if (rate < 96000) continue;
        // The start of the slow copy against all of it at once, the quickest of twenty
        double begins = 1e9, whole = 1e9;
        const auto seconds = [] (auto&& what) { const auto t = std::chrono::steady_clock::now(); what(); return std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); };
        for (int k = 0; k < 20; ++k)
        {
            begins = std::min (begins, seconds ([&] { slow->startCopyFrom (*own); }));
            slow->finishCopy();
            whole = std::min (whole, seconds ([&] { twin->copyStateFrom (*own); }));
        }
        std::cout << "      a new order costs " << 1e6 * begins << " us at once instead of " << 1e6 * whole << "\n";
        CHECK (begins < 0.1 * whole);
    }
}

TEST ("space", "after reset() or prepare() it is as new, to the last bit")
{
    const auto x = guitar (4);
    for (const auto& t : places())
    {
        const Turns most = t.type == PedalType::Revontuli ? Turns { { 0, 0.9 }, { 1, 1 }, { 2, 0.8 } } : t.type == PedalType::Kaiku ? Turns { { Drift, 1 }, { Repeats, 0.8 }, { EchoBlend, 0.5 } } : Turns { { Decay, 0.9 }, { PlateBlend, 0.5 } };
        const auto p = make (t, most);
        const auto first = play (*p, x);
        for (const bool prepared : { false, true })
        {
            // Something else in between, and everything turned there and back
            for (int k = 0; k < pedalInfo (t.type).numKnobs; ++k) p->setParam (k, 0.77f);
            play (*p, guitar (3, kRate, 0.9f), kRate, 64, 173);
            for (int k = 0; k < pedalInfo (t.type).numKnobs; ++k) p->setParam (k, pedalInfo (t.type).knobs[static_cast<std::size_t> (k)].def);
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
                           Case { PedalType::Usva, { { 6, 3 }, { Decay, 0.6 }, kWetPlate } }, Case { PedalType::Usva, { { 6, 4 }, { Decay, 0.6 }, kWetPlate } }, Case { PedalType::Usva, { { 6, 5 }, { Decay, 0.6 }, kWetPlate } },
                           Case { PedalType::Kaiku, { { 7, 0 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } }, Case { PedalType::Kaiku, { { 7, 1 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } },
                           Case { PedalType::Kaiku, { { 7, 2 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } }, Case { PedalType::Kaiku, { { 7, 3 }, kFree, { Time, 0.5 }, { Repeats, 0.8 }, kNoDuck, kWetEcho } } })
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

//==============================================================================
namespace {

const Turn kWetMotion { 4, 1.0 };

/** The delay of a stretch of sound, in ms, `hop` seconds apart: where noise is most like what went in, between the samples too. */
std::vector<double> delays (const Buffer& in, const Buffer& out, double hop, double longestMs)
{
    std::vector<double> found;
    constexpr std::size_t n = 1024;
    const auto far = static_cast<std::size_t> (0.001 * longestMs * kRate);
    for (std::size_t at = kRate; at + n < in.size(); at += static_cast<std::size_t> (hop * kRate))
    {
        std::vector<double> like (far);
        for (std::size_t k = 0; k < far; ++k)
            for (std::size_t i = 0; i < n; ++i) like[k] += static_cast<double> (out[at + i]) * static_cast<double> (in[at + i - k]);
        const auto k = static_cast<std::size_t> (std::max_element (like.begin() + 1, like.end() - 1) - like.begin());
        const double a = like[k - 1], b = like[k], c = like[std::min (k + 1, far - 1)];
        found.push_back ((static_cast<double> (k) + 0.5 * (a - c) / (a - 2 * b + c)) * 1000 / kRate);
    }
    return found;
}
/** How often a value that swings goes round in a second, from where it passes its middle upwards. */
double turnsOf (const std::vector<double>& x, double hop)
{
    const auto [low, high] = std::minmax_element (x.begin(), x.end());
    const double middle = 0.5 * (*low + *high), edge = 0.15 * (*high - *low);
    double first = -1, last = -1;
    int count = 0;
    bool under = false;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        if (x[i] < middle - edge) under = true;
        else if (under && x[i] > middle)
        {
            under = false;
            last = static_cast<double> (i) * hop;
            if (first < 0) first = last; else ++count;
        }
    }
    return count > 0 ? count / (last - first) : 0;
}
/** Level of one frequency in short stretches, in dB. */
std::vector<double> levels (const Buffer& x, double hz, double hop)
{
    std::vector<double> found;
    const auto n = static_cast<std::size_t> (std::lround (std::max (3 / hz, 0.008) * hz) * kRate / hz);
    for (std::size_t at = kRate; at + n < x.size(); at += static_cast<std::size_t> (hop * kRate))
    {
        std::complex<double> z;
        for (std::size_t i = 0; i < n; ++i) z += static_cast<double> (x[at + i]) * std::polar (1.0, -2 * std::numbers::pi * hz * static_cast<double> (at + i) / kRate);
        found.push_back (20 * std::log10 (2 * std::abs (z) / static_cast<double> (n) + 1e-9));
    }
    return found;
}
double likeness (const std::vector<double>& x, const std::vector<double>& y)
{
    double mx = 0, my = 0, xy = 0, xx = 0, yy = 0;
    for (std::size_t i = 0; i < x.size(); ++i) { mx += x[i] / static_cast<double> (x.size()); my += y[i] / static_cast<double> (x.size()); }
    for (std::size_t i = 0; i < x.size(); ++i) { xy += (x[i] - mx) * (y[i] - my); xx += (x[i] - mx) * (x[i] - mx); yy += (y[i] - my) * (y[i] - my); }
    return xy / std::sqrt (xx * yy + 1e-30);
}
double swing (const std::vector<double>& x) { const auto [a, b] = std::minmax_element (x.begin(), x.end()); return *b - *a; }

/** The likeness of the sides, and the most that a third of an octave between 100 Hz and 8 kHz loses in mono. */
std::pair<double, double> widthOf (const Stereo& out, double from)
{
    const auto l = measure::Signal (out.l).subspan (static_cast<std::size_t> (from * kRate)), r = measure::Signal (out.r).subspan (static_cast<std::size_t> (from * kRate));
    Buffer mono (l.size());
    for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (l[i] + r[i]);
    const auto a = measure::thirdOctaves (l, kRate), b = measure::thirdOctaves (r, kRate), m = measure::thirdOctaves (mono, kRate);
    double most = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].hz > 98 && a[i].hz < 8100) most = std::max (most, 10 * std::log10 ((std::pow (10, a[i].db / 10) + std::pow (10, b[i].db / 10)) / 2) - m[i].db);
    return { measure::correlation (l, r), most };
}

} // namespace

TEST ("space", "tail: the old hall's converters hiss only under a sound, and end the highs at 10 kHz")
{
    for (const float loud : { 0.5f, 0.05f, 0.005f })
    {
        // Between the harmonics of a tone that has gone on for long enough to fill the ring, at Tone 1
        const auto out = play (*make ({ PedalType::Usva, 4, 0 }, { { Decay, 0 }, { PlateTone, 1 }, kWetPlate }), sine (400, 8, loud));
        const auto p = powers (out.l, 4, 1 << 17);
        const double hiss = band (p, 1000, 9000) - band (p, 380, 420);
        std::cout << "    a tone with peaks of " << loud << ": 1 to 9 kHz is " << hiss << " dB against it\n";
        CHECK (hiss < -55 && hiss > -95);
    }
    const auto p = powers (play (*make ({ PedalType::Usva, 4, 0 }, { { PlateTone, 1 }, kWetPlate }), noise (8, 0.05f)).l, 3, 1 << 17);
    std::cout << "    16 kHz against 5 kHz " << around (p, 16000) - around (p, 5000) << " dB\n";
    CHECK (around (p, 16000) - around (p, 5000) < -20);
    CHECK (rmsDb (play (*make ({ PedalType::Usva, 4, 0 }, {}), silence (1)).l) < -199);
}

TEST ("space", "motion: the chorus moves as fast as Speed says and as far as Depth, one side against the other")
{
    const auto x = noise (22, 0.05f);
    for (const double speed : { 0.4, 0.6, 0.8 })
        for (const double depth : { 0.3, 1.0 })
        {
            const auto out = play (*make ({ PedalType::Revontuli, 2, 0 }, { { 0, speed }, { 1, depth }, { 2, 0 }, kWetMotion }), x);
            const auto l = delays (x, out.l, 0.01, 25), r = delays (x, out.r, 0.01, 25);
            const double hz = 0.04 * std::exp2 (7.3 * speed);
            std::cout << "    Speed " << speed << ", Depth " << depth << ": left " << *std::min_element (l.begin(), l.end()) << " to " << *std::max_element (l.begin(), l.end()) << " ms, likeness of the two sides' ways " << likeness (l, r) << "\n";
            CHECK (likeness (l, r) < -0.6);
            CHECK_NEAR ("  turns a second", turnsOf (l, 0.01), hz, 0.12 * hz);
            CHECK (swing (l) > depth && swing (l) < 7 * depth);
        }
    for (const double colour : { 0.0, 0.5, 1.0 })
    {
        const auto out = play (*make ({ PedalType::Revontuli, 2, 0 }, { { 0, 0.5 }, { 1, 0 }, { 2, 0 }, { 3, colour }, kWetMotion }), x);
        const auto l = delays (x, out.l, 0.5, 25);
        CHECK_NEAR ("Color " + std::to_string (colour) + ", Depth 0, delay in ms", l[4], 4.5 * std::exp2 (1.9 * colour), 0.1);
        CHECK (swing (l) < 0.01);
    }
}

TEST ("space", "motion: the lamp hurries up and dawdles down, and throbs")
{
    for (const double speed : { 0.55, 0.7, 0.85, 1.0 })
    {
        // The turned phase of one tone, which goes with the stages' places, and its level
        const double hz = 700, due = 0.04 * std::exp2 (7.3 * speed), hop = 0.004;
        const auto out = play (*make ({ PedalType::Revontuli, 3, 0 }, { { 0, speed }, { 1, 1 }, { 2, 0 }, kWetMotion }), sine (hz, 12, 0.05f));
        std::vector<double> angle;
        constexpr std::size_t n = 480; // 7 periods
        double was = 0, all = 0;
        for (std::size_t at = kRate; at + n < out.l.size(); at += static_cast<std::size_t> (hop * kRate))
        {
            std::complex<double> z;
            for (std::size_t i = 0; i < n; ++i) z += static_cast<double> (out.l[at + i]) * std::polar (1.0, -2 * std::numbers::pi * hz * static_cast<double> (at + i) / kRate);
            const double now = std::arg (z) * 180 / std::numbers::pi;
            all += std::remainder (now - was, 360);
            was = now;
            angle.push_back (all);
        }
        // How long one way takes against the other
        int up = 0, down = 0;
        for (std::size_t i = 1; i < angle.size(); ++i) (angle[i] > angle[i - 1] ? up : down) += 1;
        std::cout << "    Speed " << speed << ": the phase at 700 Hz swings by " << swing (angle) << " degrees, " << 100.0 * std::max (up, down) / (up + down) << " % of the time one way; level swings by " << swing (levels (out.l, hz, hop))
                  << " dB at 700 Hz\n";
        CHECK_NEAR ("  turns a second", turnsOf (angle, hop), due, 0.06 * due);
        CHECK (swing (angle) > 30);
    }
    // Notches of the pedal at Blend 0.5 while the lamp stands still in the middle
    const auto x = noise (12, 0.05f);
    const auto out = play (*make ({ PedalType::Revontuli, 3, 0 }, { { 1, 0 }, { 2, 0 }, { 4, 0.5 } }), x);
    const auto a = measure::thirdOctaves (x, kRate), b = measure::thirdOctaves (out.l, kRate);
    std::cout << "    at rest, third octaves:";
    double least = 0;
    for (std::size_t i = 0; i < a.size(); ++i) if (a[i].hz > 60 && a[i].hz < 12000) { std::cout << " " << std::lround (a[i].hz) << ":" << std::round (10 * (b[i].db - a[i].db)) / 10; least = std::min (least, b[i].db - a[i].db); }
    std::cout << " dB\n";
    CHECK (least < -6);
}

TEST ("space", "motion: horn and drum turn as Speed says, bend the pitch, and take their time to a new speed")
{
    // Bands of noise, because the ways from horn, wall and drum add up and cancel at any single tone
    const double hop = 0.005;
    const auto bandOfNoise = [] (double hz)
    {
        auto x = noise (16, 0.2f);
        tkt::tone::Biquad a, b;
        a.c = b.c = tkt::tone::bilinear (0, 1, 0, 1, 1, 1, hz, kRate);
        for (auto& v : x) v = static_cast<float> (b (a (tkt::tone::D2 (static_cast<double> (v)))).left());
        return x;
    };
    // Level against that of what went in, so that the noise's own ups and downs are out
    const auto levelsOf = [hop] (const Buffer& x, const Buffer& y)
    {
        std::vector<double> found;
        for (double t = 1; t + 0.03 < static_cast<double> (x.size()) / kRate; t += hop) found.push_back (level (y, t, t + 0.03) - level (x, t, t + 0.03));
        return found;
    };
    const auto strongest = [hop] (const std::vector<double>& x)
    {
        double mean = 0, most = 0, where = 0;
        for (const double v : x) mean += v / static_cast<double> (x.size());
        for (double hz = 0.3; hz < 10; hz *= 1.005)
        {
            std::complex<double> z;
            for (std::size_t i = 0; i < x.size(); ++i) z += (x[i] - mean) * std::polar (1.0, -2 * std::numbers::pi * hz * hop * static_cast<double> (i));
            if (std::abs (z) > most) { most = std::abs (z); where = hz; }
        }
        return where;
    };
    const auto high = bandOfNoise (4000), low = bandOfNoise (200);
    for (const double speed : { 0.25, 0.6, 1.0 })
    {
        const double due = 0.4 * std::exp2 (4.1 * speed);
        const Turns turns { { 0, speed }, { 1, 1 }, { 2, 0 }, kWetMotion };
        const auto horn = levelsOf (high, play (*make ({ PedalType::Revontuli, 4, 0 }, turns), high).l), drum = levelsOf (low, play (*make ({ PedalType::Revontuli, 4, 0 }, turns), low).l);
        CHECK_NEAR ("Speed " + std::to_string (speed) + ", horn, turns a second", strongest (horn), due, 0.05 * due);
        CHECK_NEAR ("  drum", strongest (drum), 0.85 * due, 0.05 * due);
        // The Doppler effect: the turning of the phase of 3 kHz where it is loud
        const auto out = play (*make ({ PedalType::Revontuli, 4, 0 }, turns), sine (3000, 16, 0.05f));
        double was = 0;
        std::vector<double> cents;
        for (std::size_t at = kRate; at + 240 < out.l.size(); at += 240)
        {
            std::complex<double> z;
            for (std::size_t i = 0; i < 240; ++i) z += static_cast<double> (out.l[at + i]) * std::polar (1.0, -2 * std::numbers::pi * 3000 * static_cast<double> (at + i) / kRate);
            const double by = std::remainder (std::arg (z) - was, 2 * std::numbers::pi) / (2 * std::numbers::pi * 0.005);
            was = std::arg (z);
            if (at > kRate) cents.push_back (1200 * std::log2 (1 + by / 3000));
        }
        std::sort (cents.begin(), cents.end());
        const auto part = [&] (double p) { return cents[static_cast<std::size_t> (p * static_cast<double> (cents.size() - 1))]; };
        std::cout << "    level swings by " << swing (horn) << " dB around 4 kHz and " << swing (drum) << " dB around 200 Hz; the pitch of 3 kHz is within " << part (0.05) << " and " << part (0.95) << " cents nine tenths of the time\n";
        CHECK (swing (horn) > 4 && swing (drum) > 2);
    }
    // From slow to fast: when the time between two loudest moments says two thirds of the new speed
    for (const bool isHorn : { true, false })
    {
        const auto& x = isHorn ? high : low;
        const auto p = make ({ PedalType::Revontuli, 4, 0 }, { { 0, 0.25 }, { 1, 1 }, { 2, 0 }, kWetMotion });
        Stereo out { x, x };
        run (*p, out, x, kRate, 64, 120, [&] (std::size_t at) { if (at == 3 * kRate) p->setParam (0, 1.0f); });
        const auto heard = levelsOf (x, out.l);
        const double fast = (isHorn ? 1 : 0.85) * 0.4 * std::exp2 (4.1);
        double reached = -1;
        int inARow = 0;
        const std::size_t span = isHorn ? 60 : 100;
        for (std::size_t i = 400; i + span < heard.size() && reached < 0; i += 2)
        {
            // A short stretch, 0.3 or 0.5 s, against the wave of the speed it looks for and those under it
            double most = 0, where = 0;
            for (double hz = 0.5; hz < 8; hz *= 1.05)
            {
                double c = 0, s = 0, cc = 0, ss = 0, mean = 0;
                for (std::size_t k = 0; k < span; ++k) mean += heard[i + k] / static_cast<double> (span);
                for (std::size_t k = 0; k < span; ++k)
                {
                    const double a = 2 * std::numbers::pi * hz * hop * static_cast<double> (k), v = heard[i + k] - mean;
                    c += v * std::cos (a); s += v * std::sin (a); cc += std::cos (a) * std::cos (a); ss += std::sin (a) * std::sin (a);
                }
                if (const double fit = c * c / (cc + 1e-9) + s * s / (ss + 1e-9); fit > most) { most = fit; where = hz; }
            }
            inARow = where > 0.63 * fast && where < 1.2 * fast ? inARow + 1 : 0;
            if (inARow == 10) reached = 1 + static_cast<double> (i - 18 + span / 2) * hop - 3;
        }
        CHECK_NEAR (std::string (isHorn ? "horn" : "drum") + ": seconds from slow to two thirds of fast", reached, isHorn ? 0.5 : 1.8, isHorn ? 0.4 : 0.9);
    }
}

TEST ("space", "motion: wide from one string, and whole in mono")
{
    const auto x = noise (20, 0.05f);
    for (const auto& c : places())
    {
        if (c.type != PedalType::Revontuli) continue;
        for (const double blend : { 0.5, 1.0 })
        {
            const auto [alike, loss] = widthOf (play (*make (c, { { 0, 0.5 }, { 4, blend } }), x), 1);
            std::cout << "    " << nameOf (c) << ", Blend " << blend << ": likeness of left and right " << alike << "\n";
            // At Blend 1 there is nothing in the middle any more, and two sides with nothing in common lose 3 dB by themselves.
            CHECK_NEAR ("  the most a third of an octave loses in mono, dB", loss, 0, blend < 1 ? 3 : 4.5);
            CHECK (alike < 0.97);
        }
    }
}

TEST ("space", "harmonic: lows and highs take turns in time with the song, and the phase between them swings")
{
    const auto of = [] (double hz, double bpm, Turns turns)
    {
        turns.push_back ({ 0, 1 });
        return play (*make ({ PedalType::Tuisku, 3, 0 }, turns), sine (hz, 9, 0.05f), kRate, 64, bpm).l;
    };
    constexpr double hop = 0.005;
    for (const auto& [bpm, speed, beats] : { std::array { 120.0, 3.0 / 12, 0.5 }, std::array { 97.0, 0.5, 0.25 }, std::array { 60.0, 1.0 / 12, 1.0 } })
    {
        const Turns turns { { 1, speed }, { 2, 0 } };
        const auto low = levels (of (100, bpm, turns), 100, hop), high = levels (of (5000, bpm, turns), 5000, hop);
        // Loudness, not dB: the lows at 100 Hz and the highs at 5 kHz against each other
        std::vector<double> a, b;
        for (const double v : low) a.push_back (std::pow (10, v / 20));
        for (std::size_t i = 0; i < high.size() && i < a.size(); ++i) b.push_back (std::pow (10, high[i] / 20));
        a.resize (b.size());
        const double due = bpm / 60 / beats;
        std::cout << "    " << bpm << " bpm, " << beats << " beats, Depth 1: 100 Hz swings by " << swing (low) << " dB, 5 kHz by " << swing (high) << " dB, their likeness " << likeness (a, b) << "\n";
        CHECK (swing (low) > 10 && swing (high) > 10 && likeness (a, b) < -0.85); // 100 Hz is measured over 30 ms, so it comes a little later
        CHECK_NEAR ("  turns a second", turnsOf (a, hop), due, 0.02 * due);
    }
    for (const double depth : { 0.0, 0.4, 0.8 })
    {
        const auto one = [&] (double hz) { return play (*make ({ PedalType::Tuisku, 3, 0 }, { { 0, depth }, { 1, 0.25 }, { 2, 0 } }), sine (hz, 5, 0.05f)).l; };
        std::cout << "    Depth " << depth << ": 100 Hz " << swing (levels (one (100), 100, hop)) << " dB, 5 kHz " << swing (levels (one (5000), 5000, hop)) << " dB\n";
        if (depth == 0) CHECK (swing (levels (one (100), 100, hop)) < 0.05);
    }
    // The phase, at Depth 1
    for (const double hz : { 200.0, 700.0, 2500.0 })
    {
        const auto x = of (hz, 120, { { 1, 0.25 }, { 2, 0 } });
        const auto n = static_cast<std::size_t> (std::lround (std::ceil (0.01 * hz) * kRate / hz));
        double least = 1e9, most = -1e9;
        for (std::size_t at = 2 * kRate; at + n < 6 * kRate; at += 240)
        {
            std::complex<double> z;
            for (std::size_t i = 0; i < n; ++i) z += static_cast<double> (x[at + i]) * std::polar (1.0, -2 * std::numbers::pi * hz * static_cast<double> (at + i) / kRate);
            const double angle = std::remainder (std::arg (z) * 180 / std::numbers::pi + 90, 360); // a sine that goes in is at -90
            least = std::min (least, angle);
            most = std::max (most, angle);
        }
        std::cout << "    phase at " << hz << " Hz: from " << least << " to " << most << " degrees\n";
        if (hz == 700) { CHECK_NEAR ("  all the way, degrees", most - least, 90, 12); }
    }
}

TEST ("space", "motion: no zipper while a knob is swept")
{
    // A host moves a knob in steps, one a block. Steps that are heard lie at the rate of the blocks and its multiples, far over a tone of
    // 220 Hz, where nothing else is: from 5 kHz up, against the tone.
    for (const auto& c : places())
    {
        if (c.type != PedalType::Revontuli && c.type != PedalType::Tuisku) continue;
        std::cout << "    " << nameOf (c) << ":";
        for (int k = 0; k < pedalInfo (c.type).numKnobs; ++k)
        {
            const auto x = sine (220, 4, 0.1f);
            const auto p = make (c, {});
            Stereo out { x, x };
            run (*p, out, x, kRate, 64, 120, [&] (std::size_t at) { p->setParam (k, static_cast<float> (0.5 - 0.5 * std::cos (2 * std::numbers::pi * 2 * static_cast<double> (at) / kRate))); });
            const auto z = powers (out.l, 1, 1 << 17);
            const double over = band (z, 5000, 20000) - band (z, 180, 260);
            std::cout << " " << pedalInfo (c.type).knobs[static_cast<std::size_t> (k)].name << " " << std::round (over);
            CHECK (over < -70);
        }
        std::cout << " dB\n";
    }
}

TEST ("space", "Kaiku: with the quick knob Space it can ring for ever, that is told, and it stays bounded")
{
    // Repeats at 0.75 and what Space adds: 0.15 at its end
    QuickPlan::Amounts amounts {}, quick;
    quick.fill (0.5f);
    const auto of = [&] (float space) { amounts.back() = 0.15f; quick.back() = space; return static_cast<double> (quickValue (0.75f, amounts, quick)); };
    const auto told = [] (int voice, double repeats)
    {
        std::array<float, static_cast<std::size_t> (kPedalSlots)> set {};
        for (int k = 0; k < pedalInfo (PedalType::Kaiku).numKnobs; ++k) set[static_cast<std::size_t> (k)] = pedalInfo (PedalType::Kaiku).knobs[static_cast<std::size_t> (k)].def;
        set[Repeats] = static_cast<float> (repeats);
        set[static_cast<std::size_t> (menuIndex (1))] = menuValue (voice);
        return tailSeconds (PedalType::Kaiku, set);
    };
    for (int voice = 0; voice < 4; ++voice)
    {
        const bool never = std::isinf (told (voice, of (1)));
        CHECK (never == (voice > 0));
        CHECK (! std::isinf (told (voice, of (0.5f))));
        for (const double repeats : { of (1), 1.0 })
        {
            // Hot noise for 3 s, and then nothing for a minute
            auto x = noise (3, 1.0f);
            x.resize (static_cast<std::size_t> (63 * kRate));
            const auto out = play (*make (PedalType::Kaiku, { { 7, static_cast<double> (voice) }, kFree, { Time, 0.6 }, { Repeats, repeats }, { Tone, 1 }, kNoDuck, kWetEcho }), x);
            float most = 0, late = 0;
            for (std::size_t i = 0; i < x.size(); ++i) { const float v = std::max (std::abs (out.l[i]), std::abs (out.r[i])); most = std::max (most, v); if (i > x.size() / 2) late = std::max (late, v); }
            const double then = level (out.l, 58, 63), before = level (out.l, 28, 33);
            std::cout << "    voice " << voice << ", Repeats " << repeats << ": told " << told (voice, repeats) << " s; 25 to 30 s after the sound " << before << " dBFS, 55 to 60 s after it " << then << "; the highest peak " << most << ", in the second half " << late << "\n";
            CHECK (std::isfinite (most) && most < 8 && late < 4);
            if (voice > 0 && repeats == 1) CHECK (then > -40);
        }
    }
}

TEST ("space", "spring: the first echo comes after 30 to 45 ms, lows first, every time round the chirp is longer, and it ends at 4 kHz")
{
    const auto clickAt = [] (double size, double rate) { return plateClick (1, { { 6, 5 }, { Size, size }, { Decay, 0.4 }, { PlateTone, 1 }, { Delay, 0 } }, rate); };
    /** When each piece of 1 ms of a band is, dB. */
    const auto band = [] (const Stereo& x, double hz, double rate)
    {
        tkt::tone::Biquad a, b;
        a.c = b.c = tkt::tone::bilinear (0, 1 / 3.0, 0, 1, 1 / 3.0, 1, hz, rate);
        std::vector<double> e (static_cast<std::size_t> (1000.0 * static_cast<double> (x.l.size()) / rate) + 1);
        for (std::size_t i = 0; i < x.l.size(); ++i)
        {
            const double y = b (a (tkt::tone::D2 (0.5 * (static_cast<double> (x.l[i]) + static_cast<double> (x.r[i]))))).left(); // the middle has no smear in it
            e[static_cast<std::size_t> (1000.0 * static_cast<double> (i) / rate)] += y * y;
        }
        return e;
    };
    const auto middle = [] (const std::vector<double>& e, double from, double to)
    {
        double sum = 1e-30, at = 0;
        for (auto i = static_cast<std::size_t> (from); i < static_cast<std::size_t> (to); ++i) { sum += e[i]; at += e[i] * (static_cast<double> (i) + 0.5); }
        return at / sum;
    };
    double before = 0;
    for (const double rate : { 48000.0, 44100.0, 192000.0 })
        for (const double size : { 0.0, 0.45, 1.0 })
        {
            const auto x = clickAt (size, rate);
            // How late the first one is in each band. The next one is some 60 ms after it.
            std::vector<double> late;
            std::cout << "    " << rate << " Hz, Size " << size << ", the first echo:";
            for (const double hz : { 500.0, 1000.0, 2000.0, 3000.0, 3700.0 })
            {
                const auto e = band (x, hz, rate);
                std::size_t begins = 0;
                const double most = *std::max_element (e.begin(), e.begin() + 100);
                while (e[begins] < 0.05 * most) ++begins;
                late.push_back (middle (e, static_cast<double> (begins), static_cast<double> (begins) + 32));
                std::cout << " " << hz << " Hz " << late.back() << " ms,";
            }
            std::cout << "\n";
            CHECK (late[0] > 30 && late[0] < 48);
            for (std::size_t i = 2; i < late.size(); ++i) CHECK (late[i] > late[i - 1] + 1);
            CHECK (late.back() - late[0] > 12 && late.back() - late[0] < 40);
            if (rate == 48000) { CHECK (late[0] > before + 3); before = late[0]; }
        }
    // The end of the band
    const auto p = powers (clickAt (0.45, kRate).l, 0, 1 << 15);
    std::cout << "    against 1 kHz: 3 kHz " << around (p, 3000) - around (p, 1000) << " dB, 7 kHz " << around (p, 7000) - around (p, 1000) << " dB, 100 Hz " << around (p, 100) - around (p, 1000) << " dB\n";
    CHECK (around (p, 7000) - around (p, 1000) < -30);
    // One tone that ends in short pieces: each time round, 3 kHz falls further behind 500 Hz
    const auto pings = [] (double hz)
    {
        auto x = silence (0.6);
        ping (x, 0.05, hz, 0.5);
        return play (*make (PedalType::Usva, { { 6, 5 }, { Size, 1 }, { Decay, 0.8 }, { PlateTone, 1 }, { Delay, 0 }, kWetPlate }), x);
    };
    const auto low = band (pings (700), 700, kRate), high = band (pings (3000), 3000, kRate);
    const auto peakIn = [] (const std::vector<double>& e, std::size_t from, std::size_t to) { return static_cast<double> (std::max_element (e.begin() + static_cast<std::ptrdiff_t> (from), e.begin() + static_cast<std::ptrdiff_t> (to)) - e.begin()); };
    const double l1 = peakIn (low, 60, 110), h1 = peakIn (high, 60, 120), l2 = peakIn (low, static_cast<std::size_t> (l1) + 35, static_cast<std::size_t> (l1) + 80), h2 = peakIn (high, static_cast<std::size_t> (h1) + 35, static_cast<std::size_t> (h1) + 90);
    std::cout << "    3 kHz comes " << h1 - l1 << " ms after 700 Hz, and once round later " << h2 - l2 << " ms after it\n";
    CHECK (h1 - l1 > 4 && h2 - l2 > 1.4 * (h1 - l1));
}
