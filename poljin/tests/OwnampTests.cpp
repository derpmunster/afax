// Own amp: the user's capture. The captures here are made here, of random numbers or of an echo that is known.
#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "engine/BoardFile.h"
#include "engine/Engine.h"
#include "ownamp/CaptureData.h"
#include "ownamp/OwnAmp.h"
#include <tkt/DenormalGuard.h>
#include <chrono>
#include <complex>
#include <cstring>
#include <iostream>
#include <numbers>
#include <sstream>
#include <thread>

using namespace poljin;
using namespace testtools;

namespace {

std::string list (const std::vector<double>& x)
{
    std::ostringstream s;
    s.precision (9);
    s << '[';
    for (std::size_t i = 0; i < x.size(); ++i) s << (i > 0 ? "," : "") << x[i];
    return s.str() + "]";
}

std::string capture (const std::string& architecture, const std::string& config, const std::vector<double>& weights, const std::string& rest = ",\"sample_rate\":48000", const std::string& version = "0.5.4")
{
    return "{\"version\":\"" + version + "\",\"architecture\":\"" + architecture + "\",\"config\":" + config + ",\"weights\":" + list (weights) + rest + "}";
}

std::vector<double> numbers (int count, double size, std::uint32_t seed = 1)
{
    tkt::Rng rng (seed);
    std::vector<double> out;
    for (int i = 0; i < count; ++i) out.push_back (size * static_cast<double> (rng.bipolar()));
    return out;
}

std::string linear (const std::vector<double>& taps, const std::string& rest = ",\"sample_rate\":48000")
{
    return capture ("Linear", "{\"receptive_field\":" + std::to_string (taps.size()) + ",\"bias\":false}", taps, rest);
}

std::string lstm (int layers, int hidden, const std::string& rest = ",\"sample_rate\":48000")
{
    int count = hidden + 1;
    for (int i = 0; i < layers; ++i) count += 4 * hidden * ((i == 0 ? 1 : hidden) + hidden) + 6 * hidden;
    return capture ("LSTM", "{\"input_size\":1,\"hidden_size\":" + std::to_string (hidden) + ",\"num_layers\":" + std::to_string (layers) + "}", numbers (count, 0.5), rest);
}

/** Two arrays as the usual captures have them, `channels` wide and half as wide. The 16 wide one has 13802 weights, as is well known. */
std::string waveNet (int channels, const std::string& rest = ",\"sample_rate\":48000", bool gated = false, int longest = 512)
{
    const int half = channels / 2;
    std::string dilations;
    int layers = 0;
    for (int d = 1; d <= longest; d *= 2, ++layers) dilations += (d > 1 ? "," : "") + std::to_string (d);
    const auto array = [&] (int in, int ch, int head, bool bias)
    {
        return "{\"input_size\":" + std::to_string (in) + ",\"condition_size\":1,\"head_size\":" + std::to_string (head) + ",\"channels\":" + std::to_string (ch) + ",\"kernel_size\":3,\"dilations\":[" + dilations
             + "],\"activation\":\"Tanh\",\"gated\":" + (gated ? "true" : "false") + ",\"head_bias\":" + (bias ? "true" : "false") + "}";
    };
    const auto count = [&] (int in, int ch, int head, bool bias)
    {
        const int inside = gated ? 2 * ch : ch;
        return in * ch + layers * (3 * ch * inside + inside + inside + ch * ch + ch) + ch * head + (bias ? head : 0);
    };
    auto weights = numbers (count (1, channels, half, false) + count (channels, half, 1, true), 0.35);
    weights.push_back (0.02);
    return capture ("WaveNet", "{\"layers\":[" + array (1, channels, half, false) + "," + array (channels, half, 1, true) + "],\"head\":null,\"head_scale\":0.02}", weights, rest);
}

/** The newer way to write it, with all that may be in it. */
std::string newerWaveNet (int layers = 6)
{
    const int channels = 6, inner = 4, toHead = 3;
    std::string dilations, activations, gates, seconds;
    for (int i = 0; i < layers; ++i)
    {
        dilations += (i > 0 ? "," : "") + std::to_string (1 << i);
        activations += std::string (i > 0 ? "," : "") + (i % 2 == 0 ? "{\"type\":\"LeakyReLU\",\"negative_slope\":0.1}" : "\"Softsign\"");
        gates += std::string (i > 0 ? "," : "") + (i % 3 == 0 ? "\"gated\"" : i % 3 == 1 ? "\"blended\"" : "\"none\"");
        seconds += std::string (i > 0 ? "," : "") + (i % 3 == 2 ? "null" : "\"Sigmoid\"");
    }
    int count = channels + toHead * 5 + 1 + 1;
    for (int i = 0; i < layers; ++i)
    {
        const int inside = i % 3 == 2 ? inner : 2 * inner;
        count += channels / 2 * (inside / 2) * 2 * 4 + inside + inside + inner * channels + channels + inner * toHead + toHead;
    }
    auto weights = numbers (count - 1, 0.35);
    weights.push_back (0.1);
    return capture ("WaveNet", "{\"layers\":[{\"input_size\":1,\"condition_size\":1,\"channels\":6,\"bottleneck\":4,\"kernel_size\":4,\"groups_input\":2,\"dilations\":[" + dilations + "],\"activation\":[" + activations
                    + "],\"gating_mode\":[" + gates + "],\"secondary_activation\":[" + seconds + "],\"layer1x1\":{\"active\":true,\"groups\":1},\"head1x1\":{\"active\":true,\"out_channels\":3,\"groups\":1},"
                      "\"head\":{\"out_channels\":1,\"kernel_size\":5,\"bias\":true}}],\"head_scale\":0.1}", weights, ",\"sample_rate\":48000", "0.6.1");
}

std::shared_ptr<const Capture> read (const std::string& text)
{
    std::string why;
    auto c = readCapture (text, why);
    if (c == nullptr) throw std::runtime_error (why);
    return c;
}

std::unique_ptr<OwnAmp> ampOf (const std::string& text, double rate = 48000, int late = 20)
{
    auto a = makeOwnAmp (read (text));
    a->setLate (late);
    a->prepare (rate, 512);
    a->reset();
    return a;
}

Buffer through (tkt::Processor& p, const Buffer& in, int block = 128, double rate = 48000)
{
    Buffer l = in, r = in;
    tkt::Context c;
    c.sampleRate = rate;
    for (std::size_t at = 0; at < in.size(); at += static_cast<std::size_t> (block))
    {
        c.clean = in.data() + at;
        p.process (l.data() + at, r.data() + at, static_cast<int> (std::min (in.size() - at, static_cast<std::size_t> (block))), c);
    }
    return l;
}

/** The part of a tone at `hz`, over the last three quarters. */
std::complex<double> part (const Buffer& x, double hz, double rate)
{
    std::complex<double> sum;
    double area = 0;
    const std::size_t from = x.size() / 4, n = x.size() - from;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n));
        sum += w * static_cast<double> (x[from + i]) * std::polar (1.0, -2 * std::numbers::pi * hz * static_cast<double> (from + i) / rate);
        area += w;
    }
    return 2.0 * sum / area;
}

