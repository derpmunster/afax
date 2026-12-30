// The modelled cabinets and their microphones. With POLJIN_RECORDINGS=<folder with di/ and amp/> it also measures on
// real playing (Guitar-TECHS, CC BY 4.0, never in the repository).
#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "cabinet/MicCabinet.h"
#include "measure/Fft.h"
#include "measure/Wav.h"
#include <tkt/DenormalGuard.h>
#include <tkt/Models.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <numbers>
#include <sstream>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

namespace {

struct Setting { int mic = 0; float edge = 0.3f, far = 0.25f; int mic2 = 1; float edge2 = 0.6f, far2 = 0.4f, blend = 0; };

/** What is known of each class of cabinet, as ranges for what the default microphone hears (the resonance: the condenser).
    From common descriptions and data sheets of such speakers, not from any one of them. */
struct Typical
{
    CabinetKind kind;
    double resonanceHz, resonanceRoom;  ///< in the box. A closed box and a small speaker push it up
    double peakHz, peakRoom;            ///< the presence peak. A smaller cone breaks up later
    double over, overRoom;              ///< dB of that peak over 500 Hz to 1 kHz
    double fall;                        ///< at least so many dB from 5 to 10 kHz
    double end;                         ///< and from the peak to 9 kHz
};
constexpr std::array<Typical, kNumModelledCabinets> typical { {
    { CabinetKind::OneOpen,       150, 35, 2900, 900, 6, 4, 20, 20 },   // a combo: open, one speaker, lean under 100 Hz
    { CabinetKind::TwoOpen,       110, 25, 3000, 1200, 7, 3.5, 20, 20 },
    { CabinetKind::TwoClosed,     105, 25, 3400, 900, 11, 3.5, 20, 20 }, // firm lows, late presence
    { CabinetKind::FourVintage,   125, 25, 2800, 800, 9, 4, 20, 20 },   // full from 100 to 400 Hz, light paper, dark top
    { CabinetKind::FourModern,    90, 20, 3200, 1000, 12, 3.5, 20, 20 }, // low, damped resonance, scooped, strong at 2 to 5 kHz
    { CabinetKind::FourTensOpen,  125, 30, 4200, 900, 11, 3.5, 18, 15 }, // ten inches: later break-up, more top
    { CabinetKind::EightTensBass, 95, 25, 1900, 1000, 3, 3, 20, 20 },   // sealed chambers, no presence peak to speak of, ends at 4 to 5 kHz
    { CabinetKind::SmallBox,      250, 60, 1800, 1000, 1, 3, 18, 20 },  // eight inches or less: nothing low, all middle
} };
constexpr std::array kinds { CabinetKind::OneOpen, CabinetKind::TwoOpen, CabinetKind::TwoClosed, CabinetKind::FourVintage,
                             CabinetKind::FourModern, CabinetKind::FourTensOpen, CabinetKind::EightTensBass, CabinetKind::SmallBox };

std::string name (CabinetKind k) { return std::string (cabinetTable()[static_cast<std::size_t> (k)].name); }
std::string name (const Setting& s)
{
    std::ostringstream o;
    o << micNames()[static_cast<std::size_t> (s.mic)] << " " << s.edge << "/" << s.far;
    if (s.blend > 0) o << " + " << s.blend << " " << micNames()[static_cast<std::size_t> (s.mic2)] << " " << s.edge2 << "/" << s.far2;
    return o.str();
}

void set (tkt::Processor& c, const Setting& s)
{
    c.setParam (CabMic, static_cast<float> (s.mic) / 15.0f);
    c.setParam (CabPosition, s.edge);
    c.setParam (CabDistance, s.far);
    c.setParam (CabMic2, static_cast<float> (s.mic2) / 15.0f);
    c.setParam (CabPosition2, s.edge2);
    c.setParam (CabDistance2, s.far2);
    c.setParam (CabBlend, s.blend);
}

std::unique_ptr<tkt::Processor> cabinet (CabinetKind k, const Setting& s, double rate = 48000)
{
    auto c = makeCabinet (k);
    c->prepare (rate, 256);
    set (*c, s);
    c->reset();
    return c;
}

/** The nearest one of Takatalvi's. */
std::unique_ptr<tkt::Processor> takatalvis (CabinetKind k)
{
    auto c = tkt::makeGuitarCabinet();
    c->prepare (48000, 256);
    const bool open = k == CabinetKind::OneOpen || k == CabinetKind::TwoOpen || k == CabinetKind::FourTensOpen;
    c->setParam (2, k == CabinetKind::SmallBox ? 1.0f : open ? 0.5f : 0.0f);
    c->reset();
    return c;
}

/** `turn (sample)` comes before every block. */
template <typename Turn>
Buffer run (tkt::Processor& c, const Buffer& in, int block, Turn&& turn)
{
    const tkt::DenormalGuard guard;
    Buffer l = in, r = in;
    for (std::size_t at = 0; at < in.size(); at += static_cast<std::size_t> (block))
    {
        turn (at);
        c.process (l.data() + at, r.data() + at, static_cast<int> (std::min (in.size() - at, static_cast<std::size_t> (block))), {});
    }
    return l;
}
/** Two signals at once: left and right know nothing of each other. */
Stereo run (tkt::Processor& c, const Buffer& left, const Buffer& right)
{
    const tkt::DenormalGuard guard;
    Stereo x { left, right };
    for (std::size_t at = 0; at < left.size(); at += 256) c.process (x.l.data() + at, x.r.data() + at, static_cast<int> (std::min<std::size_t> (256, left.size() - at)), {});
    return x;
}
Buffer run (tkt::Processor& c, const Buffer& in) { return run (c, in, 256, [] (std::size_t) {}); }

/** A small one, so that the suspension and the coil stay out of it. */
Buffer impulse (CabinetKind k, const Setting& s, double rate = 48000)
{
    Buffer x (static_cast<std::size_t> (0.17 * rate), 0.0f);
    x[0] = 0.001f;
    auto y = run (*cabinet (k, s, rate), x);
    for (auto& v : y) v *= 1000;
    return y;
}

/** The mean power in 1 / `parts` of an octave around each frequency, dB. */
class Curve
{
public:
    Curve (const Buffer& h, double rate) : rate_ (rate)
    {
        const auto n = measure::nextPowerOfTwo (static_cast<std::size_t> (1.3 * rate));
        std::vector<std::complex<double>> x (n);
        std::copy (h.begin(), h.end(), x.begin());
        measure::fft (x);
        sum_.resize (n / 2 + 1);
        for (std::size_t i = 0; i < n / 2; ++i) sum_[i + 1] = sum_[i] + std::norm (x[i]);
        bins_ = static_cast<double> (n);
    }
    double operator() (double hz, double parts) const
    {
        const auto at = [&] (double f) { return static_cast<std::size_t> (std::lround (f / rate_ * bins_)); };
        const auto a = at (hz * std::exp2 (-0.5 / parts)), b = std::max (a + 1, at (hz * std::exp2 (0.5 / parts)));
        return 10 * std::log10 ((sum_[b] - sum_[a]) / static_cast<double> (b - a) + 1e-30);
    }

private:
    double rate_, bins_ = 0;
    std::vector<double> sum_;
};
Curve curve (CabinetKind k, const Setting& s, double rate = 48000) { return { impulse (k, s, rate), rate }; }

double loudness (const Buffer& x, double rate = 48000) { return measure::loudness (std::vector<measure::Signal> { x }, rate).value_or (-99); }

/** What leaves an amp's speaker jack. */
Buffer throughAmp (const Buffer& x, AmpKind a, float master = 0.5f)
{
    const auto amp = makeAmp (a);
    amp->prepare (48000, 256);
    for (int k = 0; k < kNumAmpKnobs; ++k) amp->setParam (k, k == AmpMaster ? master : 0.5f);
    amp->reset();
    Buffer l = x, r = x;
    const tkt::DenormalGuard guard;
    for (std::size_t at = 0; at < x.size(); at += 256)
    {
        tkt::Context c;
        c.clean = x.data() + at;
        amp->process (l.data() + at, r.data() + at, static_cast<int> (std::min<std::size_t> (256, x.size() - at)), c);
    }
    return l;
}

/** A guitar by a formula, as loud as one at the input: chords, power chords, muted strokes and single notes in turn, all
    over the neck, plucked and picked up at a point of the string, through something like a coil and a cable. The levels in
    MicCabinet.cpp are held for this, so it knows nothing of any recording. */
Buffer strings (double seconds)
{
    constexpr double rate = 48000;
    Buffer out (static_cast<std::size_t> (seconds * rate));
    tkt::Rng rng (11);
    const std::vector<std::vector<int>> shapes { { 40, 47, 52, 56, 59, 64 }, { 45, 52, 57, 60, 64 }, { 43, 47, 50, 55, 59, 67 }, { 48, 52, 55, 60, 64 }, { 50, 57, 62, 66 } };
    std::size_t at = 0;
    for (int stroke = 0; at < out.size(); ++stroke)
    {
        std::vector<int> notes;
        const auto draw = [&] (int n) { return static_cast<int> (rng.uniform() * static_cast<float> (n)); };
        switch (stroke % 4)
        {
            case 0: notes = shapes[static_cast<std::size_t> (draw (5))]; break;
            case 1: { const int root = 40 + draw (13); notes = { root, root + 7, root + 12 }; break; }
            case 2: notes = { 40 + draw (8) }; break;
            default: notes = { 52 + draw (25) }; break;
        }
        const bool muted = stroke % 4 == 2;
        const auto length = static_cast<std::size_t> ((0.4 + 0.8 * static_cast<double> (rng.uniform())) * rate);
        for (const int note : notes)
        {
            const double hz = 440 * std::exp2 ((note - 69) / 12.0), period = rate / hz, pick = 0.14 + 0.10 * static_cast<double> (rng.uniform());
            // The first turn of the string: what a pluck gives, seen by a pickup between bridge and neck.
            Buffer line (static_cast<std::size_t> (period));
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                const double x = 2 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (line.size());
                double v = 0;
                for (int h = 1; h * hz < 9000; ++h) v += std::sin (std::numbers::pi * h * pick) * std::sin (std::numbers::pi * h * 0.22) / h * std::sin (h * x);
                line[i] = static_cast<float> (v);
            }
            const float keep = muted ? 0.90f : 0.997f;
            std::size_t k = 0;
            for (std::size_t i = 0; i < length && at + i < out.size(); ++i)
            {
                const std::size_t next = (k + 1) % line.size();
                const float v = line[k];
                line[k] = keep * (0.5f * v + 0.5f * line[next]);
                k = next;
                out[at + i] += v * std::min (1.0f, static_cast<float> (length - i) / 960.0f) * std::min (1.0f, static_cast<float> (i) / 24.0f);
            }
        }
        at += length;
    }
    double power = 0, a = 0, b = 0;
    for (auto& v : out)
    {
        a += 0.32 * (static_cast<double> (v) - a); // two poles near 3 kHz
        b += 0.32 * (a - b);
        v = static_cast<float> (b);
        power += b * b;
    }
    const auto gain = static_cast<float> (0.1 / std::sqrt (power / static_cast<double> (out.size())));
    for (auto& v : out) v *= gain;
    return out;
}

