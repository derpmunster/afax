#pragma once
#include "engine/Engine.h"
#include "measure/Measure.h"
#include <tkt/Rng.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace testtools {

using Buffer = std::vector<float>;
struct Stereo { Buffer l, r; };

/** A plucked string by Karplus and Strong, about as loud as a guitar at the input: chords, single notes and rests. It
    stands in for a real guitar where the repository may not hold one. */
inline Buffer guitar (double seconds, double rate = 48000, float level = 0.35f)
{
    Buffer out (static_cast<std::size_t> (seconds * rate));
    tkt::Rng rng (7);
    const std::vector<std::vector<int>> strokes { { 40, 47, 52 }, { 64 }, { 67 }, { 45, 52, 57 }, {}, { 40 }, { 71, 74 }, { 43, 50, 55, 59, 62, 67 } };
    const auto length = static_cast<std::size_t> (0.45 * rate);
    for (std::size_t s = 0; s * length < out.size(); ++s)
        for (const int note : strokes[s % strokes.size()])
        {
            const double period = rate / (440.0 * std::pow (2.0, (note - 69) / 12.0));
            Buffer line (static_cast<std::size_t> (period));
            float soft = 0;
            for (auto& v : line) v = soft += 0.35f * (rng.bipolar() - soft);
            const std::size_t end = std::min (out.size(), (s + 2) * length);
            std::size_t at = 0;
            for (std::size_t i = s * length; i < end; ++i)
            {
                const std::size_t next = (at + 1) % line.size();
                const float v = line[at];
                line[at] = 0.998f * (0.5f * v + 0.5f * line[next]);
                at = next;
                const float left = static_cast<float> (end - i) / static_cast<float> (0.02 * rate);
                out[i] += level * v * std::min (1.0f, left);
            }
        }
    return out;
}

/** All of `in` through an engine, `block` samples at a time. */
inline Stereo play (poljin::Engine& e, const Buffer& in, int block = 256, poljin::Transport t = { 120, 0, true })
{
    Stereo out { in, in };
    for (std::size_t at = 0; at < in.size(); at += static_cast<std::size_t> (block))
    {
        const auto n = std::min (in.size() - at, static_cast<std::size_t> (block));
        auto now = t;
        now.beat += static_cast<double> (at) * t.bpm / (60 * 48000.0);
        e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (n), now);
    }
    return out;
}

inline poljin::BoardOrder board (std::string_view text)
{
    std::string why;
    const auto b = poljin::parseBoard (text, why);
    if (! b) throw std::runtime_error (why);
    return *b;
}

inline double rmsDb (const Buffer& x) { return tkt::measure::rmsDb (x); }

} // namespace testtools
