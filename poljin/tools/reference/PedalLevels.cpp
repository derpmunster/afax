#include "drive/Blues.h"
#include "drive/Boost.h"
#include "drive/Box.h"
#include "drive/Gold.h"
#include "drive/Octave.h"
#include "drive/PedalRig.h"
#include "drive/Rodent.h"
#include "drive/Round.h"
#include "drive/Wall.h"
#include "measure/Wav.h"
#include <cstdio>
#include <filesystem>

// Writes kLoud of each mode of Pakkanen, Ahjo and Halla that runs in a PedalRig: how much louder it makes a guitar at -18 dBFS rms,
// against each knob, as the mean of the takes. Built by hand, from the folder poljin, with the measuring library of a build:
//   c++ -std=c++20 -O2 -ffp-contract=off -Isrc -Itakatalvi/include -Itakatalvi/src -Itools tools/reference/PedalLevels.cpp <build>/tests/libpoljin_measure.a <build>/libpoljin_engine.a
//   POLJIN_DI=<folder of recorded guitar> ./a.out

using namespace poljin::drive;
using Takes = std::vector<std::vector<float>>;

template <typename Circuit>
static double loud (const typename Circuit::Knobs& k, const Takes& takes)
{
    double db = 0; // the mean of what each take gives, or the takes with high peaks would have it all
    for (const auto& x : takes)
    {
        double in = 0, out = 0;
        tkt::drive::DriveFine fine;
        fine.prepare (48000);
        Couple jack;
        jack.set (20, 510, 1e6 / 48000);
        Circuit c;
        c.prepare (48000, fine.rate());
        c.tune (k, 0, fine.times());
        c.clear();
        for (const float v : x)
        {
            const D2 a = jack (D2 (static_cast<double> (v))), y = c.after (fine (a * D2 (1.5), [&] (D2 s) { return c.step (s); }));
            in += a.left() * a.left() * 1.5 * 1.5;
            out += y.left() * y.left();
        }
        db += 10 * std::log10 (out / in) / static_cast<double> (takes.size());
    }
    return db;
}
template <typename Circuit>
static void table (const char* name, tkt::PedalType type, const Takes& takes)
{
    typename Circuit::Knobs rest {};
    for (std::size_t i = 0; i < rest.size(); ++i) rest[i] = static_cast<double> (tkt::pedalInfo (type).knobs[i].def);
    std::printf ("%s\n    static constexpr Loud<%zu> kLoud { {\n", name, rest.size());
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        std::printf ("        { ");
        for (int at = 0; at <= 8; ++at)
        {
            auto k = rest;
            k[i] = at * at / 64.0;
            std::printf ("%.1f%s", loud<Circuit> (k, takes), at < 8 ? ", " : " },\n");
        }
    }
    std::printf ("    } };\n");
    std::fflush (stdout);
}

int main()
{
    Takes takes;
    const char* folder = std::getenv ("POLJIN_DI");
    if (folder == nullptr) { std::printf ("POLJIN_DI is not set\n"); return 1; }
    for (const auto& f : std::filesystem::directory_iterator (folder))
        if (f.path().filename().string().starts_with ("P3_"))
        {
            auto x = tkt::readWav (f.path().string()).channels[0];
            x.resize (std::min (x.size(), std::size_t (48000 * 8)));
            double power = 0;
            for (const float v : x) power += v * v / static_cast<double> (x.size());
            for (auto& v : x) v *= static_cast<float> (std::pow (10, -18 / 20.0) / std::sqrt (power));
            takes.push_back (std::move (x));
        }
    using T = tkt::PedalType;
    table<GoldCircuit> ("Gold", T::Pakkanen, takes);
    table<BluesCircuit> ("Blues", T::Pakkanen, takes);
    table<BoostCircuit> ("Boost", T::Pakkanen, takes);
    table<RodentCircuit> ("Rodent", T::Ahjo, takes);
    table<BoxCircuit> ("Box", T::Ahjo, takes);
    table<RoundCircuit> ("Round", T::Halla, takes);
    table<WallCircuit> ("Wall", T::Halla, takes);
    table<OctaveCircuit> ("Octave", T::Halla, takes);
}