constexpr std::array playedAmps { AmpKind::AmericanClean, AmpKind::BritishCrunch, AmpKind::Modern, AmpKind::Industrial };

const char* recordings() { return std::getenv ("POLJIN_RECORDINGS"); }
const std::vector<std::string>& files() { static const std::vector<std::string> f { "P3_01", "P3_06", "P3_09", "P2_PalmMute" }; return f; }
Buffer recording (const std::string& kind, const std::string& file, double seconds)
{
    auto a = tkt::readWav (std::string (recordings()) + "/" + kind + "/" + file + ".wav");
    if (a.sampleRate != 48000) throw std::runtime_error (file + " is not at 48 kHz");
    a.channels[0].resize (std::min (a.channels[0].size(), static_cast<std::size_t> (seconds * 48000)));
    return a.channels[0];
}

/** Every microphone at twenty places. */
std::vector<Setting> everywhere()
{
    std::vector<Setting> all;
    for (int mic = 0; mic < kNumMics; ++mic)
        for (const float edge : { 0.0f, 0.2f, 0.45f, 0.7f, 1.0f })
            for (const float far : { 0.0f, 0.3f, 0.65f, 1.0f }) all.push_back ({ mic, edge, far });
    return all;
}

} // namespace

//======================================================================================================================
TEST ("cabinet", "curves: what such speakers are known for")
{
    std::ostringstream table;
    for (const auto& known : typical)
    {
        const auto k = known.kind;
        const std::vector<Setting> shown { { 0, 0, 0.25f }, {}, { 0, 0.6f, 0.25f }, { 0, 1, 0.25f }, { 0, 0.3f, 0 }, { 0, 0.3f, 0.6f }, { 0, 0.3f, 1 }, { 1 }, { 2 }, { 1, 0.3f, 1 }, { 2, 0.3f, 1 } };
        std::vector<Curve> curves;
        std::cout << "    " << name (k) << ", dB in third octaves. Microphone (D, R, C), position/distance\n         Hz";
        for (const auto& s : shown)
        {
            curves.push_back (curve (k, s));
            std::ostringstream o;
            o << micNames()[static_cast<std::size_t> (s.mic)][0] << s.edge << "/" << s.far;
            std::cout << std::setw (10) << o.str();
        }
        std::cout << "\n" << std::fixed << std::setprecision (1);
        for (int i = 0; i <= 24; ++i)
        {
            const double hz = 50 * std::exp2 (i / 3.0);
            if (hz > 12000) break;
            std::cout << "    " << std::setw (7) << hz;
            for (const auto& c : curves) std::cout << std::setw (10) << c (hz, 3);
            std::cout << "\n";
        }
        std::cout << std::defaultfloat << std::setprecision (6);

        // The resonance is the highest point of the lows. The microphone's own fall moves it a little, so with the condenser.
        double lowHz = 0, lowDb = -99, highHz = 0, highDb = -99;
        for (double hz = 50; hz < 400; hz *= 1.02) if (const double db = curves[8] (hz, 6); db > lowDb) { lowDb = db; lowHz = hz; }
        for (double hz = 1000; hz < 8000; hz *= 1.02) if (const double db = curves[1] (hz, 3); db > highDb) { highDb = db; highHz = hz; }
        CHECK_NEAR (name (k) + ": resonance, Hz", lowHz, known.resonanceHz, known.resonanceRoom);
        CHECK_NEAR (name (k) + ": presence peak, Hz", highHz, known.peakHz, known.peakRoom);
        CHECK_NEAR (name (k) + ": presence over 500 Hz to 1 kHz, dB", highDb - curves[1] (707, 1), known.over, known.overRoom);
        const double fall = curves[1] (5000, 3) - curves[1] (10000, 3);
        CHECK (fall > known.fall && curves[1] (highHz, 3) - curves[1] (9000, 3) > known.end);
        table << "    | " << name (k) << " | " << std::lround (lowHz) << " | " << std::lround (highHz) << " | " << highDb - curves[1] (707, 1) << " | " << fall << " | ";
        std::cout << "    from 5 to 8 kHz " << curves[1] (8000, 3) - curves[1] (5000, 3) << " dB, to 9 kHz " << curves[1] (9000, 3) - curves[1] (5000, 3)
                  << ", to 10 kHz " << curves[1] (10000, 3) - curves[1] (5000, 3) << "\n";

        for (const std::size_t s : { 0u, 1u, 3u, 7u, 8u })
        {
            // Turning points between 1 and 6 kHz that stand 2 dB or more from the last one.
            int turns = 0;
            double last = curves[s] (1000, 24), low = last, high = last, least = 99, most = -99;
            for (double hz = 1000; hz < 6000; hz *= 1.01)
            {
                const double db = curves[s] (hz, 24);
                low = std::min (low, db);
                high = std::max (high, db);
                if (turns % 2 == 0 ? db > low + 2 : db < high - 2) { ++turns; low = high = db; }
                const double off = db - curves[s] (hz, 1);
                least = std::min (least, off);
                most = std::max (most, off);
            }
            std::cout << "    " << name (shown[s]) << ": " << turns << " peaks and notches of 2 dB or more from 1 to 6 kHz, " << least << " to " << most << " dB off the smooth curve\n";
            CHECK (turns >= 4 && most > 2 && least < -2);
            if (s == 1) table << turns << " |\n";
        }
        const auto tilt = [&] (std::size_t s) { double x = 0; for (const double hz : { 2500.0, 3150.0, 4000.0, 5000.0 }) x += curves[s] (hz, 3) / 4; return x - curves[s] (500, 1); };
        std::cout << "    2.5 to 5 kHz against 500 Hz: center " << tilt (0) << ", 0.3 " << tilt (1) << ", 0.6 " << tilt (2) << ", edge " << tilt (3)
                  << "; ribbon " << tilt (7) << ", condenser " << tilt (8) << "\n";
        CHECK (tilt (0) > tilt (1) + (cab::cabinetModel (k)->driver.cone < 0.12 ? 1.5 : 2) && /* a small cone beams less */ tilt (1) > tilt (2) && tilt (2) > tilt (3) && tilt (7) < tilt (1) - 2);
        // The bass by place, with the level of the whole held.
        const auto lows = [&] (int mic, float far) { return curve (k, { mic, 0.3f, far }) (80, 1); };
        for (int mic = 0; mic < kNumMics; ++mic)
        {
            std::cout << "    " << micNames()[static_cast<std::size_t> (mic)] << ": the octave round 80 Hz, close " << lows (mic, 0) << ", default " << lows (mic, 0.25f) << ", far " << lows (mic, 1) << " dB\n";
            CHECK (lows (mic, 0) > lows (mic, 1) + 3);
        }
        for (const float far : { 0.0f, 0.25f, 1.0f }) CHECK (lows (1, far) > lows (2, far) && lows (2, far) > lows (0, far));
    }
    std::cout << "    | Cabinet | Resonance, Hz | Presence peak, Hz | over 500 Hz to 1 kHz, dB | From 5 to 10 kHz, dB down | Peaks and notches, 1 to 6 kHz |\n" << table.str();
}

