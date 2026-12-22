// v0.8.0: treble and quiet sounds through the saturation stages, Nakkimuki's Sub Note, and Kuri-Kalle's
// Clip, Stereo Link and loudness figures, and Shhh!'s Full Mix, Part, Harsh Mids and Lookahead.
#include "TestRig.h"
#include "dsp/DspCore.h"
#include "effects/MasterMetered.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    juce::AudioBuffer<float> sine (double sr, double seconds, double hz, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (twoPi * hz * i / sr));
        return b;
    }

    /** Level of one frequency in dB, from `start` to the end. */
    double toneDb (const juce::AudioBuffer<float>& b, double sr, double hz, int start)
    {
        std::complex<double> sum = 0.0;
        double weight = 0.0;
        const int n = b.getNumSamples() - start;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (twoPi * i / n);
            sum += w * (double) b.getSample (0, start + i) * std::polar (1.0, -twoPi * hz * i / sr);
            weight += w;
        }
        return 20.0 * std::log10 (2.0 * std::abs (sum) / weight + 1.0e-10);
    }

    template <typename Shaper>
    juce::AudioBuffer<float> shape (const juce::AudioBuffer<float>& in, bool early = false)
    {
        dsp::Adaa<Shaper> s;
        s.stepInEarly (early);
        auto out = in;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < in.getNumSamples(); ++i)
                out.setSample (ch, i, s.process (in.getSample (ch, i), ch));
        return out;
    }

    template <typename Shaper>
    void checkShaper (const char* name)
    {
        INFO (name);
        constexpr double sr = 48000.0;
        for (bool early : { false, true })
        {
            const double low = toneDb (shape<Shaper> (sine (sr, 0.3, 1000.0, 0.03f), early), sr, 1000.0, 4800);
            for (double hz : { 10000.0, 16000.0, 20000.0 })
            {
                INFO (hz << " Hz");
                CHECK (toneDb (shape<Shaper> (sine (sr, 0.3, hz, 0.03f), early), sr, hz, 4800) == Approx (low).margin (0.05));
            }
        }
        // A quiet note must not come out grainy.
        CHECK (aliasDb (shape<Shaper> (sine (sr, 0.6, 3000.0, 0.001f)), sr, 3000.0) < -90.0);
        // Driven far over the top the output stays within the curve.
        const auto hot = shape<Shaper> (sine (sr, 0.6, 7000.0, 4.0f));
        CHECK (hot.getMagnitude (0, hot.getNumSamples()) <= 1.0f);
    }
}

TEST_CASE ("Saturation keeps the treble of everyday sounds and adds no grain to quiet ones", "[dsp][v080]")
{
    checkShaper<dsp::shapers::Tanh> ("Tanh");
    checkShaper<dsp::shapers::Atan> ("Atan");
    checkShaper<dsp::shapers::Cubic> ("Cubic");
    checkShaper<dsp::shapers::HardClip> ("HardClip");
    checkShaper<dsp::shapers::SineFold> ("SineFold");
}

TEST_CASE ("Saturation still hides the false tones of loud, high notes", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    const auto loud = sine (sr, 1.0, 7000.0, 2.0f);
    auto bare = loud;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < bare.getNumSamples(); ++i)
            bare.setSample (ch, i, dsp::shapers::Tanh::at (loud.getSample (ch, i)).y);
    const double bareDb = aliasDb (bare, sr, 7000.0), shapedDb = aliasDb (shape<dsp::shapers::Tanh> (loud), sr, 7000.0);
    INFO ("bare curve " << bareDb << " dB, shaped " << shapedDb << " dB");
    CHECK (shapedDb < bareDb - 10.0);
}