Buffer tone (double hz, double rate, double level = 0.2, double seconds = 0.5)
{
    Buffer x (static_cast<std::size_t> (seconds * rate));
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float> (level * std::sin (2 * std::numbers::pi * hz * static_cast<double> (i) / rate));
    return x;
}

double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
double apart (const Buffer& a, const Buffer& b)
{
    double most = 0;
    for (std::size_t i = 0; i < std::min (a.size(), b.size()); ++i) most = std::max (most, std::abs (static_cast<double> (a[i]) - static_cast<double> (b[i])));
    return most;
}
double peak (const Buffer& a) { return apart (a, Buffer (a.size())); }

void turnToOwn (Engine& e) { e.setParam (ParamId::AmpModel, static_cast<float> (kOwnAmpPlace)); }

} // namespace

TEST ("ownamp", "in the middle of its knobs it is the capture alone, on time, at every sample rate")
{
    // How late the other amps are at each rate, and how much later a capture made at another rate may be.
    for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (const double made : { 44100.0, 48000.0, 96000.0 })
        {
            const auto other = makeAmp (AmpKind::AmericanClean);
            other->prepare (rate, 512);
            const int late = other->latencySamples();
            const auto a = ampOf (linear ({ 0.5 }, ",\"sample_rate\":" + std::to_string (static_cast<int> (made))), rate, late);
            const auto gain = read (linear ({ 0.5 }, ",\"sample_rate\":" + std::to_string (static_cast<int> (made))))->gain * 0.5;
            const double low = std::min (rate, made);
            double worst = 0, later = 0;
            for (const double hz : { 100.0, 1000.0, 5000.0, 10000.0, 0.36 * low })
            {
                const auto x = tone (hz, rate);
                const auto y = part (through (*a, x, 128, rate), hz, rate) / part (x, hz, rate);
                if (hz <= 0.35 * low) worst = std::max (worst, std::abs (db (std::abs (y) / gain)));
                if (hz == 1000.0) later = -std::arg (y * std::polar (1.0, 2 * std::numbers::pi * hz * late / rate)) / (2 * std::numbers::pi * hz) * rate;
            }
            std::cout << "    host " << rate << ", capture " << made << ": due after " << late << " samples, " << later << " later than that (it says " << a->extraLate() << "), up to 10 kHz within " << worst << " dB\n";
            CHECK (worst < 0.12);
            CHECK (std::abs (later - a->extraLate()) / rate < 1.5e-6);
            CHECK (a->latencySamples() == late && a->extraLate() / rate < 0.00010);
            if (rate <= 96000 || made == rate) CHECK (a->extraLate() < 0.01);
        }
}