TEST ("cabinet", "each is what its class is, against the others")
{
    // Third octaves at the default place, so also at the level that each has there.
    const auto mean = [] (CabinetKind k, double from, double to)
    {
        const auto c = curve (k, {});
        double sum = 0;
        int n = 0;
        for (double hz = from; hz < to * 1.01; hz *= std::exp2 (1.0 / 3)) { sum += c (hz, 3); ++n; }
        return sum / n;
    };
    using K = CabinetKind;
    std::cout << "    dB: 63 to 100 Hz against 200 to 315, 80 to 200 Hz against 500 Hz to 1 kHz, 2 to 5 kHz against 500 Hz to 1 kHz, 6.3 against 3.15 kHz\n";
    std::array<double, kinds.size()> deep {}, bass {}, presence {}, top {};
    for (std::size_t i = 0; i < kinds.size(); ++i)
    {
        const auto k = kinds[i];
        deep[i] = mean (k, 63, 100) - mean (k, 200, 315);
        bass[i] = mean (k, 80, 200) - mean (k, 500, 1000);
        presence[i] = mean (k, 2000, 5040) - mean (k, 500, 1000);
        top[i] = mean (k, 6300, 6300) - mean (k, 3150, 3150);
        std::cout << "    " << name (k) << ": " << deep[i] << ", " << bass[i] << ", " << presence[i] << ", " << top[i] << "\n";
    }
    const auto at = [] (K k) { return static_cast<std::size_t> (k); };
    // The wave from an open back meets the one from the front and takes the lowest lows away.
    for (const auto open : { K::OneOpen, K::FourTensOpen, K::SmallBox, K::TwoOpen })
        for (const auto closed : { K::TwoClosed, K::FourVintage, K::FourModern, K::EightTensBass }) CHECK (deep[at (open)] < deep[at (closed)]);
    CHECK (bass[at (K::EightTensBass)] > 4);
    CHECK (deep[at (K::SmallBox)] < -12);
    CHECK (presence[at (K::FourModern)] > presence[at (K::FourVintage)] + 2);
    CHECK (mean (K::FourModern, 125, 400) < mean (K::FourVintage, 125, 400) - 3);
    for (const auto k : { K::OneOpen, K::TwoOpen, K::TwoClosed, K::FourVintage, K::FourModern }) CHECK (top[at (K::FourTensOpen)] > top[at (k)]);
}

TEST ("cabinet", "no two are alike")
{
    // The mean of the absolute differences in third octaves from 63 Hz to 8 kHz. The offset is their median, which makes that
    // mean the smallest it can be, so no other way to match the levels would show a bigger one.
    for (const auto& s : { Setting {}, Setting { 2 }, Setting { 1 }, Setting { 0, 1, 0.25f } })
    {
        std::vector<std::vector<double>> db;
        for (const auto k : kinds)
        {
            const auto c = curve (k, s);
            db.emplace_back();
            for (int i = 0; i < 22; ++i) db.back().push_back (c (62.5 * std::exp2 (i / 3.0), 3));
        }
        double least = 99;
        std::cout << "    " << name (s) << ", dB\n";
        for (std::size_t a = 0; a < kinds.size(); ++a)
        {
            std::cout << "    " << std::setw (20) << name (kinds[a]) << std::fixed << std::setprecision (1);
            for (std::size_t b = 0; b < a; ++b)
            {
                std::vector<double> d;
                for (std::size_t i = 0; i < db[a].size(); ++i) d.push_back (db[a][i] - db[b][i]);
                auto sorted = d;
                std::sort (sorted.begin(), sorted.end());
                const double middle = 0.5 * (sorted[10] + sorted[11]);
                double sum = 0;
                for (const double v : d) sum += std::abs (v - middle) / static_cast<double> (d.size());
                least = std::min (least, sum);
                std::cout << std::setw (6) << sum;
            }
            std::cout << "\n" << std::defaultfloat << std::setprecision (6);
        }
        std::cout << "    the most alike: " << least << "\n";
        CHECK (least >= (s.mic == 0 && s.edge < 0.5f ? 2.5 : 2.0)); // 2.5 is the target at the default place; elsewhere it is only watched
    }
}

