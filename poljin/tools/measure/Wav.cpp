#include "Wav.h"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace tkt {

static void put (std::string& s, std::uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; ++i) s += static_cast<char> ((v >> (8 * i)) & 0xffu);
}

static std::uint32_t get (const std::string& s, std::size_t at, int bytes)
{
    if (at + static_cast<std::size_t> (bytes) > s.size()) throw std::runtime_error ("the WAV file ends too early");
    std::uint32_t v = 0;
    for (int i = 0; i < bytes; ++i)
        v |= static_cast<std::uint32_t> (static_cast<unsigned char> (s[at + static_cast<std::size_t> (i)])) << (8 * i);
    return v;
}

std::string wavBytes (const Audio& a)
{
    const auto channels = static_cast<std::uint32_t> (a.channels.size());
    const auto frames = channels == 0 ? 0 : a.channels[0].size();
    const auto size = static_cast<std::uint64_t> (frames) * channels * 4;
    if (size > std::numeric_limits<std::uint32_t>::max() - 100) throw std::runtime_error ("too long for a WAV file");
    const auto bytes = static_cast<std::uint32_t> (size);
    const auto rate = static_cast<std::uint32_t> (a.sampleRate);

    std::string s;
    s.reserve (bytes + 64);
    s += "RIFF"; put (s, 4 + 24 + 12 + 8 + bytes, 4); s += "WAVE";
    s += "fmt "; put (s, 16, 4); put (s, 3, 2); put (s, channels, 2); put (s, rate, 4); put (s, rate * channels * 4, 4); put (s, channels * 4, 2); put (s, 32, 2);
    s += "fact"; put (s, 4, 4); put (s, static_cast<std::uint32_t> (frames), 4);
    s += "data"; put (s, bytes, 4);
    for (std::size_t i = 0; i < frames; ++i)
        for (const auto& c : a.channels)
            put (s, std::bit_cast<std::uint32_t> (c[i]), 4);
    return s;
}

Audio readWav (const std::string& path)
{
    const auto s = readFile (path);
    if (s.size() < 12 || s.compare (0, 4, "RIFF") != 0 || s.compare (8, 4, "WAVE") != 0)
        throw std::runtime_error (path + ": not a WAV file");

    Audio a;
    std::uint32_t format = 0, channels = 0, bits = 0;
    for (std::size_t at = 12; at + 8 <= s.size();)
    {
        const auto id = s.substr (at, 4);
        std::size_t size = get (s, at + 4, 4);
        at += 8;
        if (id == "fmt ")
        {
            format = get (s, at, 2); channels = get (s, at + 2, 2); bits = get (s, at + 14, 2);
            a.sampleRate = static_cast<int> (get (s, at + 4, 4));
            if (format == 0xfffe) format = get (s, at + 24, 2);
        }
        else if (id == "data")
        {
            const bool isFloat = format == 3 && bits == 32;
            if (channels == 0 || a.sampleRate <= 0 || ! (isFloat || (format == 1 && (bits == 16 || bits == 24 || bits == 32))))
                throw std::runtime_error (path + ": only 16, 24 and 32-bit PCM and 32-bit float are supported");
            size = std::min (size, s.size() - at);
            const auto width = bits / 8;
            const auto frames = size / (width * channels);
            a.channels.assign (channels, std::vector<float> (frames));
            for (std::size_t i = 0; i < frames; ++i)
                for (std::uint32_t c = 0; c < channels; ++c)
                {
                    const auto raw = get (s, at + (i * channels + c) * width, static_cast<int> (width));
                    a.channels[c][i] = isFloat ? std::bit_cast<float> (raw)
                                               : static_cast<float> (static_cast<std::int32_t> (raw << (32 - bits)) / 2147483648.0);
                }
            return a;
        }
        at += size + (size & 1);
    }
    throw std::runtime_error (path + ": no audio in it");
}

std::string readFile (const std::string& path)
{
    std::ifstream in (path, std::ios::binary);
    std::string s { std::istreambuf_iterator<char> (in), std::istreambuf_iterator<char>() };
    if (! in) throw std::runtime_error ("cannot read " + path);
    return s;
}

void writeFile (const std::string& path, const std::string& bytes)
{
    std::ofstream out (path, std::ios::binary | std::ios::trunc);
    out.write (bytes.data(), static_cast<std::streamsize> (bytes.size()));
    out.close();
    if (! out) throw std::runtime_error ("cannot write " + path);
}

} // namespace tkt