TEST_CASE ("Effects with saturation sound the same at 44.1 and 96 kHz", "[dsp][v080]")
{
    struct Case { EffectId id; std::vector<std::pair<const char*, float>> settings; };
    const Case cases[] {
        { EffectId::presoori, { { "threshold", 0.0f }, { "saturation", 50.0f } } },
        { EffectId::diilei, { { "mode", 0.0f }, { "killdry", 1.0f }, { "sync", 0.0f }, { "time", 50.0f }, { "tone", 20000.0f }, { "feedback", 0.0f } } },
        { EffectId::diilei, { { "mode", 1.0f }, { "killdry", 1.0f }, { "sync", 0.0f }, { "time", 50.0f }, { "tone", 20000.0f }, { "feedback", 0.0f } } },
        { EffectId::chorus, { { "killdry", 1.0f }, { "voices", 0.0f }, { "depth", 0.0f }, { "drift", 0.0f }, { "tone", 20000.0f } } },
        { EffectId::masteri, { { "warmth", 100.0f }, { "quality", 0.0f } } },
        { EffectId::loyly, { { "grain", 0.0f }, { "wobble", 0.0f }, { "quality", 0.0f } } },
        { EffectId::nakkimuki, {} },
        { EffectId::limitteri, { { "style", 2.0f } } },
        { EffectId::dissari, { { "drive", 6.0f } } },
    };
    constexpr std::array<double, 8> tones { 180.0, 700.0, 1900.0, 3700.0, 5900.0, 7900.0, 10100.0, 12300.0 };
    for (const auto& c : cases)
    {
        INFO (key (c.id));
        std::array<std::array<double, tones.size()>, 2> level {};
        for (int at = 0; at < 2; ++at)
        {
            const double sr = at == 0 ? 44100.0 : 96000.0;
            Rig r (c.id, sr);
            for (auto [k, v] : c.settings)
                r.set (key (c.id) + "." + k, v);
            auto in = silence ((int) (sr * 1.5));
            for (double hz : tones)
                for (int ch = 0; ch < 2; ++ch)
                    in.addFrom (ch, 0, sine (sr, 1.5, hz, 0.015f), ch, 0, in.getNumSamples());
            const auto out = r.run (in);
            for (size_t t = 0; t < tones.size(); ++t)
                level[(size_t) at][t] = toneDb (out, sr, tones[t], (int) (sr * 0.7));
        }
        for (size_t t = 0; t < tones.size(); ++t)
        {
            INFO (tones[t] << " Hz: " << level[0][t] << " dB at 44.1 kHz, " << level[1][t] << " dB at 96 kHz");
            CHECK (level[0][t] == Approx (level[1][t]).margin (0.6));
        }
    }
}

namespace
{
    /** A plucked bass note without its own lowest tone, as a thin recording leaves it. */
    juce::AudioBuffer<float> thinNote (double sr, double seconds, double hz)
    {
        auto b = silence ((int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            double x = 0.0;
            for (int h = 2; h <= 7; ++h)
                x += std::sin (twoPi * hz * h * t + 0.7 * h) / h;
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) (0.25 * std::exp (-t) * x));
        }
        return b;
    }

    float loudness (const juce::AudioBuffer<float>& b, double sr)
    {
        dsp::LoudnessMeter m;
        m.prepare (sr);
        m.process (b, b.getNumSamples());
        return m.integrated;
    }

    struct FattenerRig : Rig
    {
        explicit FattenerRig (int source, double rate = 48000.0) : Rig (EffectId::nakkimuki, rate)
        {
            set ("nakkimuki.source", (float) source);
            set ("nakkimuki.fat", 0.0f);
            set ("nakkimuki.grease", 0.0f);
        }
    };
}

TEST_CASE ("Sub Note plays the note of a thin bass, an octave down when it is high, and no louder", "[dsp][v080]")
{
    for (double sr : { 44100.0, 96000.0 })
        for (float quality : { 0.0f, 1.0f })
            for (auto [hz, subHz] : { std::pair { 41.2, 41.2 }, { 61.7, 61.7 }, { 98.0, 49.0 }, { 146.8, 73.4 } })
            {
                INFO (sr << " Hz, quality " << quality << ", note " << hz << " Hz");
                const auto note = thinNote (sr, 1.5, hz);
                const int from = (int) (0.3 * sr);
                FattenerRig r (1, sr);
                r.set ("nakkimuki.quality", quality);
                r.run (note);
                const auto without = r.run (note);
                r.set ("nakkimuki.subnote", 100.0f);
                r.run (note);
                const auto with = r.run (note);
                const double sub = toneDb (with, sr, subHz, from);
                CHECK (sub > rmsDb (without, from) - 4.0);
                CHECK (sub > toneDb (without, sr, subHz, from) + 25.0);
                for (double other : { 0.841, 1.189 }) // three semitones either way
                    CHECK (toneDb (with, sr, subHz * other, from) < sub - 25.0);
                CHECK (loudness (with, sr) == Approx (loudness (without, sr)).margin (0.8));
            }
}

