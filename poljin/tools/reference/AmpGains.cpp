// What Gain does on every amp, from 0 to 1: loudness on recorded guitar behind the usual cabinet, distortion of a note, and clicks.
// Built by hand, like PedalLevels.cpp:
//   g++ -std=c++20 -O2 -ffp-contract=off -Isrc -Itests -Itools -Itakatalvi/include -Itakatalvi/src tools/reference/AmpGains.cpp \
//       <build>/libpoljin_engine.a <build>/tests/libpoljin_measure.a -o amp_gains
//   ./amp_gains <folder of direct recordings> [amp number ...]
#include "Tools.h"
#include "drive/Amps.h"
#include "measure/Wav.h"
#include <array>
#include <cstdio>
#include <filesystem>

using namespace poljin;
using testtools::Buffer;
namespace measure = tkt::measure;

static Buffer through (AmpKind k, float gain, Buffer x)
{
    const auto p = makeAmp (k);
    p->prepare (48000, 256);
    p->setParam (AmpGain, gain);
    p->reset();
    const Buffer clean = x;
    Buffer r = x;
    tkt::Context c;
    for (std::size_t at = 0; at < x.size(); at += 256)
    {
        c.clean = clean.data() + at;
        p->process (x.data() + at, r.data() + at, static_cast<int> (std::min<std::size_t> (256, x.size() - at)), c);
    }
    return x;
}
static Buffer note (double hz, double peak, double seconds, double dies)
{
    Buffer x (static_cast<std::size_t> (48000 * seconds));
    for (std::size_t i = 0; i < x.size(); ++i) { const double t = static_cast<double> (i) / 48000; x[i] = static_cast<float> (peak * std::sin (2 * M_PI * hz * t) * std::exp (-dies * t)); }
    return x;
}
/** All harmonics against the first, in per cent. */
static double distortion (const Buffer& y, double hz)
{
    double first = 0, others = 0;
    for (int h = 1; h <= 20; ++h)
    {
        double a = 0, b = 0;
        for (std::size_t i = y.size() - 24000; i < y.size(); ++i) { const double w = 2 * M_PI * hz * h * static_cast<double> (i) / 48000; a += y[i] * std::cos (w); b += y[i] * std::sin (w); }
        (h == 1 ? first : others) += a * a + b * b;
    }
    return 100 * std::sqrt (others / first);
}

int main (int argc, char** argv)
{
    std::vector<Buffer> takes;
    std::vector<std::filesystem::path> files;
    for (const auto& f : std::filesystem::directory_iterator (argv[1])) if (f.path().filename().string().starts_with ("P3")) files.push_back (f.path());
    std::sort (files.begin(), files.end());
    for (const auto& f : files)
    {
        auto x = tkt::readWav (f.string()).channels[0];
        if (x.size() > 48000 * 8) x.resize (48000 * 8);
        const double by = std::pow (10, (-18 - testtools::rmsDb (x)) / 20);
        for (auto& v : x) v *= static_cast<float> (by);
        takes.push_back (x);
    }
    std::vector<int> amps;
    for (int i = 2; i < argc; ++i) amps.push_back (std::atoi (argv[i]));
    if (amps.empty()) for (int i = 0; i < kNumAmps; ++i) amps.push_back (i);
    for (const int a : amps)
    {
        std::printf ("%s\n gain   LUFS   distortion of 110 and 440 Hz, -18 dBFS rms   of 220 Hz at -30, %%   clicks of a dying note, of 43 notes with any\n", std::string (ampTable()[static_cast<std::size_t> (a)].name).c_str());
        for (const float g : { 0.0f, 0.05f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.75f, 0.8f, 0.9f, 1.0f })
        {
            double loud = 0;
            for (const auto& x : takes)
            {
                Engine e;
                e.setParam (ParamId::AmpModel, static_cast<float> (a));
                e.setParam (ParamId::AmpGain, g);
                e.prepare (48000, 256);
                const auto y = testtools::play (e, x);
                const std::vector<measure::Signal> both { y.l, y.r };
                loud += measure::loudness (both, 48000).value_or (-99) / static_cast<double> (takes.size());
            }
            const auto kind = static_cast<AmpKind> (a);
            const auto thd = [&] (double hz, double peak) { return distortion (through (kind, g, note (hz, peak, 1.5, 0)), hz); };
            int clicks = 0, notes = 0;
            for (int n = 40; n < 83; ++n)
            {
                const double hz = 440 * std::pow (2, (n - 69) / 12.0);
                int here = 0;
                for (const auto& c : measure::clicks (through (kind, g, note (hz, 0.35, 6, 0.9)), 48000)) here += c.seconds > 0.005;
                clicks += here;
                notes += here > 0;
            }
            std::printf (" %.2f  %6.1f   %6.2f  %6.2f   %6.2f   %d, %d\n", static_cast<double> (g), loud, thd (110, 0.178), thd (440, 0.178), thd (220, 0.0447), clicks, notes);
            std::fflush (stdout);
        }
    }
}
