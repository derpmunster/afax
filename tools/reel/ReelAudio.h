#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cstdio>
#include <vector>

/** Sound for the demo reel: loading and mixing loops, loudness and spectra. */
namespace afax::reel
{

constexpr double sr = 48000.0;
constexpr int fps = 30;
constexpr int frameSamples = (int) sr / fps;   // 1600
constexpr double bpm = 120.0;
constexpr double beat = 60.0 / bpm;            // 0.5 s
constexpr double bar = 4.0 * beat;             // 2 s = 60 frames
constexpr int barFrames = (int) (bar * fps);
constexpr int barSamples = barFrames * frameSamples;
constexpr double sourceLufs = -18.0;           // every source is played at this loudness

struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n = 0) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    int size() const { return (int) l.size(); }
    void gain (float g) { for (auto* ch : { &l, &r }) for (auto& v : *ch) v *= g; }
};

/** Reads any audio file ffmpeg understands as 48 kHz stereo float. */
inline Stereo loadAudio (const juce::File& f)
{
    const auto cmd = "ffmpeg -loglevel error -i \"" + f.getFullPathName() + "\" -f f32le -ac 2 -ar 48000 -";
    FILE* pipe = popen (cmd.toRawUTF8(), "r");
    Stereo s;
    if (pipe == nullptr)
        return s;
    float frame[2];
    while (std::fread (frame, sizeof (float), 2, pipe) == 2)
    {
        s.l.push_back (frame[0]);
        s.r.push_back (frame[1]);
    }
    pclose (pipe);
    return s;
}

/** Adds loops up; shorter ones repeat. */
inline Stereo mix (std::initializer_list<std::pair<const Stereo*, float>> parts)
{
    int n = 0;
    for (auto& [s, g] : parts)
        n = std::max (n, s->size());
    Stereo out (n);
    for (auto& [s, g] : parts)
        for (int i = 0; i < n && s->size() > 0; ++i)
        {
            out.l[(size_t) i] += g * s->l[(size_t) (i % s->size())];
            out.r[(size_t) i] += g * s->r[(size_t) (i % s->size())];
        }
    return out;
}

/** A loop as a small speaker or a cheap microphone hears it: nothing below `hz`. It goes round once
    before it counts, so it still repeats without a seam. */
inline Stereo withoutLows (const Stereo& in, float hz)
{
    Stereo out (in.size());
    for (auto [from, to] : { std::pair { &in.l, &out.l }, { &in.r, &out.r } })
    {
        juce::dsp::IIR::Filter<float> steep[2];
        for (auto& f : steep)
            f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, hz);
        for (int round = 0; round < 2; ++round)
            for (size_t i = 0; i < from->size(); ++i)
                (*to)[i] = steep[1].processSample (steep[0].processSample ((*from)[i]));
    }
    return out;
}

/** BS.1770's two filters for one channel at 48 kHz: feed samples, get K-weighted ones. */
struct KWeighting
{
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
    double operator() (double x) noexcept
    {
        const double y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2
                         + 1.69065929318241 * y1 - 0.73248077421585 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        const double z = y - 2.0 * u1 + u2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
        u2 = u1; u1 = y; z2 = z1; z1 = z;
        return z;
    }
};

/** Loudness in LUFS of the samples where `counts` says so, without gating. */
template <typename Counts>
double loudnessWhere (const Stereo& s, Counts&& counts)
{
    double sum = 0.0;
    int n = 0;
    KWeighting kl, kr;
    for (int i = 0; i < s.size(); ++i)
    {
        const double a = kl (s.l[(size_t) i]), b = kr (s.r[(size_t) i]);
        if (counts (i))
        {
            sum += a * a + b * b;
            ++n;
        }
    }
    return n > 0 ? -0.691 + 10.0 * std::log10 (std::max (1.0e-12, sum / n)) : -100.0;
}

inline double loudness (const Stereo& s, int from = 0, int to = 0x7fffffff)
{
    return loudnessWhere (s, [=] (int i) { return i >= from && i < to; });
}

/** Power spectra of both channels around one moment. */
class Spectrum
{
public:
    explicit Spectrum (int order) : fft (order), size (1 << order), window ((size_t) size), in ((size_t) size), out ((size_t) size)
    {
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
    }

    /** Left and right go through one transform, as the real and the imaginary part. */
    void read (const Stereo& s, int centre)
    {
        for (int i = 0; i < size; ++i)
        {
            const int k = centre - size / 2 + i;
            const bool inside = k >= 0 && k < s.size();
            in[(size_t) i] = inside ? juce::dsp::Complex<float> (s.l[(size_t) k], s.r[(size_t) k]) * window[(size_t) i] : juce::dsp::Complex<float>();
        }
        fft.perform (in.data(), out.data(), false);
    }

    int bins() const { return size / 2; }
    float frequency (int bin) const { return (float) (bin * sr / size); }
    float left (int k) const { return std::norm (out[(size_t) k] + std::conj (out[(size_t) (size - k)])) * 0.25f; }
    float right (int k) const { return std::norm (out[(size_t) k] - std::conj (out[(size_t) (size - k)])) * 0.25f; }
    float both (int k) const { return 0.5f * (std::norm (out[(size_t) k]) + std::norm (out[(size_t) (size - k)])); }

    /** Mean power between two frequencies, read between the bins when they lie closer than one bin. */
    float between (float low, float high) const
    {
        const float a = low * (float) size / (float) sr, b = high * (float) size / (float) sr;
        if (b - a < 1.0f)
        {
            const float at = juce::jlimit (1.0f, (float) bins() - 2.0f, 0.5f * (a + b));
            const int k = (int) at;
            return both (k) + (at - (float) k) * (both (k + 1) - both (k));
        }
        const int from = std::max (1, juce::roundToInt (a)), to = std::min (bins() - 1, std::max (from + 1, juce::roundToInt (b)));
        float sum = 0.0f;
        for (int k = from; k < to; ++k)
            sum += both (k);
        return sum / (float) std::max (1, to - from);
    }

private:
    juce::dsp::FFT fft;
    int size;
    std::vector<float> window;
    std::vector<juce::dsp::Complex<float>> in, out;
};

} // namespace afax::reel