TEST_CASE ("Sub Note keeps out where nothing is missing or nothing has a note", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    auto changeDb = [&] (int source, const juce::AudioBuffer<float>& in)
    {
        FattenerRig plain (source), withSub (source);
        withSub.set ("nakkimuki.subnote", 100.0f);
        const auto a = plain.run (in);
        auto b = withSub.run (in);
        for (int ch = 0; ch < 2; ++ch)
            b.addFrom (ch, 0, a, ch, 0, a.getNumSamples(), -1.0f);
        return rmsDb (b, (int) (0.5 * sr)) - rmsDb (a, (int) (0.5 * sr));
    };
    CHECK (changeDb (1, sine (sr, 1.5, 55.0, 0.3f)) < -20.0);  // a full, low bass
    CHECK (changeDb (0, noise (sr, 1.5, 0.3f, 3)) < -30.0);    // a hiss
    CHECK (changeDb (3, sine (sr, 1.5, 659.3, 0.3f)) < -60.0); // a lead far above the range
    CHECK (changeDb (7, sine (sr, 1.5, 55.0, 0.3f)) < -100.0); // hats have no note to follow
}

TEST_CASE ("Sub Note comes and goes without a click", "[dsp][v080]")
{
    constexpr double sr = 48000.0;
    const auto note = thinNote (sr, 0.4, 55.0);
    FattenerRig plain (1), moved (1);
    for (auto* r : { &plain, &moved })
    {
        r->set ("nakkimuki.autogain", 0.0f);
        r->set ("nakkimuki.ceiling", 0.0f);
        r->run (note);
    }
    dsp::CutFilter high;
    high.setup (true, sr, 1000.0f, 8);
    double loudest = -200.0;
    for (float amount : { 100.0f, 100.0f, 0.0f, 60.0f, 0.0f })
    {
        moved.set ("nakkimuki.subnote", amount);
        auto sub = moved.run (note);
        const auto a = plain.run (note);
        for (int ch = 0; ch < 2; ++ch)
            sub.addFrom (ch, 0, a, ch, 0, a.getNumSamples(), -1.0f);
        for (int i = 0; i < sub.getNumSamples(); ++i)
            loudest = std::max (loudest, (double) dsp::gainToDb (std::abs (high.process (sub.getSample (0, i), 0))));
    }
    INFO ("loudest thing above 1 kHz " << loudest << " dBFS");
    CHECK (loudest < -60.0);
}

namespace
{
    /** Four short hits a second. */
    juce::AudioBuffer<float> hits (double sr, double seconds, float amp)
    {
        auto b = silence ((int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = std::fmod (i / sr, 0.25);
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) (std::cos (twoPi * 700.0 * t) * std::exp (-t / 0.0015)));
        }
        return b;
    }

    /** How far a steady 5 kHz tone is turned down right after the hits, against just before the next one. */
    double duckedDb (const juce::AudioBuffer<float>& b, double sr, int channel, int latency)
    {
        auto level = [&] (double from)
        {
            juce::AudioBuffer<float> part (1, (int) (0.01 * sr));
            part.copyFrom (0, 0, b, channel, latency + (int) (from * sr), part.getNumSamples());
            return toneDb (part, sr, 5000.0, 0);
        };
        double sum = 0.0;
        for (int k = 4; k < 8; ++k)
            sum += level (0.25 * k + 0.235) - level (0.25 * k + 0.012);
        return sum / 4.0;
    }

    struct LimiterRig : Rig
    {
        explicit LimiterRig (std::initializer_list<std::pair<const char*, float>> settings, double rate = 48000.0) : Rig (EffectId::limitteri, rate)
        {
            for (auto [k, v] : settings)
                set (juce::String ("limitteri.") + k, v);
            run (silence (4 * block)); // the latency is told to the host between blocks
        }
    };
}