TEST ("ownamp", "another sample rate brings no tones of its own")
{
    for (const auto& [rate, made] : { std::pair { 44100.0, 48000 }, std::pair { 48000.0, 44100 }, std::pair { 96000.0, 48000 }, std::pair { 48000.0, 96000 }, std::pair { 47999.0, 48000 } })
    {
        const auto a = ampOf (linear ({ 0.5 }, ",\"sample_rate\":" + std::to_string (made)), rate);
        double worst = -200;
        for (const double hz : { 997.0, 5003.0, 12007.0, 16001.0 })
        {
            const auto y = through (*a, tone (hz, rate, 0.2, 1.0), 128, rate);
            // What is left without the tone.
            const auto p = part (y, hz, rate);
            double rest = 0, all = 0;
            for (std::size_t i = y.size() / 4; i < y.size(); ++i)
            {
                const double t = (p * std::polar (1.0, 2 * std::numbers::pi * hz * static_cast<double> (i) / rate)).real();
                rest += (static_cast<double> (y[i]) - t) * (static_cast<double> (y[i]) - t);
                all += t * t;
            }
            worst = std::max (worst, 10 * std::log10 (rest / all));
        }
        std::cout << "    host " << rate << ", capture " << made << ": the rest is " << worst << " dB under the tone\n";
        CHECK (worst < -65);
    }
}

TEST ("ownamp", "every kind plays without allocating, the same in blocks of any size, and is quiet after reset and rinse")
{
    const auto x = guitar (1.5);
    for (const auto& [name, text] : { std::pair<std::string, std::string> { "Linear", linear (numbers (3000, 0.05)) }, { "LSTM", lstm (2, 12) }, { "WaveNet", waveNet (8) }, { "gated WaveNet", waveNet (4, ",\"sample_rate\":44100", true) },
                                      { "newer WaveNet", newerWaveNet() } })
    {
        const auto capture = read (text);
        const auto fresh = [&] { auto a = makeOwnAmp (capture); a->setLate (20); a->prepare (48000, 512); return a; };
        const auto a = fresh(), b = fresh(), c = fresh();
        CHECK (a->works());
        const auto whole = through (*a, x, 512);
        Buffer ones;
        {
            ones = x;
            Buffer r = x;
            const AllocationCounter counter;
            tkt::Context k;
            tkt::Rng rng (5);
            for (std::size_t at = 0; at < x.size();)
            {
                const int n = std::min (static_cast<int> (x.size() - at), 1 + static_cast<int> (rng.uniform() * 90));
                k.clean = x.data() + at;
                if (rng.uniform() < 0.1f) b->setParam (AmpSag, rng.uniform());
                b->process (ones.data() + at, r.data() + at, n, k);
                at += static_cast<std::size_t> (n);
            }
            a->reset();
            while (! a->rinse (100)) {}
            CHECK (counter.count() == 0);
        }
        const auto again = through (*a, x, 512);
        const auto still = through (*c, Buffer (48000), 100);
        std::cout << "    " << name << ": peak " << peak (whole) << ", in other blocks " << db (apart (whole, ones) / peak (whole)) << " dB apart, after a rinse " << db (apart (whole, again) / peak (whole)) << " dB, out of silence comes " << db (peak (still)) << " dBFS\n";
        CHECK (peak (whole) > 0.02 && apart (whole, ones) < 3e-5 * peak (whole) && apart (whole, again) < 3e-3 * peak (whole));
        CHECK (peak (still) < 1e-3);
    }
}

TEST ("ownamp", "it stands level with the other amps, whatever its file says of itself")
{
    const auto x = testGuitar (3, 48000);
    double least = 100, most = -100;
    for (int i = 0; i < kNumAmps; ++i)
    {
        if (! ampTable()[static_cast<std::size_t> (i)].ready) continue;
        const auto a = makeAmp (static_cast<AmpKind> (i));
        for (int k = 0; k < kNumAmpKnobs; ++k) a->setParam (k, 0.5f);
        a->prepare (48000, 512);
        const auto y = through (*a, x);
        const double level = speakerLevel (y.data(), y.size(), 48000);
        std::cout << "    " << ampTable()[static_cast<std::size_t> (i)].name << ": " << level << " dB\n";
        least = std::min (least, level);
        most = std::max (most, level);
    }
    for (const auto& [what, text] : { std::pair<std::string, std::string> { "far too quiet", linear ({ 0.001 }) }, { "far too loud", linear ({ 100 }) }, { "says nothing", waveNet (8) }, { "says something wild", waveNet (8, ",\"metadata\":{\"loudness\":-90.0},\"sample_rate\":48000") },
                                      { "says nonsense", waveNet (8, ",\"metadata\":{\"loudness\":\"loud\"}") }, { "says what is so", linear ({ 0.1 }, ",\"metadata\":{\"loudness\":-37.0}") }, { "LSTM", lstm (1, 16) } })
    {
        const auto a = ampOf (text);
        const auto y = through (*a, x);
        const double level = speakerLevel (y.data(), y.size(), 48000);
        std::cout << "    a capture that is or " << what << ": " << level << " dB\n";
        CHECK (level > least - 1 && level < most + 1);
    }
}

