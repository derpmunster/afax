// Measures every effect and every factory preset. Not part of a normal build:
//   cmake --build build --target afax_audit
//   afax_audit [--loop mix.wav] stack                          chains against separate instances: CPU, resting, memory
//   afax_audit [--loop mix.wav] cost [rate=96000] [block=64] [key|stacks|name ...]   CPU, slowest blocks and memory of every
//                                                               default, preset and stack, or only of some effects or names;
//                                                               seconds=0.2 passes=1 is enough for a profiler; silence=12
//                                                               measures what they take when the track has been silent for so long
//   afax_audit [--loop mix.wav] rest [rate=96000] [block=64] [silence=60] [part=1/4] [key|stacks|name ...]   music, a pause of 20
//                                                               seconds and the music again: when each sound rests, and how far
//                                                               it is from never having rested once the music is back
//   afax_audit [--loop mix.wav] fx [key or name=value ...]      CPU, level, latency, aliasing, zipper noise, mono, tail; of some
//                                                               effects only, or with other settings than the defaults
//   afax_audit [--loop mix.wav] rates [key ...]                 how much an effect's sound differs at 44.1 and 96 kHz from 48 kHz;
//                                                               with keys, for every preset of those effects; part=1/4 is a
//                                                               quarter of them, to run four at the same time
//   afax_audit [--loop mix.wav] blocks [key ...]                the same for blocks of 32 and 1024 samples against 256
//   afax_audit [--loop mix.wav] presets                         level and peak of every preset, exact duplicates
//   afax_audit [--loop mix.wav] render <out.f32> [rate=96000] [seconds=4] [only=key]   every default and preset as raw floats,
//                                                               to compare two versions of the plugin sample by sample; one
//                                                               second at 48 kHz unless you say more
//   afax_audit [--loop mix.wav] renderstacks <out.f32>          the same with every stack
//   afax_audit [--loop mix.wav] wander <out.f32> <effect key> <first> <count>   the same with random presets, controls that
//                                                               move, buffer sizes, sample rates and keys, one number per tour
//   afax_audit [--loop mix.wav] probe <effect key> <param> <value> ...   one setting
// With sound=1 in front of the mode, all but fx, cost and stack play every effect as a project from v1.0.0 does.
#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "Presets.h"
#include "StackPresets.h"
#include "effects/EffectRegistry.h"
#include <chrono>
#include <ctime>
#include <functional>
#if defined(__GLIBC__)
 #include <malloc.h>
#endif
#include <cmath>
#include <iostream>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <set>
using namespace afax;

static bool asFromV1 = false; // sound=1

/** After a preset or a stack has been loaded, which brings the latest sound. */
static void giveItsSound (AfaxProcessor& p)
{
    if (asFromV1)
        for (const auto& unit : p.getStack().getLayout())
            for (const auto& e : unit->getEffectHost().all())
                e->setSound (Effect::Sound::v1);
}

static void setP (AfaxProcessor& p, const juce::String& id, float v)
{
    if (auto* prm = p.getState().getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    p.serviceEffects();
}
static juce::String key (EffectId id) { auto k = getEffectInfo (id).key; return juce::String (k.data(), k.size()); }

/** Bytes in use on the heap; only Linux says it this simply. */
static long heapInUse()
{
   #if defined(__GLIBC__)
    const auto m = mallinfo2();
    return (long) (m.uordblks + m.hblkhd);
   #else
    return 0;
   #endif
}

struct Rig
{
    AfaxProcessor p;
    double sr; int block;
    Rig (double s, int b) : sr (s), block (b) { p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block); }
    void select (EffectId id)
    {
        setP (p, ParamIDs::effect, (float) id);
        run (nullptr, (int) (0.1 * sr));
        p.serviceEffects();
    }
    // process in/out (in may be null = silence); out may be null
    void run (const juce::AudioBuffer<float>* in, int len, juce::AudioBuffer<float>* out = nullptr, int inOffset = 0, std::function<void(int)> perBlock = {})
    {
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        for (int pos = 0; pos < len; pos += block)
        {
            const int n = std::min (block, len - pos);
            juce::AudioBuffer<float> bb (b.getArrayOfWritePointers(), 2, n);
            bb.clear();
            if (in) for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < n; ++i) bb.setSample (ch, i, in->getSample (ch % in->getNumChannels(), (inOffset + pos + i) % in->getNumSamples()));
            if (perBlock) perBlock (pos);
            p.processBlock (bb, m);
            if (out) for (int ch = 0; ch < 2; ++ch) out->copyFrom (ch, pos, bb, ch, 0, n);
        }
    }
};

static double rmsDb (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
{
    if (len < 0) len = b.getNumSamples() - start;
    double s = 0; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < len; ++i) { double v = b.getSample (ch, start + i); s += v * v; }
    return 10 * std::log10 (s / (2.0 * len) + 1e-30);
}
static double peakDb (const juce::AudioBuffer<float>& b, int start = 0)
{
    float pk = 0; for (int ch = 0; ch < 2; ++ch) for (int i = start; i < b.getNumSamples(); ++i) pk = std::max (pk, std::abs (b.getSample (ch, i)));
    return juce::Decibels::gainToDecibels (pk, -200.0f);
}