TEST_CASE ("Clip leaves the limiter less to turn down on hits, and keeps off everything else", "[dsp][limitteri][v080]")
{
    constexpr double sr = 48000.0;
    auto drums = hits (sr, 2.5, 0.9f);
    const auto tone = sine (sr, 2.5, 5000.0, 0.02f);
    for (int ch = 0; ch < 2; ++ch)
        drums.addFrom (ch, 0, tone, ch, 0, drums.getNumSamples());
    auto run = [] (const juce::AudioBuffer<float>& in, float gain, float clip)
    {
        LimiterRig r ({ { "gain", gain }, { "clip", clip } });
        return r.run (in);
    };
    LimiterRig any ({});
    const int latency = any.p.getLatencySamples();
    const double without = duckedDb (run (drums, 9.0f, 0.0f), sr, 0, latency), with = duckedDb (run (drums, 9.0f, 6.0f), sr, 0, latency);
    INFO ("the tone ducks by " << without << " dB without Clip, " << with << " dB with 6 dB of it");
    CHECK (without > 6.0);
    CHECK (with < 0.5 * without);

    // Below the ceiling nothing is touched, however loud the hits are against the rest.
    auto quiet = drums;
    quiet.applyGain (0.8f);
    const auto passed = run (quiet, 0.0f, 6.0f);
    float difference = 0.0f;
    for (int i = 0; i + latency < quiet.getNumSamples(); ++i)
        difference = std::max (difference, std::abs (passed.getSample (0, i + latency) - quiet.getSample (0, i)));
    CHECK (difference == 0.0f);

    // A note that stays over the ceiling is the limiter's job: clipping it would be heard.
    for (double hz : { 45.0, 220.0, 3000.0 })
    {
        INFO (hz << " Hz");
        const auto note = sine (sr, 1.5, hz, 0.8f);
        const auto limited = run (note, 6.0f, 0.0f);
        auto both = run (note, 6.0f, 6.0f);
        for (int ch = 0; ch < 2; ++ch)
            both.addFrom (ch, 0, limited, ch, 0, both.getNumSamples(), -1.0f);
        CHECK (rmsDb (both, (int) (0.7 * sr)) < -70.0);
    }
}

TEST_CASE ("With Clip on, Kuri-Kalle still keeps to its ceiling and reports its latency", "[dsp][limitteri][v080]")
{
    for (double sr : { 44100.0, 96000.0 })
        for (float style : { 0.0f, 1.0f, 2.0f, 3.0f })
        {
            INFO (sr << " Hz, style " << style);
            LimiterRig r ({ { "gain", 12.0f }, { "ceiling", -1.0f }, { "clip", 4.0f }, { "style", style } }, sr);
            auto in = noise (sr, 1.0, 0.2f, 5);
            const auto drums = hits (sr, 1.0, 0.9f);
            for (int ch = 0; ch < 2; ++ch)
                in.addFrom (ch, 0, drums, ch, 0, in.getNumSamples());
            const auto out = r.run (in);
            float peak = 0.0f;
            dsp::TruePeakDetector detector;
            for (int i = 0; i < out.getNumSamples(); ++i)
                peak = std::max (peak, detector.process (out.getSample (0, i), 0));
            CHECK (out.getMagnitude (0, out.getNumSamples()) <= dsp::dbToGain (-1.0f) * 1.0001f);
            CHECK (dsp::gainToDb (peak) < -0.8f);
        }

    for (auto [clip, lookahead, truePeak] : { std::tuple { 0.0f, 2.0f, 1.0f }, { 6.0f, 2.0f, 1.0f }, { 6.0f, 7.0f, 0.0f } })
    {
        INFO ("Clip " << clip << ", Lookahead " << lookahead << ", True Peak " << truePeak);
        LimiterRig r ({ { "clip", clip }, { "lookahead", lookahead }, { "truepeak", truePeak } });
        auto in = silence (4096);
        in.setSample (0, 100, 0.5f);
        in.setSample (1, 100, 0.5f);
        const auto out = r.run (in);
        CHECK (out.getSample (0, 100 + r.p.getLatencySamples()) == 0.5f);
    }
}