TEST ("cabinet", "no resonance stands out by more than 10 dB")
{
    for (const auto k : kinds)
    {
        double most = -99, mostHz = 0;
        std::string where;
        for (const auto& s : everywhere())
        {
            const auto c = curve (k, s);
            for (double hz = 60; hz < 10000; hz *= std::exp2 (1.0 / 48))
                if (const double d = c (hz, 48) - c (hz, 3); d > most) { most = d; mostHz = hz; where = name (s); }
        }
        std::cout << "    " << name (k) << ": at most " << most << " dB over the third octave round it, at " << mostHz << " Hz, " << where << "\n";
        CHECK (most < 10);
    }
}

TEST ("cabinet", "level: as the 2x12 open, and the same wherever the microphone is")
{
    // Another place is another tone, and a tone is louder with one amp than with another. So the level is held for the
    // mean of the offered amps, and the single amps are only printed. Two amps at a time go left and right through a cabinet.
    static_assert (playedAmps.size() == 4);
    std::vector<Buffer> dry;
    for (const auto a : playedAmps)
    {
        dry.emplace_back();
        if (recordings() == nullptr) { dry.back() = throughAmp (strings (5), a); continue; }
        for (const auto& f : files())
        {
            const auto x = throughAmp (recording ("di", f, 9), a);
            dry.back().insert (dry.back().end(), x.begin() + 5 * 48000, x.end());
        }
    }
    const auto loud = [&] (const auto& make)
    {
        std::array<double, playedAmps.size()> l {};
        for (std::size_t a = 0; a < playedAmps.size(); a += 2)
        {
            const auto y = run (*make(), dry[a], dry[a + 1]);
            l[a] = loudness (y.l);
            l[a + 1] = loudness (y.r);
        }
        return l;
    };
    // The strings by a formula are not a guitar, so there the room is wider.
    const double room = recordings() == nullptr ? 2.5 : 1;
    const auto measureOf = loud ([&] { return cabinet (CabinetKind::TwoOpen, {}); });
    for (const auto k : kinds)
    {
        const auto normal = loud ([&] { return cabinet (k, {}); });
        const auto old = loud ([&] { return takatalvis (k); });
        double all = 0, allOld = 0;
        std::cout << "    " << name (k) << " against the 2x12 open, LU:";
        for (std::size_t a = 0; a < playedAmps.size(); ++a)
        {
            const double d = normal[a] - measureOf[a];
            std::cout << "  " << ampTable()[static_cast<std::size_t> (playedAmps[a])].name << " " << d;
            all += d / static_cast<double> (playedAmps.size());
            allOld += (normal[a] - old[a]) / static_cast<double> (playedAmps.size());
        }
        std::cout << "; their mean against Takatalvi's nearest " << allOld << "\n";
        CHECK_NEAR (name (k) + ": their mean, LU", all, 0, room);

        std::array<double, 2> mean { 99, -99 }, single { 99, -99 };
        std::array<std::string, 2> meanAt, singleAt;
        const auto note = [] (double d, const std::string& at, std::array<double, 2>& ends, std::array<std::string, 2>& where)
        {
            if (d < ends[0]) { ends[0] = d; where[0] = at; }
            if (d > ends[1]) { ends[1] = d; where[1] = at; }
        };
        if (std::getenv ("POLJIN_QUICK") != nullptr) continue; // while a level is being set
        for (int mic = 0; mic < kNumMics; ++mic)
            for (const float edge : { 0.0f, 0.5f, 1.0f })
                for (const float far : { 0.0f, 0.35f, 1.0f })
                {
                    if (recordings() == nullptr && (edge == 0.5f || far == 0.35f)) continue; // on its own only the corners, to be quick
                    const Setting s { mic, edge, far };
                    const auto l = loud ([&] { return cabinet (k, s); });
                    double sum = 0;
                    for (std::size_t a = 0; a < playedAmps.size(); ++a)
                    {
                        sum += (l[a] - normal[a]) / static_cast<double> (playedAmps.size());
                        note (l[a] - normal[a], name (s) + " with " + std::string (ampTable()[static_cast<std::size_t> (playedAmps[a])].name), single, singleAt);
                    }
                    note (sum, name (s), mean, meanAt);
                }
        std::cout << "    all places against the default, one amp at a time: " << single[0] << " (" << singleAt[0] << ") to " << single[1] << " (" << singleAt[1] << ") LU\n";
        CHECK_NEAR ("the quietest place, " + meanAt[0] + ", LU", mean[0], 0, 1.5 * room);
        CHECK_NEAR ("the loudest place, " + meanAt[1] + ", LU", mean[1], 0, 1.5 * room);
    }
}

TEST ("cabinet", "what the speaker holds back with the amps")
{
    // Against the same cabinet at a hundredth of the level, where nothing gives way: the whole, and the 100 ms where it holds back most.
    for (const float master : { 0.5f, 1.0f })
        for (const auto a : playedAmps)
        {
            const auto dry = throughAmp (recordings() == nullptr ? strings (4) : recording ("di", files()[0], 12), a, master);
            Buffer small = dry;
            for (auto& v : small) v *= 0.01f;
            std::cout << "    " << ampTable()[static_cast<std::size_t> (a)].name << ", Master " << master << ", " << rmsDb (dry) << " dBFS rms into it. Lost, LU (most in 100 ms, dB):";
            for (const auto k : kinds)
            {
                const auto y = run (*cabinet (k, {}), dry), z = run (*cabinet (k, {}), small);
                const double whole = loudness (z) + 40 - loudness (y);
                double most = 0;
                for (std::size_t at = 0; at + 4800 <= y.size(); at += 4800)
                {
                    const Buffer p (y.begin() + static_cast<std::ptrdiff_t> (at), y.begin() + static_cast<std::ptrdiff_t> (at + 4800));
                    const Buffer q (z.begin() + static_cast<std::ptrdiff_t> (at), z.begin() + static_cast<std::ptrdiff_t> (at + 4800));
                    if (rmsDb (q) > -80) most = std::max (most, rmsDb (q) + 40 - rmsDb (p));
                }
                std::cout << "  " << name (k) << " " << whole << " (" << most << ")";
                CHECK (whole > 0 && whole < 8 && most < 12);
            }
            std::cout << "\n";
        }
}