TEST ("ownamp", "Gain and Master are trims, the other knobs a tone stack, and Sag does nothing")
{
    const auto at = [] (int knob, float v, double hz)
    {
        const auto a = ampOf (linear ({ 0.5 }));
        if (knob >= 0) a->setParam (knob, v);
        const auto x = tone (hz, 48000);
        return db (std::abs (part (through (*a, x), hz, 48000)));
    };
    for (const auto& [knob, name, hz, range] : { std::tuple { AmpGain, "Gain", 1000.0, 20.0 }, std::tuple { AmpMaster, "Master", 1000.0, 15.0 }, std::tuple { AmpBass, "Bass", 60.0, 11.0 }, std::tuple { AmpMiddle, "Middle", 650.0, 10.0 },
                                                 std::tuple { AmpTreble, "Treble", 9000.0, 11.0 }, std::tuple { AmpPresence, "Presence", 14000.0, 9.0 }, std::tuple { AmpSag, "Sag", 1000.0, 0.0 } })
    {
        CHECK_NEAR (name + std::string (" up, dB"), at (knob, 1, hz) - at (-1, 0, hz), range, 1.6);
        CHECK_NEAR (name + std::string (" down, dB"), at (knob, 0, hz) - at (-1, 0, hz), -range, 2.0);
    }
    // Turned while it plays, it makes no steps.
    const auto a = ampOf (linear ({ 0.5 }));
    auto x = tone (200, 48000, 0.2, 1);
    Buffer r = x;
    double steepest = 0, before = 0;
    for (std::size_t i = 0; i < x.size(); i += 100)
    {
        for (int k = 0; k < kNumAmpKnobs; ++k) a->setParam (k, i / 4800 % 2 == 0 ? 0.5f : 0.6f);
        a->process (x.data() + i, r.data() + i, 100, {});
    }
    for (const float v : x) steepest = std::max (steepest, std::abs (static_cast<double> (v) - std::exchange (before, static_cast<double> (v))));
    std::cout << "    steepest step of a tone of " << peak (x) << " while all knobs jump: " << steepest << "\n";
    CHECK (steepest < 0.08 * peak (x));
}