TEST_CASE ("Stereo Link decides whether hits on one side turn down the other", "[dsp][limitteri][v080]")
{
    constexpr double sr = 48000.0;
    auto in = hits (sr, 2.5, 0.9f);
    in.copyFrom (1, 0, sine (sr, 2.5, 5000.0, 0.05f), 1, 0, in.getNumSamples()); // hits left, a tone right
    std::array<double, 3> ducked {};
    for (int k = 0; k < 3; ++k)
    {
        LimiterRig r ({ { "gain", 9.0f }, { "link", 100.0f - 50.0f * (float) k } });
        const auto out = r.run (in);
        ducked[(size_t) k] = duckedDb (out, sr, 1, r.p.getLatencySamples());
        CHECK (out.getMagnitude (0, out.getNumSamples()) <= dsp::dbToGain (-1.0f) * 1.0001f);
    }
    INFO ("the right side ducks by " << ducked[0] << ", " << ducked[1] << " and " << ducked[2] << " dB at 100, 50 and 0 % link");
    CHECK (ducked[0] > 6.0);
    CHECK (ducked[1] == Approx (0.5 * ducked[0]).margin (1.0));
    CHECK (std::abs (ducked[2]) < 0.05);

    // Turned back up it is the linked limiter again.
    LimiterRig turned ({ { "gain", 9.0f }, { "link", 0.0f } }), linked ({ { "gain", 9.0f } });
    turned.run (in);
    linked.run (in);
    turned.set ("limitteri.link", 100.0f);
    turned.run (in);
    linked.run (in);
    auto a = turned.run (in);
    const auto b = linked.run (in);
    for (int ch = 0; ch < 2; ++ch)
        a.addFrom (ch, 0, b, ch, 0, a.getNumSamples(), -1.0f);
    CHECK (rmsDb (a, 0) < -110.0);
}

TEST_CASE ("The master meter reads loudness, range and true peak right, and starts afresh after silence", "[dsp][limitteri][masteri][v080]")
{
    constexpr double sr = 48000.0;
    dsp::MasterMeter meter;
    meter.prepare (sr);
    auto play = [&] (const juce::AudioBuffer<float>& b)
    {
        for (int pos = 0; pos < b.getNumSamples(); pos += block)
        {
            juce::AudioBuffer<float> chunk (2, std::min (block, b.getNumSamples() - pos));
            for (int ch = 0; ch < 2; ++ch)
                chunk.copyFrom (ch, 0, b, ch, pos, chunk.getNumSamples());
            meter.process (chunk, chunk.getNumSamples(), chunk.getMagnitude (0, chunk.getNumSamples()));
        }
        return meter.get();
    };
    // A 1 kHz tone on both sides at -20 dBFS is -20 LUFS (ITU-R BS.1770).
    auto m = play (sine (sr, 10.0, 997.0, 0.1f));
    CHECK (m.integrated == Approx (-20.0f).margin (0.1));
    CHECK (m.shortTerm == Approx (-20.0f).margin (0.1));
    CHECK (m.correlation == Approx (1.0f).margin (0.01));
    CHECK (m.peakToLoudness() == Approx (0.0f).margin (0.2));
    // Then ten seconds 10 dB louder: half of the time each, so the range is those 10 dB.
    m = play (sine (sr, 10.0, 997.0, 0.316f));
    REQUIRE (m.haveRange);
    CHECK (m.range == Approx (10.0f).margin (0.5));

    // After two seconds of silence the next song starts from nothing.
    play (silence ((int) (2.5 * sr)));
    auto between = silence ((int) sr); // peaks that fall between the samples: 3 dB over the highest sample
    for (int i = 0; i < between.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            between.setSample (ch, i, 0.05f * (float) std::sin (0.25 * twoPi * (i + 0.5)) * (ch == 0 ? 1.0f : -1.0f));
    m = play (between);
    CHECK (m.truePeak == Approx (dsp::gainToDb (0.05f)).margin (0.2));
    CHECK (m.correlation == Approx (-1.0f).margin (0.01));
    CHECK_FALSE (m.haveRange);
    meter.restart();
    CHECK (play (silence (block)).integrated < -69.0f);
}

TEST_CASE ("Kuri-Kalle says what streaming services will do with the song", "[limitteri][v080]")
{
    constexpr double sr = 48000.0;
    LimiterRig r ({ { "ceiling", 0.0f }, { "target", 1.0f } });
    r.run (sine (sr, 4.0, 997.0, 0.98f));
    auto& kalle = dynamic_cast<MasterMetered&> (r.p.getEffectHost().get ((int) EffectId::limitteri));
    CHECK (kalle.getMeters().integrated == Approx (-0.2f).margin (0.15));
    CHECK (kalle.playbackNote().startsWith ("Spotify will turn this down 13"));
    CHECK (kalle.codecWarning().isNotEmpty());
    r.set ("limitteri.ceiling", -1.0f);
    r.run (silence ((int) (2.5 * sr)));
    r.run (sine (sr, 4.0, 997.0, 0.98f));
    CHECK (kalle.codecWarning().isEmpty());
}

namespace
{
    /** Noise between two frequencies, on for `length` seconds from each of `starts`, with soft or hard edges. */
    juce::AudioBuffer<float> bursts (double sr, double seconds, float lowHz, float highHz, float amp, std::vector<double> starts, double length, double fade, int seed)
    {
        auto b = noise (sr, seconds, amp, seed);
        b.copyFrom (1, 0, b, 0, 0, b.getNumSamples()); // the same on both sides
        dsp::CutFilter low, high;
        low.setup (true, sr, lowHz, 8);
        high.setup (false, sr, highHz, 8);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            double on = 0.0;
            for (double start : starts)
            {
                const double t = i / sr - start;
                on = std::max (on, std::min (1.0, std::min (t, length - t) / fade));
            }
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, high.process (low.process (b.getSample (ch, i), ch), ch) * (float) std::max (0.0, on));
        }
        return b;
    }

    void addTo (juce::AudioBuffer<float>& b, const juce::AudioBuffer<float>& more, float left = 1.0f, float right = 1.0f)
    {
        b.addFrom (0, 0, more, 0, 0, b.getNumSamples(), left);
        b.addFrom (1, 0, more, 1, 0, b.getNumSamples(), right);
    }

    /** What happened between two moments to the sound between two frequencies, in dB. */
    double changeDb (const juce::AudioBuffer<float>& in, const juce::AudioBuffer<float>& out, double sr, float lowHz, float highHz, double from, double to, int latency = 0)
    {
        auto level = [&] (const juce::AudioBuffer<float>& b, int late)
        {
            dsp::CutFilter low, high;
            low.setup (true, sr, lowHz, 4);
            high.setup (false, sr, highHz, 4);
            double sum = 0.0;
            for (int i = 0; i < (int) (to * sr) + late; ++i)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double x = high.process (low.process (b.getSample (ch, i), ch), ch);
                    if (i >= (int) (from * sr) + late)
                        sum += x * x;
                }
            return 10.0 * std::log10 (sum + 1.0e-12);
        };
        return level (out, latency) - level (in, 0);
    }

    struct HushRig : Rig
    {
        explicit HushRig (std::initializer_list<std::pair<const char*, float>> settings, double rate = 48000.0) : Rig (EffectId::diiassari, rate)
        {
            for (auto [k, v] : settings)
                set (juce::String ("diiassari.") + k, v);
            run (silence (4 * block));
        }
    };

    /** A vowel: a voice's notes on 180 Hz, with an edge around 3.2 kHz as loud as asked. */
    juce::AudioBuffer<float> vowel (double sr, double seconds, float amp, float edge)
    {
        auto b = silence ((int) (sr * seconds));
        for (int h = 1; h <= 25; ++h)
        {
            const double hz = 180.0 * h;
            const double part = 1.0 / h + edge * std::exp (-std::pow ((hz - 3200.0) / 500.0, 2.0));
            addTo (b, sine (sr, seconds, hz, amp * (float) part));
        }
        return b;
    }
}