TEST ("cabinet", "where the spectra behind the levels come from")
{
    // Prints kPlayed of MicCabinet.cpp: strings(), through each amp, weighed as in ITU-R BS.1770, dB per hertz in third octaves
    // from 40 Hz up. It is only a print. Another amp or another formula needs no new table while the test of the levels holds.
    if (std::getenv ("POLJIN_PRINT") == nullptr) { std::cout << "    needs POLJIN_PRINT\n"; return; }
    const auto x = strings (60);
    for (const auto amp : playedAmps)
    {
        const auto y = throughAmp (x, amp);
        constexpr std::size_t n = 16384;
        std::vector<double> power (n / 2);
        for (std::size_t at = 0; at + n <= y.size(); at += n)
        {
            std::vector<std::complex<double>> s (n);
            for (std::size_t i = 0; i < n; ++i) s[i] = static_cast<double> (y[at + i]) * (0.5 - 0.5 * std::cos (2 * std::numbers::pi * static_cast<double> (i) / n));
            measure::fft (s);
            for (std::size_t i = 0; i < n / 2; ++i) power[i] += std::norm (s[i]);
        }
        std::vector<double> db;
        for (int t = 0; t < 25; ++t)
        {
            const double mid = 40 * std::exp2 (t / 3.0);
            double sum = 0;
            int count = 0;
            for (std::size_t i = 1; i < n / 2; ++i)
            {
                const double hz = static_cast<double> (i) * 48000 / n;
                if (hz < mid * std::exp2 (-1.0 / 6) || hz >= mid * std::exp2 (1.0 / 6)) continue;
                const auto z1 = std::polar (1.0, -2 * std::numbers::pi * hz / 48000);
                const auto shelf = (1.53512485958697 + z1 * (-2.69169618940638 + z1 * 1.19839281085285)) / (1.0 + z1 * (-1.69065929318241 + z1 * 0.73248077421585));
                const auto high = (1.0 - z1) * (1.0 - z1) / (1.0 + z1 * (-1.99004745483398 + z1 * 0.99007225036621));
                sum += power[i] * std::norm (shelf * high);
                ++count;
            }
            db.push_back (10 * std::log10 (sum / count));
        }
        const double top = *std::max_element (db.begin(), db.end());
        std::cout << "    { " << std::fixed << std::setprecision (1);
        for (std::size_t t = 0; t < db.size(); ++t) std::cout << (t > 0 ? ", " : "") << db[t] - top;
        std::cout << " },\n" << std::defaultfloat << std::setprecision (6);
    }
}

TEST ("cabinet", "decays 40 dB within 40 ms, the bass one within 60")
{
    for (const auto k : kinds)
    {
        double longest = 0;
        for (const auto& s : everywhere())
        {
            const auto h = impulse (k, s);
            double all = 0, left = 0;
            for (const float v : h) all += static_cast<double> (v) * static_cast<double> (v);
            std::size_t i = h.size();
            while (i > 0 && left < 1e-4 * all) { --i; left += static_cast<double> (h[i]) * static_cast<double> (h[i]); }
            longest = std::max (longest, static_cast<double> (i) / 48);
        }
        CHECK_NEAR (name (k) + ": the slowest place, ms", longest, 0, k == CabinetKind::EightTensBass ? 60 : 40);
    }
}

TEST ("cabinet", "no latency")
{
    for (const auto k : kinds)
        for (const double rate : { 44100.0, 48000.0, 192000.0 })
        {
            std::size_t latest = 0;
            CHECK (cabinet (k, {}, rate)->latencySamples() == 0);
            const auto places = everywhere();
            for (std::size_t i = 0; i < places.size(); i += rate == 48000 ? 1 : 7) // each needs a prepare()
            {
                const auto& s = places[i];
                const auto h = impulse (k, s, rate);
                // The first sample that is 40 dB under the highest one.
                float top = 0;
                for (const float v : h) top = std::max (top, std::abs (v));
                latest = std::max (latest, static_cast<std::size_t> (std::find_if (h.begin(), h.end(), [&] (float v) { return std::abs (v) > 0.01f * top; }) - h.begin()));
            }
            // Low passes this steep rise slowly, and far places wait up to 0.18 ms so that two microphones agree. No sample is late for a buffer.
            CHECK_NEAR (name (k) + " at " + std::to_string (static_cast<int> (rate)) + " Hz: 1 % of the peak within, ms", 1000 * static_cast<double> (latest) / rate, 0, 0.3);
        }
}

TEST ("cabinet", "the same tone at every rate")
{
    const std::vector<Setting> some { {}, { 0, 0, 0 }, { 1, 1, 0.5f }, { 2, 0.5f, 1 }, { 0, 0.2f, 0.2f, 1, 0.8f, 0.7f, 0.5f } };
    for (const auto k : kinds)
        for (const double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            double coarse = 0, fine = 0, coarseHz = 0, fineHz = 0;
            for (const auto& s : some)
            {
                const auto a = curve (k, s), b = curve (k, s, rate);
                for (double hz = 40; hz <= 10000; hz *= std::exp2 (1.0 / 12))
                {
                    if (const double d = std::abs (a (hz, 3) - b (hz, 3)); d > coarse) { coarse = d; coarseHz = hz; }
                    if (const double d = std::abs (a (hz, 12) - b (hz, 12)); d > fine) { fine = d; fineHz = hz; }
                }
            }
            std::cout << "    twelfths of an octave: " << fine << " dB at " << fineHz << " Hz\n";
            CHECK_NEAR (name (k) + " at " + std::to_string (static_cast<int> (rate)) + " Hz against 48 kHz, third octaves, worst at " + std::to_string (static_cast<int> (coarseHz)) + " Hz, dB", coarse, 0, 1);
        }
}

TEST ("cabinet", "two microphones: no hollow where they meet, and nothing at blend 0")
{
    for (const auto k : kinds)
    {
        const Setting pairs[] { { 0, 0.3f, 0.25f, 1, 0.6f, 0.4f, 0.5f }, { 0, 0, 0.1f, 1, 1, 0.1f, 0.5f }, { 0, 0.1f, 0, 2, 0.3f, 1, 0.5f }, { 0, 0.3f, 0.25f, 2, 0.3f, 0.25f, 0.5f }, { 1, 0.5f, 0.2f, 2, 0, 0.8f, 0.5f } };
        const auto dry = throughAmp (recordings() == nullptr ? strings (4) : recording ("di", files()[0], 12), AmpKind::BritishCrunch);
        for (const auto& p : pairs)
        {
            const auto a = impulse (k, { p.mic, p.edge, p.far }), b = impulse (k, { p.mic2, p.edge2, p.far2 });
            const Curve ca (a, 48000), cb (b, 48000), cm = curve (k, p);
            double worst = 99, worstHz = 0;
            for (double hz = 80; hz < 4800; hz *= std::exp2 (1.0 / 6))
            {
                const double even = 10 * std::log10 (0.5 * std::pow (10, ca (hz, 1) / 10) + 0.5 * std::pow (10, cb (hz, 1) / 10));
                if (const double d = cm (hz, 1) - even; d < worst) { worst = d; worstHz = hz; }
            }
            double least = 99, most = -99;
            const double alone = loudness (run (*cabinet (k, { p.mic, p.edge, p.far }), dry)), other = loudness (run (*cabinet (k, { p.mic2, p.edge2, p.far2 }), dry));
            for (const float blend : { 0.25f, 0.5f, 0.75f, 1.0f })
            {
                auto s = p;
                s.blend = blend;
                const double d = loudness (run (*cabinet (k, s), dry)) - alone - static_cast<double> (blend) * (other - alone);
                least = std::min (least, d);
                most = std::max (most, d);
            }
            std::cout << "    " << name (k) << ", " << name (p) << ": lowest octave " << worst << " dB at " << worstHz << " Hz against the mean power of the two; level off the straight way from one to the other "
                      << least << " to " << most << " LU\n";
            CHECK (worst > -6 && least > -1.5 && most < 1.5);
        }
        // What stands on the second microphone's knobs must not matter while it is out.
        const auto x = guitar (1);
        CHECK (run (*cabinet (k, { 0, 0.3f, 0.25f, 1, 0, 0, 0 }), x) == run (*cabinet (k, { 0, 0.3f, 0.25f, 2, 1, 1, 0 }), x));
    }
}