TEST ("ownamp", "a file that is broken, huge or made to do harm is refused in words, quickly, and never crashes")
{
    const auto good = waveNet (4), small = lstm (1, 4);
    const auto with = [] (std::string s, const std::string& from, const std::string& to) { const auto at = s.find (from); if (at == std::string::npos) throw std::runtime_error (from); return s.replace (at, from.size(), to); };
    const std::vector<std::pair<std::string, std::string>> bad {
        { "empty", "" }, { "text", "hello" }, { "zeros", std::string (5000, '\0') }, { "cut off", good.substr (0, good.size() / 2) }, { "an array", "[1,2,3]" },
        { "too large", std::string (kLargestCapture + 1, ' ') }, { "nested without end", std::string (3000000, '[') }, { "nested objects", [] { std::string s; for (int i = 0; i < 200000; ++i) s += "{\"a\":"; return s; }() },
        { "one weight too few", with (good, "\"weights\":[", "\"weights\":[],\"other\":[") }, { "one too many", with (small, "\"weights\":[", "\"weights\":[1,") },
        { "a word as a weight", with (small, "\"weights\":[", "\"weights\":[\"x\",") }, { "an endless weight", with (linear ({ 0.5 }), "0.5]", "1e999]") }, { "a giant weight", with (linear ({ 0.5 }), "0.5]", "1e30]") },
        { "newer", with (good, "0.5.4", "0.9.0") }, { "older", with (good, "0.5.4", "0.4.0") }, { "no version", with (good, "version", "verzion") }, { "another kind", with (good, "WaveNet", "ConvNet") }, { "an unknown kind", with (good, "WaveNet", "Magic") },
        { "millions of channels", with (good, "\"channels\":4", "\"channels\":4000000") }, { "no channels", with (good, "\"channels\":4", "\"channels\":0") }, { "less than none", with (good, "\"channels\":4", "\"channels\":-4") },
        { "half a channel", with (good, "\"channels\":4", "\"channels\":4.5") }, { "arrays that don't fit", with (good, "\"channels\":4", "\"channels\":5") }, { "a huge kernel", with (good, "\"kernel_size\":3", "\"kernel_size\":2000000000") },
        { "overflowing", with (good, "\"kernel_size\":3", "\"kernel_size\":18446744073709551615") }, { "a huge dilation", with (good, "[1,2,", "[1,2000000000,") }, { "no dilation", with (good, "[1,2,", "[0,2,") }, { "an unknown bend", with (good, "Tanh", "Bend") },
        { "a huge memory", with (small, "\"hidden_size\":4", "\"hidden_size\":100000") }, { "many layers", with (small, "\"num_layers\":1", "\"num_layers\":100000") }, { "a long echo", linear (numbers (100000, 0.1)) },
        { "a strange rate", linear ({ 0.5 }, ",\"sample_rate\":1e300") }, { "no rate at all", linear ({ 0.5 }, ",\"sample_rate\":0") }, { "a word as a rate", linear ({ 0.5 }, ",\"sample_rate\":\"fast\"") }, { "silent", linear ({ 0.0, 0.0 }) },
        { "more than one can play", waveNet (64) }, { "a container of nothing", "{\"version\":\"0.7.0\",\"architecture\":\"SlimmableContainer\",\"config\":{\"submodels\":[]},\"weights\":[]}" } };
    for (const auto& [what, text] : bad)
    {
        std::string why;
        const auto began = std::chrono::steady_clock::now();
        const auto c = readCapture (text, why);
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count();
        CHECK (c == nullptr && why.size() > 10 && why.back() == '.' && seconds < 1.0);
        if (c != nullptr) std::cout << "    " << what << " was taken\n";
        else std::cout << "    " << what << ": " << why << "\n";
    }

    // Anything at all: a good file with a few bytes changed either plays or is refused.
    tkt::Rng rng (11);
    const std::vector<std::string> seeds { waveNet (2, ",\"sample_rate\":48000", false, 4), lstm (1, 2), linear ({ 0.5, 0.25 }), newerWaveNet (2) };
    int taken = 0, refused = 0;
    constexpr std::string_view bytes = "0123456789-.,:[]{}\"etnfa";
    for (int i = 0; i < 4000; ++i)
    {
        auto text = seeds[static_cast<std::size_t> (i) % seeds.size()];
        const auto head = std::min (text.size(), text.find ("\"weights\"") + 40);
        for (int k = 0; k < 1 + i % 3; ++k)
        {
            const auto at = static_cast<std::size_t> (rng.uniform() * static_cast<float> (head - 1));
            const char c = bytes[static_cast<std::size_t> (rng.uniform() * static_cast<float> (bytes.size() - 1))];
            if (rng.uniform() < 0.2f) text.erase (at, 1); else if (rng.uniform() < 0.3f) text.insert (at, 1, c); else text[at] = c;
        }
        std::string why;
        if (const auto c = readCapture (text, why))
        {
            ++taken;
            const auto a = makeOwnAmp (c);
            a->setLate (20);
            a->prepare (48000, 128);
            const auto y = through (*a, Buffer (2000, 0.3f));
            CHECK (std::all_of (y.begin(), y.end(), [] (float v) { return std::isfinite (v); }));
        }
        else { ++refused; CHECK (! why.empty()); }
    }
    std::cout << "    of 4000 damaged ones " << taken << " still play and " << refused << " are refused\n";
}

TEST ("ownamp", "a container gives its largest model, and what a number of the shape says is counted right")
{
    const auto inner = [] (const std::string& s) { return s; };
    const auto box = "{\"version\":\"0.7.0\",\"architecture\":\"SlimmableContainer\",\"config\":{\"submodels\":[{\"max_value\":0.5,\"model\":" + inner (linear ({ 0.1 })) + "},{\"max_value\":1.0,\"model\":" + inner (linear ({ 0.2, 0.1, 0.3 })) + "}]},\"weights\":[],\"sample_rate\":48000}";
    CHECK (read (box)->memory == 4);
    CHECK (read (waveNet (16))->memory == 4093);
}

