// poljin_render in.wav out.wav [board="pakkanen.1 | kaiku.1 usva.1"] [<parameter ID>=<value> ...] [bpm=120] [tail=2] [block=64]
//                [at=<seconds>:<parameter ID>=<value> ...] [at=<seconds>:board=<board>]
// Plays a recording through Poljin and writes 32-bit float, lined up with the input (the latency is taken off).
//                [quick="space: ped_usva_1_blend +0.5"] [quick=usual] [quick_space=0.8 ...] [file=<a ready board>] [at=<seconds>:file=<a ready board>]
// A ready board sets everything but the input, the tuner and the bypass, as in the plugin. What follows it counts on top of it.
// Values are plain: dB, 0 to 1 for a knob, the number of a place in a menu.
// poljin_render --cost in.wav [...] prints the share of one core instead, at 48 kHz and `block` samples.
#include "engine/BoardFile.h"
#include "engine/Engine.h"
#include "measure/Measure.h"
#include "measure/Wav.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace poljin;

struct Step { double at; std::string id, value; };

static void apply (Engine& e, const std::string& id, const std::string& value)
{
    if (id == "board")
    {
        std::string why;
        const auto b = parseBoard (value, why);
        if (! b) throw std::runtime_error (why);
        e.setBoard (*b);
        return;
    }
    if (id == "quick")
    {
        std::string why;
        const auto map = parseQuick (value, why);
        if (! map && value != "usual") throw std::runtime_error (why);
        e.setQuick (value == "usual" ? std::nullopt : map);
        return;
    }
    if (id == "file")
    {
        std::ifstream in (value, std::ios::binary);
        if (! in) throw std::runtime_error ("can't read " + value);
        std::string why;
        const auto b = parseBoardFile (std::string (std::istreambuf_iterator<char> (in), {}), why);
        if (! b) throw std::runtime_error (value + ", " + why);
        e.setBoard (b->order, b->quick);
        const auto wanted = [&] (std::string_view which, float def) { for (const auto& [name, v] : b->values) if (name == which) return v; return def; };
        for (const auto& p : paramTable()) if (! keptByBoards (p.id)) e.setParam (p.param, wanted (p.id, p.def));
        for (std::size_t k = 0; k < pedalParams().size(); ++k) e.setPedalParam (static_cast<int> (k), wanted (pedalParams()[k].id, pedalParams()[k].def));
        return;
    }
    const float v = std::stof (value);
    if (const int k = findPedalParam (id); k >= 0) { e.setPedalParam (k, v); return; }
    for (const auto& p : paramTable()) if (p.id == id) { e.setParam (p.param, v); return; }
    throw std::runtime_error ("there is no parameter called " + id);
}

int main (int argc, char** argv)
try
{
    std::vector<std::string> files;
    std::vector<Step> steps;
    double bpm = 120, tail = 2;
    int block = 64;
    bool cost = false;
    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--cost") { cost = true; continue; }
        const auto cut = a.find ('=');
        if (cut == std::string::npos) { files.push_back (a); continue; }
        auto key = a.substr (0, cut), value = a.substr (cut + 1);
        if (key == "bpm") bpm = std::stod (value);
        else if (key == "tail") tail = std::stod (value);
        else if (key == "block") block = std::stoi (value);
        else if (key == "at")
        {
            const auto colon = value.find (':'), eq = value.find ('=');
            steps.push_back ({ std::stod (value.substr (0, colon)), value.substr (colon + 1, eq - colon - 1), value.substr (eq + 1) });
        }
        else steps.push_back ({ -1, key, value });
    }
    if (files.size() != (cost ? 1u : 2u)) throw std::runtime_error ("needs an input and an output, see tools/Render.cpp");
    std::stable_sort (steps.begin(), steps.end(), [] (const Step& a, const Step& b) { return a.at < b.at; });

    auto audio = tkt::readWav (files[0]);
    if (audio.channels.size() == 1) audio.channels.push_back (audio.channels[0]);
    audio.channels.resize (2);
    const auto length = audio.channels[0].size();
    Engine e;
    std::size_t next = 0;
    for (; next < steps.size() && steps[next].at < 0; ++next) apply (e, steps[next].id, steps[next].value);
    e.prepare (audio.sampleRate, block);
    const auto late = static_cast<std::size_t> (e.latencySamples());
    for (auto& c : audio.channels) c.resize (length + static_cast<std::size_t> (tail * audio.sampleRate) + late, 0.0f);

    auto &l = audio.channels[0], &r = audio.channels[1];
    const auto start = std::chrono::steady_clock::now();
    for (std::size_t at = 0; at < l.size(); at += static_cast<std::size_t> (block))
    {
        for (; next < steps.size() && steps[next].at * audio.sampleRate <= static_cast<double> (at); ++next) apply (e, steps[next].id, steps[next].value);
        const auto n = std::min (l.size() - at, static_cast<std::size_t> (block));
        e.process (l.data() + at, r.data() + at, static_cast<int> (n), { bpm, static_cast<double> (at) * bpm / (60.0 * audio.sampleRate), true });
    }
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    if (cost)
    {
        std::cout << 100 * took * audio.sampleRate / static_cast<double> (l.size()) << " % of one core, latency " << late << " samples\n";
        return 0;
    }
    for (auto& c : audio.channels) c.erase (c.begin(), c.begin() + static_cast<std::ptrdiff_t> (late));
    tkt::writeFile (files[1], tkt::wavBytes (audio));
    const std::vector<std::span<const float>> both { l, r };
    std::cout << files[1] << ": " << tkt::measure::loudness (both, audio.sampleRate).value_or (-99) << " LUFS, peak " << std::max (tkt::measure::samplePeakDb (l), tkt::measure::samplePeakDb (r)) << " dBFS\n";
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << e.what() << "\n";
    return 1;
}