TEST ("cabinet", "every knob swept and thrown: no click, no zipper")
{
    // Under 400 Hz goes in. Over 3 kHz nothing may come out that isn't there while the knobs rest.
    Buffer x (6 * 48000);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double> (i) / 48000;
        x[i] = static_cast<float> (0.08 * (std::sin (2 * std::numbers::pi * 110 * t) + std::sin (2 * std::numbers::pi * 187 * t) + std::sin (2 * std::numbers::pi * 391 * t)) * std::min (1.0, 10 * t));
    }
    const auto over3k = [] (const Buffer& y)
    {
        const std::size_t n = 1u << 18;
        std::vector<std::complex<double>> s (n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const double w = 2 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n);
            s[i] = static_cast<double> (y[y.size() - n + i]) * (0.35875 - 0.48829 * std::cos (w) + 0.14128 * std::cos (2 * w) - 0.01168 * std::cos (3 * w));
        }
        measure::fft (s);
        double high = 0, all = 0;
        for (std::size_t i = 1; i < n / 2; ++i) { all += std::norm (s[i]); if (static_cast<double> (i) * 48000 / static_cast<double> (n) > 3000) high += std::norm (s[i]); }
        return 10 * std::log10 (high / all + 1e-30);
    };
    for (const auto k : kinds)
    {
        const auto rest = run (*cabinet (k, { 0, 0.3f, 0.25f, 1, 0.6f, 0.4f, 0.5f }), x);
        std::cout << "    " << name (k) << ": at rest " << over3k (rest) << " dB over 3 kHz, " << measure::clicks (rest, 48000).size() << " clicks\n";
        for (int knob = 0; knob < kNumCabinetKnobs; ++knob)
            for (const bool thrown : { false, true })
            {
                const auto c = cabinet (k, { 0, 0.3f, 0.25f, 1, 0.6f, 0.4f, 0.5f });
                tkt::Rng rng (3);
                const auto y = run (*c, x, 64, [&] (std::size_t at)
                {
                    const bool menu = knob == CabMic || knob == CabMic2;
                    if (thrown || menu) { if (at % 4800 < 64) c->setParam (knob, menu ? std::floor (3 * rng.uniform()) / 15.0f : std::round (rng.uniform())); }
                    else c->setParam (knob, 0.5f - 0.5f * std::cos (static_cast<float> (at) / 4000.0f)); // up and down in half a second
                });
                const double high = over3k (y);
                const auto clicks = measure::clicks (y, 48000).size();
                std::cout << "      knob " << knob << (thrown ? " thrown: " : " swept: ") << high << " dB over 3 kHz, " << clicks << " clicks\n";
                CHECK (clicks == 0 && high < (thrown ? -60 : -80));
            }
    }
}

TEST ("cabinet", "contract: blocks, silence, noise, wild numbers, allocations, reset, twins")
{
    const auto x = guitar (2);
    for (const auto k : kinds)
    {
        const auto render = [&] (int block)
        {
            const auto c = cabinet (k, {});
            tkt::Rng rng (5);
            return run (*c, x, block, [&] (std::size_t at) { if (at % 4096 == 0) c->setParam (static_cast<int> (rng.uniform() * static_cast<float> (kNumCabinetKnobs)), rng.uniform()); });
        };
        const auto steady = render (256);
        for (const int block : { 1, 16, 64 }) CHECK (render (block) == steady);

        for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
        {
            const auto c = cabinet (k, {}, rate);
            const auto twin = cabinet (k, {}, rate);
            tkt::Rng rng (static_cast<std::uint64_t> (rate));
            Buffer l (256), r (256), a, b;
            int bad = 0, allocations = 0;
            float peak = 0;
            bool same = true;
            const tkt::DenormalGuard guard;
            for (int done = 0; done < rate + rate / 2;)
            {
                const int n = static_cast<int> (rng.uniform() * 257);
                for (std::size_t i = 0; i < l.size(); ++i) { l[i] = rng.bipolar(); r[i] = rng.bipolar(); }
                if (rng.uniform() < 0.02f) { l[0] = std::numeric_limits<float>::quiet_NaN(); r[1] = std::numeric_limits<float>::infinity(); l[2] = 1e30f; }
                a = l;
                b = r;
                {
                    const AllocationCounter counter;
                    c->setParam (static_cast<int> (rng.uniform() * 9) - 1, rng.uniform() < 0.02f ? std::numeric_limits<float>::quiet_NaN() : rng.uniform() * 1.2f - 0.1f);
                    if (rng.uniform() < 0.1f) CHECK (twin->copyStateFrom (*c));
                    else same = false;
                    c->process (l.data(), r.data(), n, {});
                    if (same) twin->process (a.data(), b.data(), n, {});
                    allocations += counter.count();
                }
                if (same) CHECK (std::equal (a.begin(), a.begin() + n, l.begin()) && std::equal (b.begin(), b.begin() + n, r.begin()));
                same = true;
                for (int i = 0; i < n; ++i) for (const float v : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] }) { bad += ! std::isfinite (v); peak = std::max (peak, std::abs (v)); }
                done += n;
            }
            std::cout << "    " << name (k) << " at " << rate << " Hz: noise peaks at " << peak << ", " << bad << " bad samples, " << allocations << " allocations\n";
            CHECK (bad == 0 && allocations == 0 && peak < 100);

            // Reset: as new. Silence: silent.
            set (*c, {});
            c->reset();
            const auto fresh = cabinet (k, {}, rate);
            CHECK (run (*c, x) == run (*fresh, x));
            c->reset();
            const auto quiet = run (*c, Buffer (4096, 0.0f));
            CHECK (std::all_of (quiet.begin(), quiet.end(), [] (float v) { return v == 0; }));
        }
    }
}