TEST_CASE ("Full Mix finds a singer's S behind kick and bass, and lets hats pass", "[dsp][diiassari][v080]")
{
    constexpr double sr = 48000.0;
    // A loud bass, a voice in the middle with an S each second, and hats on the right.
    auto mix = sine (sr, 4.0, 60.0, 0.35f);
    addTo (mix, vowel (sr, 4.0, 0.05f, 0.0f));
    addTo (mix, bursts (sr, 4.0, 5000.0f, 9500.0f, 0.4f, { 1.4, 2.4, 3.4 }, 0.14, 0.02, 1));
    addTo (mix, bursts (sr, 4.0, 7000.0f, 16000.0f, 0.12f, { 1.0, 1.75, 2.0, 2.75, 3.0, 3.75 }, 0.04, 0.001, 2), 0.25f, 1.0f);
    auto measure = [&] (float detection)
    {
        HushRig r ({ { "detection", detection } });
        const auto out = r.run (mix);
        return std::pair { changeDb (mix, out, sr, 5500.0f, 9000.0f, 2.42, 2.52), changeDb (mix, out, sr, 8000.0f, 15000.0f, 2.75, 2.79) };
    };
    const auto [sBefore, hatBefore] = measure (0.0f);
    const auto [s, hat] = measure (2.0f);
    INFO ("Relative: S " << sBefore << " dB, hat " << hatBefore << " dB; Full Mix: S " << s << " dB, hat " << hat << " dB");
    CHECK (s < -5.0);
    CHECK (s < sBefore - 3.0); // the bass hides the S from Relative
    CHECK (hat > -1.0);
}