TEST ("ownamp", "in the engine: it stands in until it is loaded, comes and goes without a click, and never waits or allocates")
{
    CHECK (menuCount (ParamId::AmpModel) == kNumAmps + 1 && menuName (ParamId::AmpModel, kOwnAmpPlace) == "Own amp" && menuReady (ParamId::AmpModel, kOwnAmpPlace));
    std::string why;
    CHECK (! parseBoardFile ("poljin board 1\nname = A\ncategory = B\nboard = |\namp_model = 7\n", why));
    CHECK (parseBoardFile ("poljin board 1\nname = A\ncategory = B\nboard = |\namp_model = 7\n", why, true).has_value());

    const auto x = guitar (3);
    const auto play_ = [&] (bool own, std::shared_ptr<const Capture> c)
    {
        Engine e;
        e.setBoard (board ("|"));
        e.prepare (48000, 256);
        if (own) turnToOwn (e);
        if (c != nullptr) CHECK (e.setOwnAmp (c));
        e.reset();
        return testtools::play (e, x).l;
    };
    const auto c = read (waveNet (8)), other = read (lstm (1, 8));
    const auto clean = play_ (false, nullptr), nothing = play_ (true, nullptr), loaded = play_ (true, c);
    CHECK (apart (clean, nothing) == 0 && apart (clean, loaded) > 0.01);
    std::cout << "    with the clean amp " << rmsDb (clean) << " dB, with the capture " << rmsDb (loaded) << " dB\n";

    // While it plays: loaded, replaced, taken away, chosen and left, and a whole board on top.
    Engine e;
    e.setBoard (board ("| kaiku.1"));
    e.prepare (48000, 256);
    turnToOwn (e);
    e.reset();
    const auto was = e.latencySamples();
    Stereo out { x, x };
    int allocated = 0, step = 0;
    double slowest = 0;
    Settings plain;
    plain.params[static_cast<std::size_t> (ParamId::AmpModel)] = 2;
    for (std::size_t at = 0; at + 256 <= x.size(); at += 256)
    {
        if (at % (256 * 24) == 256 * 20)
            switch (step++ % 8)
            {
                case 0: e.setOwnAmp (c); break;
                case 1: e.setOwnAmp (other); break;
                case 2: e.setParam (ParamId::AmpModel, 1); break;
                case 3: turnToOwn (e); break;
                case 4: e.setOwnAmp (nullptr); break;
                case 5: e.setOwnAmp (c); e.setOwnAmp (other); e.setOwnAmp (c); break;
                case 6: e.load (board ("paine.1 |"), std::nullopt, plain); break;
                default: turnToOwn (e); e.setParam (ParamId::AmpGain, 0.7f); break;
            }
        const AllocationCounter counter;
        const auto began = std::chrono::steady_clock::now();
        e.process (out.l.data() + at, out.r.data() + at, 256, { 120, 0, true });
        slowest = std::max (slowest, std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count());
        allocated += counter.count();
        if (at % (256 * 24) == 0) e.collect();
    }
    CHECK (allocated == 0 && e.latencySamples() == was);
    CHECK (std::all_of (out.l.begin(), out.l.end(), [] (float v) { return std::isfinite (v) && std::abs (v) < 4; }));
    std::cout << "    " << step << " changes while it played; the slowest block of 5.3 ms took " << 1000 * slowest << " ms\n";

    // A tone goes through all of them: a click would be a step.
    Engine q;
    q.setBoard (board ("|"));
    q.prepare (48000, 256);
    turnToOwn (q);
    q.setOwnAmp (read (linear ({ 0.5 })));
    q.reset();
    auto sine = tone (220, 48000, 0.1, 2);
    Buffer r = sine;
    double before = 0, steady = 0, steepest = 0;
    for (std::size_t at = 0; at + 256 <= sine.size(); at += 256)
    {
        const auto i = at / 256;
        if (i == 100) q.setOwnAmp (read (linear ({ 0.0, 0.0, 0.0, 0.0, 0.25 })));
        if (i == 160) q.setParam (ParamId::AmpModel, 0);
        if (i == 220) turnToOwn (q);
        q.process (sine.data() + at, r.data() + at, 256, {});
        for (std::size_t k = at; k < at + 256; ++k)
        {
            const double v = static_cast<double> (sine[k]), d = std::abs (v - std::exchange (before, v));
            if (i > 20) (i < 100 || (i > 180 && i < 220) ? steady : steepest) = std::max (i < 100 || (i > 180 && i < 220) ? steady : steepest, d);
        }
    }
    std::cout << "    steepest step in a tone: " << steady << " without a change, " << steepest << " around the changes\n";
    CHECK (steepest < 1.3 * steady);

    // After a reset nothing is left of what it heard.
    Engine s;
    s.setBoard (board ("|"));
    s.prepare (48000, 256);
    turnToOwn (s);
    s.setOwnAmp (read (linear (numbers (20000, 0.05))));
    s.reset();
    testtools::play (s, guitar (1));
    int rounds = 1;
    while (! s.resetSome (256)) ++rounds;
    s.reset();
    CHECK (peak (testtools::play (s, Buffer (24000)).l) < 1e-6);
    std::cout << "    emptied in " << rounds << " blocks\n";
}