// Aliasing: sine at f, measure energy below 20 kHz that is not at a harmonic (within ±6 bins),
// relative to the energy that is. Above 20 kHz nobody hears it.
static double aliasDb (const juce::AudioBuffer<float>& out, int start, double sr, double f)
{
    const int order = 15, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) 2 * N, 0.0f);
    for (int i = 0; i < N; ++i)
    {
        // 4-term Blackman-Harris window
        const double a0 = 0.35875, a1 = 0.48829, a2 = 0.14128, a3 = 0.01168; const double x = 2 * juce::MathConstants<double>::pi * i / (N - 1);
        const double bh = a0 - a1 * std::cos (x) + a2 * std::cos (2 * x) - a3 * std::cos (3 * x);
        d[(size_t) i] = (float) (out.getSample (0, start + i) * bh);
    }
    fft.performFrequencyOnlyForwardTransform (d.data());
    const double binHz = sr / N;
    double harm = 0, other = 0;
    for (int k = 2; k < N / 2; ++k)
    {
        const double hz = k * binHz; const double pw = (double) d[(size_t) k] * d[(size_t) k];
        if (hz < 20.0 || hz > 20000.0) continue;
        bool isH = false;
        for (int h = 1; h * f < sr / 2; ++h) if (std::abs (hz - h * f) < 6 * binHz) { isH = true; break; }
        (isH ? harm : other) += pw;
    }
    return 10 * std::log10 (other / (harm + 1e-30) + 1e-30);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::String loop = "fullmix.wav";
    if (argc > 2 && juce::String (argv[1]) == "--loop")
    {
        loop = argv[2];
        argc -= 2;
        argv += 2;
    }
    if (argc > 1 && juce::String (argv[1]) == "sound=1")
    {
        asFromV1 = true;
        --argc;
        ++argv;
    }
    const juce::String mode = argc > 1 ? argv[1] : "all";
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    juce::AudioBuffer<float> mixLoop;
    if (auto r = std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (loop))))
    { mixLoop.setSize (2, (int) r->lengthInSamples); r->read (&mixLoop, 0, (int) r->lengthInSamples, 0, true, true); }
    else if (mode != "all" && mode != "fx")
    {
        std::cerr << "No sound in " << loop << ": name a WAV file with --loop before the mode.\n";
        return 1;
    }

    if (mode == "all" || mode == "fx")
    {
        juce::StringArray wanted;
        std::vector<std::pair<juce::String, float>> settings;
        for (int k = 2; k < argc; ++k)
        {
            const juce::String a (argv[k]);
            wanted.add (a.upToFirstOccurrenceOf (a.containsChar ('.') ? "." : "=", false, false));
            if (a.containsChar ('='))
                settings.emplace_back (a.upToFirstOccurrenceOf ("=", false, false), a.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        }
        auto choose = [&settings] (Rig& r, EffectId id)
        {
            r.select (id);
            setP (r.p, ParamIDs::gainMatch, 0);
            for (const auto& [name, value] : settings)
                setP (r.p, name, value);
            if (! settings.empty())
                r.p.prepareToPlay (r.sr, r.block);
        };
        std::cout << "effect\tcpu%@64\tcpuMax%blk\tdefaultGainDb\trepLat\tmeasLat\talias7k@44\talias7k@96\tzipperDb\tmonoSideDb\ttailRep\ttail-90\tsilentCpu%\n";
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            if (! wanted.isEmpty() && ! wanted.contains (key (id)))
                continue;
            // CPU at 48k/64
            Rig r (48000, 64);
            choose (r, id);
            juce::Random rng (1);
            juce::AudioBuffer<float> nz (2, 48000 * 4);
            // pink-ish: filtered white
            float s0 = 0, s1 = 0;
            for (int i = 0; i < nz.getNumSamples(); ++i) { const float w = rng.nextFloat() * 2 - 1; s0 = 0.97f * s0 + 0.03f * w; s1 = 0.5f * w + 2.0f * s0; nz.setSample (0, i, 0.12f * s1); nz.setSample (1, i, 0.12f * (0.8f * s1 + 0.2f * (rng.nextFloat() * 2 - 1))); }
            const juce::AudioBuffer<float>& src = mixLoop.getNumSamples() > 0 ? mixLoop : nz;
            r.run (&src, 48000);
            juce::AudioBuffer<float> out (2, 48000 * 10);
            double worst = 0; int spikes = 0;
            const auto t0 = std::chrono::steady_clock::now();
            {
                juce::AudioBuffer<float> b (2, 64); juce::MidiBuffer m;
                for (int pos = 0; pos < 48000 * 10; pos += 64)
                {
                    for (int ch = 0; ch < 2; ++ch) b.copyFrom (ch, 0, src, ch, (pos + 48000) % (src.getNumSamples() - 64), 64);
                    const auto a = std::chrono::steady_clock::now();
                    r.p.processBlock (b, m);
                    { const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); worst = std::max (worst, dt); if (dt > 0.2 * 64.0 / 48000.0) ++spikes; }
                    for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, 64);
                }
            }
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double cpu = 100.0 * secs / 10.0, cpuMax = 100.0 * worst / (64.0 / 48000.0);
            // default gain: out vs in rms
            juce::AudioBuffer<float> inRef (2, 48000 * 10);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 48000 * 10; ++i) inRef.setSample (ch, i, src.getSample (ch, (i + 48000) % (src.getNumSamples() - 64)));
            const double gain = rmsDb (out, 48000) - rmsDb (inRef, 48000);
            // silence CPU (denormals / idle)
            const auto t1 = std::chrono::steady_clock::now();
            r.run (nullptr, 48000 * 5);
            const double silentCpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() / 5.0;
            // tail: feed noise burst then silence; time until < -90 dBFS
            Rig rt (48000, 256); choose (rt, id);
            rt.run (&src, 48000);
            juce::AudioBuffer<float> tail (2, 48000 * 30);
            rt.run (nullptr, tail.getNumSamples(), &tail);
            int last = 0;
            for (int i = 0; i < tail.getNumSamples(); ++i) if (std::abs (tail.getSample (0, i)) > 3.2e-5f || std::abs (tail.getSample (1, i)) > 3.2e-5f) last = i;
            const double tailSec = last / 48000.0;
            const double tailRep = rt.p.getTailLengthSeconds();
            // latency: correlation of out vs in (white noise, short), lags 0..4096
            Rig rl (48000, 256); choose (rl, id);
            juce::AudioBuffer<float> wn (2, 48000), wo (2, 48000);
            juce::Random r2 (7);
            for (int i = 0; i < 48000; ++i) { const float v = 0.1f * (r2.nextFloat() * 2 - 1); wn.setSample (0, i, v); wn.setSample (1, i, v); }
            rl.run (&wn, 48000, &wo);
            int bestLag = 0; double best = -1;
            for (int lag = 0; lag < 4096; ++lag)
            {
                double c = 0; for (int i = 8192; i < 40000; ++i) c += (double) wn.getSample (0, i - lag) * wo.getSample (0, i);
                if (std::abs (c) > best) { best = std::abs (c); bestLag = lag; }
            }
            const int repLat = rl.p.getLatencySamples();
            // aliasing at 44.1 and 96, 7 kHz sine at -6 dBFS
            double al[2];
            const double rates[2] { 44100, 96000 };
            for (int k = 0; k < 2; ++k)
            {
                Rig ra (rates[k], 256); choose (ra, id);
                const int len = (int) rates[k] * 2;
                juce::AudioBuffer<float> si (2, len), so (2, len);
                for (int i = 0; i < len; ++i) { const float v = 0.5f * std::sin (2 * juce::MathConstants<double>::pi * 7000.0 * i / rates[k]); si.setSample (0, i, v); si.setSample (1, i, v); }
                ra.run (&si, len, &so);
                al[k] = aliasDb (so, len - 32768 - 100, rates[k], 7000.0);
            }
            // zipper: 1 kHz sine, sweep first simple float param fast vs static; energy > 6 kHz
            double zip = 0;
            {
                juce::String pid;
                for (auto& s : r.p.getEffectHost().get (e).getUiParams())
                    if (s.simple) { if (auto* fp = dynamic_cast<juce::AudioParameterFloat*> (r.p.getState().getParameter (s.id))) { pid = s.id; juce::ignoreUnused (fp); break; } }
                auto hfEnergy = [&] (bool sweep) {
                    Rig rz (48000, 64); choose (rz, id);
                    const int len = 48000;
                    juce::AudioBuffer<float> si (2, len), so (2, len);
                    for (int i = 0; i < len; ++i) { const float v = 0.3f * std::sin (2 * juce::MathConstants<double>::pi * 1000.0 * i / 48000.0); si.setSample (0, i, v); si.setSample (1, i, v); }
                    auto* prm = rz.p.getState().getParameter (pid);
                    const float d = prm ? prm->getValue() : 0.0f;
                    rz.run (&si, len, &so, 0, [&] (int pos) { if (prm && sweep && pos > 4800) prm->setValueNotifyingHost (0.5f + 0.5f * std::sin (pos / 48000.0 * 2 * juce::MathConstants<double>::pi * 4.0)); else if (prm) prm->setValueNotifyingHost (d); });
                    // highpass > 6 kHz via simple 4th order
                    juce::dsp::IIR::Filter<float> h1, h2; auto c = juce::dsp::IIR::Coefficients<float>::makeHighPass (48000, 6000); h1.coefficients = c; h2.coefficients = c;
                    double s = 0; for (int i = 0; i < len; ++i) { float v = h2.processSample (h1.processSample (so.getSample (0, i))); if (i > 9600) s += v * v; }
                    return 10 * std::log10 (s + 1e-20);
                };
                if (pid.isNotEmpty()) zip = hfEnergy (true) - hfEnergy (false);
            }
            // mono in -> side out
            double side = -200;
            {
                Rig rm (48000, 256); choose (rm, id);
                juce::AudioBuffer<float> mi (2, 48000 * 3), mo (2, 48000 * 3);
                for (int i = 0; i < mi.getNumSamples(); ++i) { const float v = src.getSample (0, i % src.getNumSamples()) * 0.5f + src.getSample (1, i % src.getNumSamples()) * 0.5f; mi.setSample (0, i, v); mi.setSample (1, i, v); }
                rm.run (&mi, mi.getNumSamples(), &mo);
                double ss = 0, mm = 0; for (int i = 48000; i < mo.getNumSamples(); ++i) { const double l = mo.getSample (0, i), rr = mo.getSample (1, i); ss += (l - rr) * (l - rr); mm += (l + rr) * (l + rr); }
                side = 10 * std::log10 (ss / (mm + 1e-30) + 1e-30);
            }
            std::cout << key (id) << "\t" << juce::String (cpu, 2) << "\t" << juce::String (cpuMax, 1) << "/" << spikes << "\t" << juce::String (gain, 1) << "\t" << repLat << "\t" << bestLag << "\t"
                      << juce::String (al[0], 1) << "\t" << juce::String (al[1], 1) << "\t" << juce::String (zip, 1) << "\t" << juce::String (side, 1) << "\t" << juce::String (tailRep, 1) << "\t" << juce::String (tailSec, 2) << "\t" << juce::String (silentCpu, 2) << std::endl;
        }
    }


    // The loop at each sample rate, the same way each time, through every effect as it loads and with its first
    // Start Here preset: how far any third of an octave from 40 Hz to 16 kHz ends up from where it is at 48 kHz.
    // What is 40 dB below the loudest one doesn't count.
    if (mode == "rates" || mode == "blocks")
    {
        // The first setting is the one the others are compared with.
        struct Setting { double sr; int block; const char* name; };
        const auto settings = mode == "rates" ? std::vector<Setting> { { 48000.0, 256, "48 kHz" }, { 44100.0, 256, "44.1 kHz" }, { 96000.0, 256, "96 kHz" } }
                                              : std::vector<Setting> { { 48000.0, 256, "256" }, { 48000.0, 32, "32" }, { 48000.0, 1024, "1024" } };
        const int seconds = argc > 2 ? 4 : 6, size = 1 << 15;
        // There and back again through the same resampler, so that every rate is measured over the same moments.
        auto resample = [] (const juce::AudioBuffer<float>& from, double fromRate, double toRate, int length)
        {
            juce::AudioBuffer<float> longer (2, from.getNumSamples() + 8192), to (2, length);
            longer.clear();
            for (int ch = 0; ch < 2; ++ch)
            {
                longer.copyFrom (ch, 0, from, ch, 0, from.getNumSamples());
                juce::WindowedSincInterpolator().process (fromRate / toRate, longer.getReadPointer (ch), to.getWritePointer (ch), length);
            }
            return to;
        };
        juce::AudioBuffer<float> loops (2, 48000 * seconds);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < loops.getNumSamples(); ++i)
                loops.setSample (ch, i, mixLoop.getSample (ch, i % mixLoop.getNumSamples()));
        std::map<double, juce::AudioBuffer<float>> ins;
        for (const auto& s : settings)
            if (ins.count (s.sr) == 0)
                ins[s.sr] = resample (loops, 48000.0, s.sr, (int) (seconds * s.sr));

        /** The level in each third of an octave from 40 Hz to 16 kHz. */
        auto bandsAt = [&] (EffectId id, const juce::String& preset, const Setting& s)
        {
            Rig r (s.sr, s.block);
            r.select (id);
            for (auto& entry : r.p.getPresets().getEntries (id))
                if (preset.isNotEmpty() && entry.name == preset)
                    r.p.getPresets().load (entry);
            giveItsSound (r.p);
            setP (r.p, ParamIDs::gainMatch, 0);
            r.p.prepareToPlay (s.sr, r.block);
            const auto& in = ins[s.sr];
            juce::AudioBuffer<float> made (2, in.getNumSamples());
            r.run (&in, in.getNumSamples(), &made);
            const auto out = resample (made, s.sr, 48000.0, loops.getNumSamples());
            std::vector<double> bands (27, 0.0);
            juce::dsp::FFT fft (15);
            std::vector<float> d ((size_t) size * 2);
            for (int start = 48000; start + size <= out.getNumSamples(); start += size / 2)
                for (int ch = 0; ch < 2; ++ch)
                {
                    std::fill (d.begin(), d.end(), 0.0f);
                    for (int i = 0; i < size; ++i)
                        d[(size_t) i] = out.getSample (ch, start + i) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));
                    fft.performFrequencyOnlyForwardTransform (d.data());
                    for (int k = 1; k < size / 2; ++k)
                        if (const int band = juce::roundToInt (3.0 * std::log2 (k * 48000.0 / size / 40.0)); band >= 0 && band < (int) bands.size())
                            bands[(size_t) band] += (double) d[(size_t) k] * d[(size_t) k];
                }
            for (auto& v : bands)
                v = 10.0 * std::log10 (v + 1.0e-20);
            return bands;
        };

        if (argc > 2) // every preset of some effects
        {
            std::cout << "effect\tpreset\tsetting\t(level at the first setting, then the difference at the others, in dB in each third of an octave from 40 Hz)\n";
            Rig names (48000, 256);
            int part = 0, parts = 1, count = 0;
            for (int k = 2; k < argc; ++k)
                if (const juce::String a (argv[k]); a.startsWith ("part="))
                {
                    part = a.fromFirstOccurrenceOf ("=", false, false).getIntValue() - 1;
                    parts = std::max (1, a.fromFirstOccurrenceOf ("/", false, false).getIntValue());
                }
            for (int k = 2; k < argc; ++k)
                for (int e = 0; e < numEffects; ++e)
                    if (const auto id = (EffectId) e; key (id) == argv[k])
                    {
                        juce::StringArray presets { "" };
                        for (auto& entry : names.p.getPresets().getEntries (id))
                            if (entry.kind == PresetManager::Entry::Kind::factory)
                                presets.add (entry.name);
                        for (const auto& preset : presets)
                        {
                            if (count++ % parts != part)
                                continue;
                            const auto same = bandsAt (id, preset, settings[0]);
                            for (size_t s = 0; s < settings.size(); ++s)
                            {
                                const auto here = s == 0 ? same : bandsAt (id, preset, settings[s]);
                                std::cout << key (id) << "\t" << (preset.isEmpty() ? juce::String ("(default)") : preset) << "\t" << settings[s].name;
                                for (size_t band = 0; band < here.size(); ++band)
                                    std::cout << "\t" << juce::String (s == 0 ? same[band] : here[band] - same[band], 2);
                                std::cout << "\n";
                            }
                        }
                    }
            return 0;
        }

        std::cout << "effect";
        for (const char* what : { "default", "first preset" })
            for (size_t s = 1; s < settings.size(); ++s)
                std::cout << "\t" << what << ", " << settings[s].name << "\tover 10k";
        std::cout << "\t(most dB off in a third of an octave, and where, against " << settings[0].name << ")\n";
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            std::cout << key (id);
            Rig names (48000, 256);
            for (bool first : { false, true })
            {
                const auto preset = first ? names.p.getPresets().getEntries (id)[1].name : juce::String();
                const auto same = bandsAt (id, preset, settings[0]);
                for (size_t s = 1; s < settings.size(); ++s)
                {
                    const auto here = bandsAt (id, preset, settings[s]);
                    const double loudest = *std::max_element (same.begin(), same.end());
                    for (auto [from, to] : { std::pair<size_t, size_t> { 0, 25 }, { 25, 27 } }) // up to 10 kHz, and above
                    {
                        std::optional<size_t> worst;
                        for (size_t k = from; k < to; ++k)
                            if (same[k] > loudest - 40.0 && (! worst || std::abs (here[k] - same[k]) > std::abs (here[*worst] - same[*worst])))
                                worst = k;
                        std::cout << "\t" << (worst ? juce::String (here[*worst] - same[*worst], 1) + " @ " + juce::String (juce::roundToInt (40.0 * std::exp2 ((double) *worst / 3.0))) : juce::String ("-"));
                    }
                }
            }
            std::cout << std::endl;
        }
    }

    if (mode == "probe")
    {
        auto runCase = [&] (EffectId id, std::vector<std::pair<juce::String,float>> vals) {
            Rig r (48000, 512); r.select (id); setP (r.p, ParamIDs::gainMatch, 0); giveItsSound (r.p);
            for (auto& [k, v] : vals) setP (r.p, k, v);
            juce::AudioBuffer<float> o (2, 48000 * 4);
            Rig rc (48000, 64); rc.select (id); for (auto& [k, v] : vals) setP (rc.p, k, v);
            const auto t0 = std::chrono::steady_clock::now(); rc.run (&mixLoop, 48000 * 10);
            std::cout << "cpu% " << juce::String (100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0, 2) << " ";
            r.run (&mixLoop, 48000 * 4, &o);
            std::cout << juce::String (rmsDb (o, 48000) - rmsDb (mixLoop, 48000, 48000 * 3), 2);
            juce::AudioBuffer<float> t (2, 48000 * 20); r.run (nullptr, t.getNumSamples(), &t);
            double dc = 0; for (int i = 48000 * 19; i < 48000 * 20; ++i) dc += t.getSample (0, i);
            std::cout << " tailpeak(19-20s) " << juce::String (peakDb (t, 48000 * 19), 1) << " dc " << dc / 48000 << "\n";
        };
        const juce::String a = argc > 2 ? argv[2] : "nakkimuki";
        EffectId id = EffectId::iikuu;
        for (int e = 0; e < numEffects; ++e) if (key ((EffectId) e) == a) id = (EffectId) e;
        std::vector<std::pair<juce::String,float>> vals;
        for (int k = 3; k + 1 < argc; k += 2) vals.push_back (std::make_pair (a + "." + juce::String (argv[k]), (float) std::atof (argv[k + 1])));
        runCase (id, vals);
    }
    // wav <effect> <out.wav> <seconds> [name=value ...]: the loop through one setting, for a closer look. bpm=137 plays it from
    // beat 0 of a song at that tempo, and name@8=value turns a control at beat 8.
    if (mode == "cost")
    {
        // What each sound costs, at 48 kHz in blocks of 64 unless told otherwise: processor time in % of one core, the
        // slowest block in a hundred and the slowest of all in % of the time it has, and heap memory (Linux only).
        double rate = 48000.0, seconds = 3.0, silence = 0.0;
        int size = 64, passes = 3;
        juce::StringArray kinds, wanted, names;
        for (int e = 0; e < numEffects; ++e)
            kinds.add (key ((EffectId) e));
        for (int k = 2; k < argc; ++k)
        {
            const juce::String a (juce::CharPointer_UTF8 (argv[k]));
            if (a.startsWith ("rate="))
                rate = a.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
            else if (a.startsWith ("block="))
                size = a.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            else if (a.startsWith ("seconds="))
                seconds = a.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
            else if (a.startsWith ("passes="))
                passes = a.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            else if (a.startsWith ("silence="))
                silence = a.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
            else
                (a == "stacks" || kinds.contains (a) ? wanted : names).add (a);
        }
        std::cout << "effect\tname\tcpu%\tslow block%\tslowest%\tKB\n";
        auto measure = [&] (const juce::String& kind, const juce::String& name, const std::function<void (AfaxProcessor&)>& load)
        {
            if (! names.isEmpty() && std::none_of (names.begin(), names.end(), [&] (const juce::String& n) { return name.containsIgnoreCase (n); }))
                return;
            // Three times the same, and the shortest time for each block: what the computer does besides doesn't count.
            const int settle = (int) (seconds / 3.0 * rate / size), silent = (int) (silence * rate / size);
            std::vector<double> times ((size_t) (3 * settle), 1.0);
            long kilobytes = 0;
            for (int pass = 0; pass < passes; ++pass)
            {
                const long before = heapInUse();
                Rig r (rate, size);
                load (r.p);
                r.p.prepareToPlay (rate, size);
                for (int k = 0; k < 4; ++k)
                    r.p.serviceEffects();
                r.p.prepareToPlay (rate, size);
                kilobytes = (heapInUse() - before) / 1024;
                juce::AudioBuffer<float> b (2, size);
                juce::MidiBuffer midi;
                for (int i = -settle - silent; i < 3 * settle; ++i) // a second to settle, then three
                {
                    for (int ch = 0; ch < 2; ++ch)
                        b.copyFrom (ch, 0, mixLoop, ch, ((i + settle + silent) * size) % (mixLoop.getNumSamples() - size), size);
                    if (silent > 0 && i >= -silent)
                        b.clear();
                    const auto start = std::chrono::steady_clock::now();
                    r.p.processBlock (b, midi);
                    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
                    if (i >= 0)
                        times[(size_t) i] = std::min (times[(size_t) i], took);
                }
            }
            const double sum = std::accumulate (times.begin(), times.end(), 0.0), available = size / rate;
            std::sort (times.begin(), times.end());
            std::cout << kind << "\t" << name << "\t" << juce::String (100.0 * sum / (available * (double) times.size()), 2) << "\t"
                      << juce::String (100.0 * times[times.size() * 99 / 100] / available, 1) << "\t" << juce::String (100.0 * times.back() / available, 1) << "\t"
                      << kilobytes << std::endl;
        };
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            if (! wanted.isEmpty() && ! wanted.contains (key (id)))
                continue;
            measure (key (id), "(default)", [&] (AfaxProcessor& p) { setP (p, ParamIDs::effect, (float) id); });
            Rig presets (rate, size);
            for (const auto& en : presets.p.getPresets().getEntries (id))
                if (en.kind == PresetManager::Entry::Kind::factory)
                    measure (key (id), en.name, [&] (AfaxProcessor& p) { setP (p, ParamIDs::effect, (float) id); p.getPresets().load (en); });
        }
        if (wanted.isEmpty() || wanted.contains ("stacks"))
            for (const auto& stack : getStackPresets())
                measure ("stack of " + juce::String (stack.steps.size()), juce::String (juce::CharPointer_UTF8 (stack.name)), [&] (AfaxProcessor& p) { p.getStack().load (stack); });
    }
    if (mode == "rest")
    {
        // An effect stops working while there is nothing to hear. Nobody may hear that it did.
        double rate = 48000.0, silence = 20.0;
        int size = 256, part = 0, parts = 1, number = 0;
        juce::StringArray kinds, wanted, names;
        for (int e = 0; e < numEffects; ++e)
            kinds.add (key ((EffectId) e));
        for (int k = 2; k < argc; ++k)
        {
            const juce::String a (argv[k]), value = a.fromFirstOccurrenceOf ("=", false, false);
            if (a.startsWith ("rate="))
                rate = value.getDoubleValue();
            else if (a.startsWith ("block="))
                size = value.getIntValue();
            else if (a.startsWith ("silence="))
                silence = value.getDoubleValue();
            else if (a.startsWith ("part="))
            {
                part = value.getIntValue() - 1;
                parts = value.fromFirstOccurrenceOf ("/", false, false).getIntValue();
            }
            else
                (a == "stacks" || kinds.contains (a) ? wanted : names).add (a);
        }
        std::cout << "sound\trests after s\tdifference dB\tlargest dBFS\tname\n";
        auto measure = [&] (const juce::String& kind, const juce::String& name, const std::function<void (AfaxProcessor&)>& load)
        {
            if (! names.isEmpty() && std::none_of (names.begin(), names.end(), [&] (const juce::String& n) { return name.containsIgnoreCase (n); }))
                return;
            if (number++ % parts != part)
                return;
            const int music = (int) (4.0 * rate), pause = (int) (silence * rate);
            juce::AudioBuffer<float> after[2];
            double asleep = -1.0;
            for (const bool allowed : { true, false })
            {
                Rig r (rate, size);
                load (r.p);
                giveItsSound (r.p);
                r.p.serviceEffects();
                r.p.prepareToPlay (rate, size);
                auto& stack = r.p.getStack();
                stack.setRestingAllowed (allowed);
                r.run (&mixLoop, music);
                r.run (nullptr, pause, nullptr, 0, [&] (int pos)
                {
                    if (asleep < 0.0 && stack.getNumResting() == stack.size())
                        asleep = pos / rate;
                });
                auto& out = after[allowed ? 0 : 1];
                out.setSize (2, music);
                r.run (&mixLoop, music, &out, music);
            }
            juce::AudioBuffer<float> off (after[0]);
            for (int ch = 0; ch < 2; ++ch)
                off.addFrom (ch, 0, after[1], ch, 0, off.getNumSamples(), -1.0f);
            const double most = peakDb (off);
            std::cout << kind << "\t" << (asleep < 0.0 ? juce::String ("never") : juce::String (asleep, 1)) << "\t"
                      << (most < -199.0 ? juce::String ("same") : juce::String (rmsDb (off) - rmsDb (after[1]), 1)) << "\t" << juce::String (most, 1) << "\t" << name << std::endl;
        };
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            if (! wanted.isEmpty() && ! wanted.contains (key (id)))
                continue;
            measure (key (id), "(default)", [&] (AfaxProcessor& p) { setP (p, ParamIDs::effect, (float) id); });
            Rig list (48000, 256);
            for (auto& en : list.p.getPresets().getEntries (id))
                if (en.kind == PresetManager::Entry::Kind::factory)
                    measure (key (id), en.name, [&] (AfaxProcessor& p) { setP (p, ParamIDs::effect, (float) id); p.getPresets().load (en); });
        }
        if (wanted.isEmpty() || wanted.contains ("stacks"))
            for (const auto& stack : getStackPresets())
                measure ("stack of " + juce::String ((int) stack.steps.size()), stack.name, [&] (AfaxProcessor& p) { p.getStack().load (stack); });
    }
    if (mode == "stack")
    {
        // What chains cost against separate instances: processor time in % of one core, blocks of 64 at 48 kHz.
        auto cost = [&] (const std::function<void()>& playBlock)
        {
            const std::clock_t t = std::clock();
            for (int i = 0; i < 48000 * 10 / 64; ++i)
                playBlock();
            return 100.0 * (double) (std::clock() - t) / CLOCKS_PER_SEC / 10.0;
        };
        juce::MidiBuffer midi;
        auto player = [&] (AfaxProcessor& p, bool silent)
        {
            return [&p, &midi, &mixLoop, silent, at = 0, b = juce::AudioBuffer<float> (2, 64)] () mutable
            {
                for (int ch = 0; ch < 2; ++ch)
                    b.copyFrom (ch, 0, mixLoop, ch, at, 64);
                if (silent)
                    b.clear();
                at = (at + 64) % (mixLoop.getNumSamples() - 64);
                p.processBlock (b, midi);
            };
        };
        std::cout << "\nSTACK\teffects\tchain cpu%\tseparate cpu%\tresting cpu%\tresting\tadded KB each\n";
        using E = EffectId;
        for (const auto& effects : std::vector<std::vector<E>> { { E::iikuu, E::presoori },
                                                                 { E::iikuu, E::diiassari, E::presoori, E::iikuu, E::presoori, E::nakkimuki, E::diilei, E::riiverbi },
                                                                 { E::iikuu, E::iikuu, E::iikuu, E::iikuu, E::iikuu, E::iikuu, E::iikuu, E::iikuu } })
        {
            double separate = 0.0;
            for (const auto id : effects)
            {
                Rig one (48000, 64);
                one.select (id);
                separate += cost (player (one.p, false));
            }
            Rig r (48000, 64);
            r.select (effects[0]);
            r.p.releaseResources(); // without audio memory
            const long before = heapInUse();
            for (size_t k = 1; k < effects.size(); ++k)
                r.p.getStack().add (effects[k]);
            const long each = (heapInUse() - before) / (long) (effects.size() - 1) / 1024;
            r.p.prepareToPlay (48000.0, 64);
            const double chain = cost (player (r.p, false));
            cost (player (r.p, true)); // ten seconds of silence, and the reverb's tail
            cost (player (r.p, true));
            const double resting = cost (player (r.p, true));
            std::cout << "\t" << effects.size() << "\t" << juce::String (chain, 2) << "\t" << juce::String (separate, 2) << "\t" << juce::String (resting, 3)
                      << "\t" << r.p.getStack().getNumResting() << "\t" << each << std::endl;
        }
    }
    if (mode == "wav")
    {
        Rig r (48000, 512);
        EffectId id = EffectId::iikuu;
        for (int e = 0; e < numEffects; ++e)
            if (key ((EffectId) e) == argv[2])
                id = (EffectId) e;
        r.select (id);
        struct Song final : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setBpm (bpm);
                info.setPpqPosition (beats);
                info.setIsPlaying (true);
                return info;
            }
            double bpm = 0.0, beats = 0.0;
        } song;
        struct Turn { double beat; juce::String name; float value; };
        std::vector<Turn> turns;
        for (int k = 5; k < argc; ++k)
        {
            const juce::String setting (argv[k]), name = setting.upToFirstOccurrenceOf ("=", false, false);
            if (name == "bpm")
            {
                song.bpm = setting.fromFirstOccurrenceOf ("=", false, false).getDoubleValue();
                continue;
            }
            if (name.contains ("@"))
            {
                turns.push_back ({ name.fromFirstOccurrenceOf ("@", false, false).getDoubleValue(), key (id) + "." + name.upToFirstOccurrenceOf ("@", false, false),
                                   setting.fromFirstOccurrenceOf ("=", false, false).getFloatValue() });
                continue;
            }
            if (name == "sound") // 0 as in a project from before v1.0.0, 1 as in one from v1.0.0
            {
                r.p.getEffectHost().get ((int) id).setSound (setting.endsWith ("=0") ? Effect::Sound::beforeV1 : Effect::Sound::v1);
                continue;
            }
            setP (r.p, r.p.getState().getParameter (name) != nullptr ? name : key (id) + "." + name, setting.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        }
        r.p.prepareToPlay (48000, 512);
        const int len = juce::roundToInt (48000 * std::atof (argv[4]));
        juce::AudioBuffer<float> o (2, len);
        if (song.bpm > 0.0)
            r.p.setPlayHead (&song);
        r.run (&mixLoop, len, &o, 0, [&] (int pos)
        {
            song.beats = pos * song.bpm / (60.0 * 48000.0);
            for (auto& t : turns)
                if (t.name.isNotEmpty() && song.beats + 512 * song.bpm / (60.0 * 48000.0) > t.beat) // with the block it falls into, as hosts do
                {
                    setP (r.p, t.name, t.value);
                    t.name.clear();
                }
        });
        r.p.setPlayHead (nullptr);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        out.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (out);
        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (32));
        writer->writeFromAudioSampleBuffer (o, 0, len);
    }
    // render and renderstacks: rate=96000 seconds=4, and only=dissari for one effect
    juce::String only;
    auto rateAndLength = [&]
    {
        double rate = 48000.0, seconds = 1.0;
        for (int k = 3; k < argc; ++k)
        {
            const juce::String setting (argv[k]), name = setting.upToFirstOccurrenceOf ("=", false, false), value = setting.fromFirstOccurrenceOf ("=", false, false);
            if (name == "rate")    rate = value.getDoubleValue();
            if (name == "seconds") seconds = value.getDoubleValue();
            if (name == "only")    only = value;
        }
        return std::pair { rate, (int) (rate * seconds) };
    };
    if (mode == "render")
    {
        juce::FileOutputStream file (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "render.f32"));
        file.setPosition (0);
        file.truncate();
        const auto [rate, len] = rateAndLength();
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            if (only.isNotEmpty() && key (id) != only)
                continue;
            auto renderOne = [&] (const PresetManager::Entry* preset)
            {
                Rig r (rate, 256);
                setP (r.p, ParamIDs::effect, (float) id);
                if (preset != nullptr)
                    r.p.getPresets().load (*preset);
                giveItsSound (r.p);
                for (int k = 3; k < argc; ++k) // settings such as loyly.chardepth=0, where the preset has no value of its own
                {
                    const juce::String setting (argv[k]), name = setting.upToFirstOccurrenceOf ("=", false, false);
                    if (name == "rate" || name == "seconds" || name == "only")
                        continue;
                    bool own = false;
                    if (preset != nullptr)
                        for (const auto& [n, v] : getFactoryPresets()[(size_t) preset->factoryIndex].values)
                            own = own || name == key (id) + "." + n;
                    if (! own)
                        setP (r.p, name, setting.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
                }
                r.p.prepareToPlay (rate, 256);
                juce::AudioBuffer<float> o (2, len);
                r.run (&mixLoop, len, &o, 24000);
                file.write (o.getReadPointer (0), sizeof (float) * (size_t) len);
                file.write (o.getReadPointer (1), sizeof (float) * (size_t) len);
                std::cout << key (id) << "\t" << (preset != nullptr ? preset->name : juce::String ("(default)")) << "\n";
            };
            renderOne (nullptr);
            Rig names (48000, 256);
            for (auto& en : names.p.getPresets().getEntries (id))
                if (en.kind == PresetManager::Entry::Kind::factory)
                    renderOne (&en);
        }
    }
    if (mode == "renderstacks" && argc > 2)
    {
        juce::FileOutputStream file (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        file.setPosition (0);
        file.truncate();
        const auto [rate, len] = rateAndLength();
        for (const auto& stack : getStackPresets())
        {
            Rig r (rate, 256);
            r.p.getStack().load (stack);
            giveItsSound (r.p);
            r.p.serviceEffects();
            r.p.prepareToPlay (rate, 256);
            juce::AudioBuffer<float> o (2, len);
            r.run (&mixLoop, len, &o, 24000);
            for (int ch = 0; ch < 2; ++ch)
                file.write (o.getReadPointer (ch), sizeof (float) * (size_t) len);
            std::cout << "stack of " << stack.steps.size() << "\t" << stack.name << "\n";
        }
    }
    if (mode == "wander" && argc > 5)
    {
        juce::FileOutputStream file (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        file.setPosition (0);
        file.truncate();
        const juce::String wanted (argv[3]);
        for (int tour = std::atoi (argv[4]), last = tour + std::atoi (argv[5]); tour < last; ++tour)
        {
            std::mt19937 random ((unsigned) tour);
            auto upTo = [&] (int n) { return (int) (random() % (unsigned) n); };
            constexpr double rates[] { 48000, 44100, 48000, 96000, 48000, 22050, 48000, 192000 };
            constexpr int blocks[] { 1, 7, 32, 64, 100, 256, 441, 512 };
            const double rate = rates[upTo (8)];
            const int block = blocks[upTo (8)], length = (int) rate;
            const bool mono = upTo (5) == 0;
            const int keyChannels = upTo (3);

            AfaxProcessor p;
            juce::AudioProcessor::BusesLayout l;
            const auto main = mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
            l.inputBuses.add (main);
            l.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (keyChannels));
            l.outputBuses.add (main);
            p.setBusesLayout (l);
            p.setRateAndBufferSizeDetails (rate, block);
            p.prepareToPlay (rate, block);
            EffectId id {};
            for (int e = 0; e < numEffects; ++e)
                if (key ((EffectId) e) == wanted)
                    id = (EffectId) e;
            setP (p, ParamIDs::effect, (float) id);
            const auto& entries = p.getPresets().getEntries (id);
            const int preset = upTo ((int) entries.size() + 1);
            if (preset < (int) entries.size())
                p.getPresets().load (entries[(size_t) preset]);
            giveItsSound (p);
            // Maisteri's linear-phase EQ is built on another thread, so when it starts is never the same twice.
            const juce::String linear ("masteri.eqmode");
            if (id == EffectId::masteri)
                setP (p, linear, 0);
            p.serviceEffects();
            std::vector<juce::RangedAudioParameter*> controls;
            for (auto* prm : p.getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                    if (const auto name = rp->getParameterID(); name != linear && (name.startsWith (wanted + ".") || name == ParamIDs::mix))
                        controls.push_back (rp);

            juce::AudioBuffer<float> out (2, length), buffer (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), block);
            out.clear();
            juce::MidiBuffer midi;
            const int from = upTo (mixLoop.getNumSamples());
            const float level = std::pow (10.0f, -0.05f * (float) upTo (40)) * 2.0f;
            int calm = 0;
            for (int pos = 0; pos < length;)
            {
                if (calm-- <= 0)
                {
                    calm = upTo (std::max (1, (int) (0.06 * rate) / block)) + 1;
                    if (pos > 0)
                        for (int k = upTo (3); k >= 0; --k)
                            controls[(size_t) upTo ((int) controls.size())]->setValueNotifyingHost (upTo (4) == 0 ? (float) upTo (2) : (float) upTo (1001) * 0.001f);
                    p.serviceEffects();
                }
                const int n = std::min (upTo (4) == 0 ? upTo (block) + 1 : block, length - pos);
                juce::AudioBuffer<float> now (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
                for (int ch = 0; ch < now.getNumChannels(); ++ch)
                    for (int i = 0; i < n; ++i)
                        now.setSample (ch, i, level * mixLoop.getSample (ch % 2, (from + pos + i + (ch > 1 ? 7777 : 0)) % mixLoop.getNumSamples()));
                p.processBlock (now, midi);
                for (int ch = 0; ch < main.size(); ++ch)
                    out.copyFrom (ch, pos, now, ch, 0, n);
                pos += n;
            }
            const int head[] { 0x57414e44, tour, length };
            file.write (head, sizeof (head));
            for (int ch = 0; ch < 2; ++ch)
                file.write (out.getReadPointer (ch), sizeof (float) * (size_t) length);
            std::cout << tour << "\t" << rate << "\t" << block << "\t" << (mono ? "mono" : "stereo") << "\tkey " << keyChannels << "\t"
                      << (preset < (int) entries.size() ? entries[(size_t) preset].name : juce::String ("(default)")) << "\n";
        }
    }
    if (mode == "all" || mode == "presets")
    {
        // every preset on the full-mix loop: loudness change, peak, duplicates
        std::cout << "\nPRESETS effect\tname\tgainDb\tpeakDb\tsideDb\n";
        std::map<juce::String, std::set<juce::String>> seen;
        Rig r (48000, 512);
        setP (r.p, ParamIDs::gainMatch, 0);
        const double inDb = rmsDb (mixLoop, 0, 48000 * 4);
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = (EffectId) e;
            r.select (id);
            for (auto& en : r.p.getPresets().getEntries (id))
            {
                if (en.kind != PresetManager::Entry::Kind::factory) continue;
                r.p.getPresets().load (en);
                giveItsSound (r.p);
                r.p.serviceEffects();
                r.p.reset();
                juce::AudioBuffer<float> o (2, 48000 * 4);
                r.run (&mixLoop, 48000 * 4, &o);
                double ss = 0, mm = 0; for (int i = 48000; i < o.getNumSamples(); ++i) { const double l = o.getSample (0, i), rr = o.getSample (1, i); ss += (l - rr) * (l - rr); mm += (l + rr) * (l + rr); }
                // signature for duplicate check
                juce::String sig;
                for (auto* prm : r.p.getParameters())
                    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                        if (rp->paramID.startsWith (key (id) + ".") || rp->paramID == "mix")
                            sig << rp->paramID << "=" << juce::String (rp->getValue(), 4) << ";";
                const bool dup = ! seen[key (id)].insert (sig).second;
                std::cout << key (id) << "\t" << en.name << "\t" << juce::String (rmsDb (o, 48000) - inDb, 1) << "\t" << juce::String (peakDb (o, 48000), 1)
                          << "\t" << juce::String (10 * std::log10 (ss / (mm + 1e-30) + 1e-30), 1) << (dup ? "\tDUPLICATE" : "") << "\n";
            }
        }
    }
    return 0;
}