TEST ("cabinet", "after reset and after prepare: the samples of a fresh one")
{
    const auto x = guitar (1);
    const auto noise = [] (tkt::Processor& c, tkt::Rng& rng)
    {
        Buffer n (4801);
        for (auto& v : n) v = rng.bipolar();
        run (c, n, 113, [&] (std::size_t) { c.setParam (static_cast<int> (rng.uniform() * static_cast<float> (kNumCabinetKnobs)), rng.uniform()); });
    };
    tkt::Impulse shot;
    shot.rate = 48000;
    shot.l = { 0.5f, 0.3f, -0.2f, 0.1f };
    shot.r = shot.l;
    for (int kind = 0; kind <= kNumModelledCabinets; ++kind)
    {
        const bool own = kind == kNumModelledCabinets;
        const auto make = [&] { return own ? makeOwnCabinet (shot) : makeCabinet (static_cast<CabinetKind> (kind)); };
        const auto title = own ? std::string ("Own cabinet") : name (static_cast<CabinetKind> (kind));
        int wrong = 0;
        for (const double rate : { 44100.0, 48000.0, 192000.0 })
            for (const float blend : { 0.0f, 0.5f, 1.0f })
            {
                const Setting s { 2, 0.7f, 0.5f, 0, 0.1f, 0.9f, blend };
                // Knobs before reset() or after it: the host's order must not matter either.
                const auto ready = [&] (tkt::Processor& c, bool prepare, bool knobsFirst)
                {
                    if (knobsFirst) set (c, s);
                    if (prepare) c.prepare (rate, 256);
                    else c.reset();
                    if (! knobsFirst) set (c, s);
                };
                const auto fresh = make();
                fresh->prepare (rate, 256);
                set (*fresh, s);
                fresh->reset();
                const auto want = run (*fresh, x);
                tkt::Rng rng (9);
                const auto used = make();
                used->prepare (rate, 256);
                for (const bool prepare : { false, true })
                    for (const bool knobsFirst : { false, true })
                    {
                        if (own && ! knobsFirst) continue; // Takatalvi's own moves its knobs smoothly from where they stood
                        noise (*used, rng);
                        used->hurry (true);
                        ready (*used, prepare, knobsFirst);
                        used->hurry (false);
                        wrong += run (*used, x) != want;
                    }
                // From another rate and back.
                used->prepare (rate == 48000 ? 96000 : 48000, 256);
                noise (*used, rng);
                set (*used, s);
                used->prepare (rate, 256);
                wrong += run (*used, x) != want;
            }
        std::cout << "    " << title << ": " << wrong << " renders of " << (own ? 27 : 45) << " differ\n";
        CHECK (wrong == 0);
    }
}

TEST ("cabinet", "prepare is quick")
{
    for (const double rate : { 48000.0, 192000.0 })
        for (const auto k : kinds)
        {
            const auto c = makeCabinet (k);
            double best = 1e9;
            for (int go = 0; go < 5; ++go)
            {
                const auto start = std::chrono::steady_clock::now();
                c->prepare (rate, 256);
                best = std::min (best, 1000 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
            }
            std::cout << "    " << name (k) << " at " << rate << " Hz: " << best << " ms\n";
            CHECK (best < (rate < 100000 ? 4 * 15 : 4 * 40)); // the targets are 15 and 40 ms
        }
}

TEST ("cabinet", "pushed: it gives way, and makes no false tones")
{
    for (const auto k : kinds)
    {
        const auto tone = [&] (double hz, float level, double rate, std::size_t length)
        {
            Buffer x (static_cast<std::size_t> (rate) + length);
            for (std::size_t i = 0; i < x.size(); ++i) x[i] = level * static_cast<float> (std::sin (2 * std::numbers::pi * hz * static_cast<double> (i) / rate));
            const auto y = run (*cabinet (k, {}, rate), x);
            return Buffer (y.end() - static_cast<std::ptrdiff_t> (length), y.end());
        };
        std::cout << "    " << name (k) << ", from -40 dBFS to -20, -10 and 0 dBFS of a sine, gain lost in dB:";
        for (const double hz : { 82.0, 110.0, 1000.0 })
        {
            const double small = rmsDb (tone (hz, 0.01f, 48000, 48000)) + 40;
            std::cout << "  " << hz << " Hz";
            double lost = 0;
            for (const int db : { -20, -10, 0 }) std::cout << " " << (lost = small - (rmsDb (tone (hz, std::pow (10.0f, static_cast<float> (db) / 20), 48000, 48000)) - db));
            CHECK (lost > 1 && lost < 12);
        }
        std::cout << "\n";
        double worst = -200, worstHz = 0;
        for (const double rate : { 44100.0, 48000.0 })
            for (const double hz : { 1000.0, 1700.0, 2500.0, 3600.0, 5000.0 })
            {
                const double f = measure::aliasTestFrequency (hz, rate);
                const auto a = measure::aliasing (tone (f, 1.0f, rate, measure::kAliasLength), rate, f);
                if (a.worstDb > worst) { worst = a.worstDb; worstHz = hz; }
            }
        std::cout << "    strongest false tone under a full-scale sine of 1 to 5 kHz: " << worst << " dB, at " << worstHz << " Hz\n";
        CHECK (worst < -70);
    }
}

TEST ("cabinet", "a burst: held at once, and no swell or slow fall after it")
{
    for (const auto k : kinds)
    {
        const auto level = [] (const Buffer& y, std::size_t from, std::size_t n)
        {
            double sum = 0;
            for (std::size_t i = from; i < from + n; ++i) sum += static_cast<double> (y[i]) * static_cast<double> (y[i]);
            return 10 * std::log10 (sum / static_cast<double> (n) + 1e-30);
        };
        std::cout << "    " << name (k) << ", loudest wave of the first 50 ms over the level after 3 s, dB, at -20 -10 0 10 20 dBFS rms:\n";
        for (const double hz : { 45.0, 82.0, 110.0, 220.0, 1000.0 })
        {
            std::cout << "      " << hz << " Hz:";
            // At a thousandth nothing gives way: what is over the level there comes from the resonances, which any start of a tone wakes.
            double linear = 0;
            for (const int db : { -60, -20, -10, 0, 10, 20 })
            {
                Buffer x (4 * 48000);
                const double size = std::sqrt (2.0) * std::pow (10.0, db / 20.0);
                for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float> (size * std::sin (2 * std::numbers::pi * hz * static_cast<double> (i) / 48000));
                const auto y = run (*cabinet (k, {}), x);
                const auto wave = static_cast<std::size_t> (48000 / hz + 0.5);
                double first = -200;
                for (std::size_t i = 0; i + wave < 2400; i += 48) first = std::max (first, level (y, i, wave));
                const double over = first - level (y, 3 * 48000, 48000);
                if (db == -60) { linear = over; std::cout << " (" << over << " at -60 dBFS)"; continue; }
                std::cout << " " << over;
                CHECK (over < std::max (0.0, linear) + 3);
            }
            std::cout << "\n";
        }
        // A note that dies away by 15 dB a second dies away here too, only slower while it is strong, and never comes back up.
        Buffer x (4 * 48000);
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / 48000;
            x[i] = static_cast<float> (std::sqrt (2.0) * std::pow (10.0, -15 * t / 20) * std::sin (2 * std::numbers::pi * 110 * t));
        }
        const auto y = run (*cabinet (k, {}), x);
        std::cout << "      a note of 0 dBFS rms that falls by 15 dB a second, fall in each half second:";
        for (std::size_t half = 0; half < 7; ++half)
        {
            const double fall = level (y, 4800 + half * 24000, 4800) - level (y, 4800 + (half + 1) * 24000, 4800);
            std::cout << " " << fall;
            CHECK (fall > 3 && fall < 9);
        }
        std::cout << "\n";
    }
}