TEST ("ownamp", "after a board has been loaded, captures and cabinets still arrive, and the head that rests remembers nothing")
{
    // How much of `y` is an echo `late` samples behind, next to the sound itself
    const auto echo = [] (const Buffer& y, const Buffer& x, std::size_t from, std::size_t late)
    {
        double xy = 0, xx = 0;
        for (std::size_t i = from; i < from + 24000; ++i) { xy += static_cast<double> (y[i]) * static_cast<double> (x[i - late]); xx += static_cast<double> (x[i - late]) * static_cast<double> (x[i - late]); }
        return xy / xx;
    };
    const auto after = [] (int late) { std::vector<double> t (static_cast<std::size_t> (late) + 1, 0.0); t.back() = 0.5; return t; };
    tkt::Rng rng (3);
    Buffer x (48000 * 8);
    for (auto& v : x) v = 0.1f * rng.bipolar();
    for (const bool amp : { true, false })
    {
        Settings set;
        set.params[static_cast<std::size_t> (ParamId::AmpOn)] = amp ? 1.0f : 0.0f;
        set.params[static_cast<std::size_t> (ParamId::AmpModel)] = static_cast<float> (kOwnAmpPlace);
        set.params[static_cast<std::size_t> (ParamId::CabOn)] = amp ? 0.0f : 1.0f;
        set.params[static_cast<std::size_t> (ParamId::CabModel)] = static_cast<float> (CabinetKind::Own);
        const auto give = [&] (Engine& e, int late)
        {
            if (amp) { e.setOwnAmp (read (linear (after (late)))); return; }
            tkt::Impulse i;
            i.l.assign (256, 0.0f);
            i.l[0] = 1; // silence at its start would be cut away
            if (late > 0) i.l[static_cast<std::size_t> (late)] = 0.9f;
            i.r = i.l;
            i.rate = 48000;
            e.setOwnCabinet (i);
        };
        Engine e;
        e.prepare (48000, 256);
        const auto late = static_cast<std::size_t> (e.latencySamples());
        Stereo o { x, x };
        std::size_t at = 0;
        const auto play = [&] { for (const auto end = at + 48000; at < end; at += 240) e.process (o.l.data() + at, o.r.data() + at, 240, {}); e.collect(); };
        e.load (board ("|"), std::nullopt, set);
        give (e, 0);
        play();
        for (const int next : { 30, 60, 90 })
        {
            if (next != 60) { e.load (board ("|"), std::nullopt, set); play(); } // once without a load between
            give (e, next);
            play();
            const auto heard = [&] (int behind) { return std::abs (echo (o.l, x, at - 24000, late + static_cast<std::size_t> (behind))); };
            CHECK (heard (next) > 0.02 && (next == 30 || heard (next) > 5 * heard (next - 30)));
        }
    }
    // A capture that remembers a second: a burst before a load doesn't come back at the next one.
    Settings set;
    set.params[static_cast<std::size_t> (ParamId::AmpModel)] = static_cast<float> (kOwnAmpPlace);
    set.params[static_cast<std::size_t> (ParamId::CabOn)] = 0;
    std::vector<double> tap (48000, 0.0);
    tap.front() = 0.5;
    tap.back() = 0.4;
    Engine e;
    e.prepare (48000, 240);
    Stereo o { Buffer (48000 * 6), Buffer (48000 * 6) };
    for (std::size_t i = 4800; i < 24000; ++i) o.l[i] = o.r[i] = 0.2f * std::sin (0.03f * static_cast<float> (i));
    e.load (board ("|"), std::nullopt, set);
    e.setOwnAmp (read (linear (tap)));
    for (std::size_t at = 0; at < o.l.size(); at += 240)
    {
        if (at == 24000 || at == 48000 * 4) e.load (board ("|"), std::nullopt, set);
        e.process (o.l.data() + at, o.r.data() + at, 240, {});
        e.collect();
    }
    float most = 0;
    for (std::size_t i = 48000 * 4; i < o.l.size(); ++i) most = std::max (most, std::abs (o.l[i]));
    CHECK_NEAR ("a burst of long ago, after another load", most, 0, 1e-4);
}

TEST ("ownamp", "loaded on one thread while the other plays")
{
    Engine e;
    e.setBoard (board ("|"));
    e.prepare (48000, 128);
    turnToOwn (e);
    e.reset();
    std::atomic<bool> done { false };
    std::thread sound ([&]
    {
        Buffer x = guitar (1), l, r;
        while (! done) { l = r = x; for (std::size_t at = 0; at + 128 <= x.size(); at += 128) e.process (l.data() + at, r.data() + at, 128, {}); }
    });
    const std::vector<std::shared_ptr<const Capture>> all { read (lstm (1, 4)), read (waveNet (4)), nullptr, read (linear ({ 0.5, 0.1 })) };
    for (int i = 0; i < 40; ++i) { CHECK (e.setOwnAmp (all[static_cast<std::size_t> (i) % all.size()])); std::this_thread::sleep_for (std::chrono::milliseconds (i % 3 * 10)); }
    done = true;
    sound.join();
}