TEST_CASE ("Part works on the middle or the sides and leaves the other alone", "[dsp][diiassari][v080]")
{
    constexpr double sr = 48000.0;
    auto in = silence ((int) sr);
    addTo (in, bursts (sr, 1.0, 5000.0f, 9000.0f, 0.3f, { 0.3 }, 0.5, 0.01, 3));               // in the middle
    addTo (in, bursts (sr, 1.0, 5000.0f, 9000.0f, 0.3f, { 0.3 }, 0.5, 0.01, 4), 1.0f, -1.0f);  // at the sides
    for (float part : { 1.0f, 2.0f })
    {
        INFO ("Part " << part);
        HushRig r ({ { "part", part }, { "harsh", 50.0f } });
        const auto out = r.run (in);
        double worked = 0.0, workedBefore = 0.0, left = 0.0;
        for (int i = (int) (0.4 * sr); i < (int) (0.7 * sr); ++i)
        {
            const float sign = part < 1.5f ? 1.0f : -1.0f;
            const double a = in.getSample (0, i) + sign * in.getSample (1, i), b = out.getSample (0, i) + sign * out.getSample (1, i);
            const double c = in.getSample (0, i) - sign * in.getSample (1, i), d = out.getSample (0, i) - sign * out.getSample (1, i);
            workedBefore += a * a;
            worked += b * b;
            left = std::max (left, std::abs (c - d));
        }
        CHECK (10.0 * std::log10 (worked / workedBefore) < -5.0);
        CHECK (left < 1.0e-6);
    }
}

TEST_CASE ("Harsh Mids softens the edge of a hard vowel, not a soft one or an S", "[dsp][diiassari][v080]")
{
    constexpr double sr = 48000.0;
    auto change = [&] (const juce::AudioBuffer<float>& in, float lowHz, float highHz)
    {
        HushRig r ({ { "range", 0.0f }, { "harsh", 100.0f } });
        return changeDb (in, r.run (in), sr, lowHz, highHz, 0.4, 1.0);
    };
    const auto hard = vowel (sr, 1.0, 0.1f, 0.7f), soft = vowel (sr, 1.0, 0.1f, 0.0f);
    CHECK (change (hard, 2600.0f, 3800.0f) < -4.0);
    CHECK (std::abs (change (hard, 100.0f, 900.0f)) < 0.3);
    CHECK (change (soft, 2600.0f, 3800.0f) > -0.5);
    CHECK (change (bursts (sr, 1.0, 5000.0f, 10000.0f, 0.3f, { 0.2 }, 0.8, 0.01, 6), 2600.0f, 10000.0f) > -0.5);
}

TEST_CASE ("Lookahead catches the start of an S, and its latency is exact", "[dsp][diiassari][v080]")
{
    for (double sr : { 44100.0, 96000.0 })
    {
        auto in = vowel (sr, 1.0, 0.02f, 0.0f);
        addTo (in, bursts (sr, 1.0, 5000.0f, 10000.0f, 0.4f, { 0.5 }, 0.2, 0.0005, 7));
        std::array<double, 2> start {};
        for (int k = 0; k < 2; ++k)
        {
            HushRig r ({ { "lookahead", 2.0f * (float) k } }, sr);
            CHECK (r.p.getLatencySamples() == juce::roundToInt (0.002 * k * sr));
            start[(size_t) k] = changeDb (in, r.run (in), sr, 5500.0f, 9000.0f, 0.5, 0.502, r.p.getLatencySamples());
        }
        INFO (sr << " Hz: the first 2 ms by " << start[0] << " dB without, " << start[1] << " dB with 2 ms of lookahead");
        CHECK (start[1] < start[0] - 1.5);

        HushRig still ({ { "lookahead", 5.0f }, { "range", 0.0f } }, sr);
        const auto out = still.run (in);
        float difference = 0.0f;
        for (int i = 0, late = still.p.getLatencySamples(); i + late < in.getNumSamples(); ++i)
            difference = std::max (difference, std::abs (out.getSample (0, i + late) - in.getSample (0, i)));
        CHECK (difference < 1.0e-6f);
    }
}