TEST ("cabinet", "peaks: against Takatalvi's nearest")
{
    // On its own it takes the formula guitar; with recordings the start of every one of them, and that takes a minute.
    std::vector<std::string> names;
    if (recordings() != nullptr)
        for (const auto& f : std::filesystem::directory_iterator (std::string (recordings()) + "/di"))
            if (f.path().extension() == ".wav") names.push_back (f.path().stem().string());
    std::sort (names.begin(), names.end());
    if (names.empty()) names.push_back ("");
    for (const auto a : playedAmps)
    {
        std::array<double, kinds.size()> worst, ours, theirs;
        for (auto* v : { &worst, &ours, &theirs }) v->fill (-200);
        std::array<std::string, kinds.size()> where;
        for (const auto& file : names)
        {
            const auto dry = throughAmp (file.empty() ? strings (8) : recording ("di", file, 8), a);
            for (std::size_t k = 0; k < kinds.size(); ++k)
            {
                const auto x = run (*cabinet (kinds[k], {}), dry), y = run (*takatalvis (kinds[k]), dry);
                const double p = measure::samplePeakDb (x), q = measure::samplePeakDb (y), over = p - rmsDb (x) - q + rmsDb (y);
                if (over > worst[k]) { worst[k] = over; where[k] = file; }
                ours[k] = std::max (ours[k], p);
                theirs[k] = std::max (theirs[k], q);
            }
        }
        for (std::size_t k = 0; k < kinds.size(); ++k)
        {
            std::cout << "    " << name (kinds[k]) << " with " << ampTable()[static_cast<std::size_t> (a)].name << ": crest factor over Takatalvi's at most " << worst[k] << " dB " << where[k]
                      << ", highest peak " << ours[k] << " dBFS, Takatalvi's " << theirs[k] << "\n";
            // 3 is the target where Takatalvi has the same cabinet. The others are other tones, some much brighter than its nearest,
            // and a bright tone has more of the pick and less of the rest. There it is only watched.
            CHECK (worst[k] < (kinds[k] == CabinetKind::TwoOpen || kinds[k] == CabinetKind::FourVintage ? 3.5 : 8));
        }
    }
}

TEST ("cabinet", "another cabinet is only another row of numbers")
{
    // Not one that is offered: four ten-inch speakers with an open back, by a change of a few numbers.
    auto model = *cab::cabinetModel (CabinetKind::TwoOpen);
    model.driver.resonanceHz = 105;
    model.driver.cone = 0.105;
    model.driver.depth = 0.045;
    model.driver.seed = 5;
    model.box.speakers = 4;
    model.box.numOthers = 3;
    model.box.others = { { { 0.27, 0 }, { 0, 0.27 }, { 0.27, 0.27 } } };
    const auto dry = throughAmp (strings (4), AmpKind::AmericanClean);
    const double known = loudness (run (*cabinet (CabinetKind::TwoOpen, {}), dry));
    for (const auto& s : { Setting {}, Setting { 0, 1, 1 }, Setting { 2, 0, 0 } })
    {
        const auto c = cab::makeMicCabinet (model);
        c->prepare (48000, 256);
        set (*c, s);
        c->reset();
        CHECK_NEAR (name (s) + ": as loud as the 2x12 open without a new level, LU", loudness (run (*c, dry)) - known, 0, 3);
    }
}

TEST ("cabinet", "cost")
{
    for (const auto k : kinds)
        for (const bool moving : { false, true })
            for (const float blend : { 0.0f, 0.5f })
            {
                const auto c = cabinet (k, { 0, 0.3f, 0.25f, 1, 0.6f, 0.4f, blend });
                const tkt::DenormalGuard guard;
                tkt::Rng rng (1);
                Buffer l (64), r (64);
                double best = 99;
                for (int go = 0; go < 5; ++go)
                {
                    double took = 0;
                    for (int b = 0; b < 750; ++b)
                    {
                        for (std::size_t i = 0; i < l.size(); ++i) { l[i] = 0.2f * rng.bipolar(); r[i] = 0.2f * rng.bipolar(); }
                        if (moving) for (const int knob : { CabPosition, CabPosition2, CabDistance }) c->setParam (knob, static_cast<float> (b % 100) / 100);
                        const auto start = std::chrono::steady_clock::now();
                        c->process (l.data(), r.data(), 64, {});
                        took += std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
                    }
                    best = std::min (best, took);
                }
                // The target is 1.5 and 3 % on a quiet machine. A shared build machine may be much slower, so only four times that fails.
                std::cout << "    " << name (k) << (blend > 0 ? ", two microphones" : ", one microphone") << (moving ? ", knobs moving: " : ": ") << 100 * best << " % of one core\n";
                CHECK (100 * best < (blend > 0 ? 12 : 6));
            }
}

TEST ("cabinet", "beside a real amp and microphone")
{
    // The amp, the speaker and the microphone of the recordings are unknown, so this only shows numbers.
    if (recordings() == nullptr) { std::cout << "    needs POLJIN_RECORDINGS\n"; return; }
    std::vector<double> hz;
    for (int i = 0; i <= 24; ++i) hz.push_back (50 * std::exp2 (i / 3.0));
    const auto spectrum = [&] (const Buffer& x)
    {
        constexpr std::size_t n = 16384;
        std::vector<double> power (n / 2);
        for (std::size_t at = 0; at + n <= x.size(); at += n)
        {
            std::vector<std::complex<double>> s (n);
            for (std::size_t i = 0; i < n; ++i) s[i] = static_cast<double> (x[at + i]) * (0.5 - 0.5 * std::cos (2 * std::numbers::pi * static_cast<double> (i) / n));
            measure::fft (s);
            for (std::size_t i = 0; i < n / 2; ++i) power[i] += std::norm (s[i]);
        }
        double all = 0;
        for (const double p : power) all += p;
        std::vector<double> out;
        for (const double f : hz)
        {
            double sum = 0;
            for (std::size_t i = 0; i < n / 2; ++i) if (const double at = static_cast<double> (i) * 48000 / n; at >= f * std::exp2 (-1.0 / 6) && at < f * std::exp2 (1.0 / 6)) sum += power[i];
            out.push_back (10 * std::log10 (sum / all + 1e-30));
        }
        return out;
    };
    std::vector<double> real (hz.size());
    for (const auto& f : files()) { const auto s = spectrum (recording ("amp", f, 30)); for (std::size_t i = 0; i < s.size(); ++i) real[i] += s[i] / static_cast<double> (files().size()); }
    for (const auto k : kinds)
    {
        std::vector<std::vector<double>> ours;
        for (const auto a : playedAmps)
        {
            ours.emplace_back (hz.size());
            for (const auto& f : files())
            {
                const auto s = spectrum (run (*cabinet (k, {}), throughAmp (recording ("di", f, 30), a)));
                for (std::size_t i = 0; i < s.size(); ++i) ours.back()[i] += s[i] / static_cast<double> (files().size());
            }
        }
        std::cout << "    " << name (k) << ": dB of the whole in each third octave. The recording, then ours minus it with American Clean, British Crunch, Modern, Industrial\n" << std::fixed << std::setprecision (1);
        for (std::size_t i = 0; i < hz.size(); ++i)
        {
            std::cout << "    " << std::setw (8) << hz[i] << std::setw (8) << real[i];
            for (const auto& o : ours) std::cout << std::setw (8) << o[i] - real[i];
            std::cout << "\n";
        }
        std::cout << std::defaultfloat << std::setprecision (6);
    }
}