TEST ("ownamp", "what is taken can be played in time, also at a high sample rate, and is read in about a second")
{
    const auto at = [] (int rate) { return ",\"sample_rate\":" + std::to_string (rate); };
    std::string why;
    for (const auto& [name, text] : { std::pair<std::string, std::string> { "40 wide at 192 kHz", waveNet (40, at (192000)) }, { "24 wide at 192 kHz", waveNet (24, at (192000)) }, { "40 wide at 96 kHz", waveNet (40, at (96000)) },
                                      { "LSTM, 1 by 128 at 96 kHz", lstm (1, 128, at (96000)) }, { "LSTM, 3 by 16 at 192 kHz", lstm (3, 16, at (192000)) } })
    {
        CHECK (readCapture (text, why) == nullptr && why == "This capture is too big to be played live.");
        if (why != "This capture is too big to be played live.") std::cout << "    " << name << ": " << why << "\n";
    }
    // The heaviest that are taken, and they have a margin of about three to one: room for a second one while a board is loaded, and for slower computers.
    double most = 0;
    for (const auto& [name, text] : { std::pair<std::string, std::string> { "16 wide at 192 kHz", waveNet (16, at (192000)) }, { "24 wide at 96 kHz", waveNet (24, at (96000)) }, { "32 wide at 48 kHz", waveNet (32) },
                                      { "gated, 16 wide at 48 kHz", waveNet (16, at (48000), true) }, { "LSTM, 2 by 40 at 48 kHz", lstm (2, 40) }, { "LSTM, 1 by 96 at 48 kHz", lstm (1, 96) }, { "one long echo at 192 kHz", linear (numbers (96000, 0.01), at (192000)) } })
    {
        double reading = 1e9, playing = 1e9;
        const auto seconds = [] (auto began) { return std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count(); };
        std::shared_ptr<const Capture> c;
        for (int k = 0; k < 2; ++k)
        {
            const auto began = std::chrono::steady_clock::now();
            c = readCapture (text, why);
            reading = std::min (reading, seconds (began));
        }
        CHECK (c != nullptr);
        if (c == nullptr) { std::cout << "    " << name << ": " << why << "\n"; continue; }
        const auto a = makeOwnAmp (c);
        a->setLate (20);
        a->prepare (c->rate, 128);
        const auto x = guitar (0.25, c->rate);
        const tkt::DenormalGuard guard;
        for (int k = 0; k < 4; ++k)
        {
            const auto began = std::chrono::steady_clock::now();
            through (*a, x, 128, c->rate);
            playing = std::min (playing, seconds (began) / 0.25);
        }
        most = std::max (most, playing);
        std::cout << "    " << name << ": read in " << 1000 * reading << " ms, plays in " << 100 * playing << " % of the time\n";
        CHECK (reading < 4.0); // a second here, and the machines of GitHub are shared
    }
    CHECK (most < 0.9);
}

TEST ("ownamp", "cost")
{
    const auto x = guitar (3);
    const auto show = [&] (const std::string& name, tkt::Processor& a, double rate)
    {
        const auto began = std::chrono::steady_clock::now();
        const tkt::DenormalGuard guard;
        through (a, x, 128, rate);
        std::cout << "    " << name << ": " << 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count() / (static_cast<double> (x.size()) / rate) << " % of one core\n";
    };
    const auto usual = makeAmp (AmpKind::BritishCrunch);
    usual->prepare (48000, 512);
    show ("a built-in amp", *usual, 48000);
    for (const auto& [name, text] : { std::pair<std::string, std::string> { "usual capture, WaveNet 16 and 8 wide", waveNet (16) }, { "light one, 8 and 4 wide", waveNet (8) }, { "LSTM, 2 by 16", lstm (2, 16) }, { "Linear, 2000 long", linear (numbers (2000, 0.05)) } })
    {
        const auto began = std::chrono::steady_clock::now();
        const auto c = read (text);
        const double loading = std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count();
        const auto a = makeOwnAmp (c), b = makeOwnAmp (c);
        a->setLate (20);
        a->prepare (48000, 512);
        const double ready = std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count() - loading;
        std::cout << "    " << name << ", " << text.size() / 1000 << " kB: read in " << 1000 * loading << " ms, made in " << 1000 * ready << " ms\n";
        show ("  at its own rate", *a, 48000);
        b->setLate (20);
        b->prepare (44100, 512);
        show ("  in a 44.1 kHz project", *b, 44100);
    }
}
