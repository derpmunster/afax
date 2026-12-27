// kit_tracks <kit number> <out folder> < events: plays a NiilBongo multitrack kit, with each of its eight tracks in a
// file of its own (kit1.wav to kit8.wav, 48 kHz, 32-bit float, stereo). An event is "seconds pad velocity".
// NiilBongo is Eetu's drum synth; its engine is in the TapparSAW repository. make_kit_loops.py builds and runs this.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include "niilbongo/engine/Drums.h"
#include "niilbongo/engine/KitSwitch.h"

static bool writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, uint32_t rate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
        return false;
    const auto bytes = (uint32_t) l.size() * 8;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f);
    u32 (36 + bytes);
    std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (3); u16 (2); u32 (rate); u32 (rate * 8); u16 (8); u16 (32);
    std::fwrite ("data", 1, 4, f);
    u32 (bytes);
    for (size_t i = 0; i < l.size(); ++i)
    {
        const float pair[2] = { l[i], r[i] };
        std::fwrite (pair, 4, 2, f);
    }
    return std::fclose (f) == 0;
}

int main (int argc, char** argv)
{
    if (argc != 3)
        return 1;
    constexpr int rate = 48000, block = 32, seconds = 24;
    static nb::Drums drums;
    drums.setSampleRate (rate);
    drums.offline = true;
    nb::switchKit (drums, nb::factoryKit (std::atoi (argv[1])), 1);
    drums.makeReady();
    drums.setTempo (120.0);

    struct Event { double at; int pad; float velocity; };
    std::vector<Event> events;
    for (Event e; std::cin >> e.at >> e.pad >> e.velocity;)
        events.push_back (e);
    // The main output and eight tracks, two channels each.
    std::vector<std::vector<float>> out (18, std::vector<float> (seconds * rate + block));
    size_t next = 0;
    for (int at = 0; at < seconds * rate; at += block)
    {
        for (; next < events.size() && events[next].at * rate < at + block; ++next)
            drums.trigger (events[next].pad, events[next].velocity);
        float* channels[18];
        for (size_t c = 0; c < out.size(); ++c)
            channels[c] = out[c].data() + at;
        drums.render (channels, 9, block);
    }
    bool good = true;
    for (size_t t = 1; t <= 8; ++t)
    {
        out[2 * t].resize (seconds * rate);
        out[2 * t + 1].resize (seconds * rate);
        good = writeWav (std::string (argv[2]) + "/kit" + std::to_string (t) + ".wav", out[2 * t], out[2 * t + 1], rate) && good;
    }
    return good ? 0 : 1;
}
