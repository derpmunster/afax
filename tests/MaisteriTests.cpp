// Maisteri (Mastering Suite): loudness, true peak, mono bass, monitoring, latency,
// linear-phase EQ, reference track and the Assistant.
#include "PluginProcessor.h"
#include "MaisteriSignal.h"
#include "dsp/Dynamics.h"
#include "effects/Masteri.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <map>
#include <thread>

using namespace afax;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    constexpr int tickSamples = 2400; // the editor's ~20 Hz service, in audio time

    struct Rig
    {
        juce::ScopedJuceInitialiser_GUI init;
        AfaxProcessor p;
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buf { 2, block };
        long processed = 0;

        Rig()
        {
            p.setNonRealtime (true);
            p.setPlayConfigDetails (2, 2, sr, block);
            p.prepareToPlay (sr, block);
            set (ParamIDs::effect, (float) EffectId::masteri);
            for (int k = 0; k < 12; ++k)
            {
                buf.clear();
                p.processBlock (buf, midi);
            }
            p.serviceEffects();
            REQUIRE (p.getActiveEffect() == EffectId::masteri);
        }

        Masteri& m() { return dynamic_cast<Masteri&> (p.getEffectHost().get ((int) EffectId::masteri)); }

        void set (const juce::String& id, float plain)
        {
            auto* prm = p.getState().getParameter (id);
            INFO ("parameter " << id);
            REQUIRE (prm != nullptr);
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
            p.serviceEffects();
        }
        void setM (const juce::String& name, float plain) { set ("masteri." + name, plain); }
        float getM (const juce::String& name)
        {
            auto* prm = p.getState().getParameter ("masteri." + name);
            return prm->convertFrom0to1 (prm->getValue());
        }

        void loadPreset (const juce::String& name)
        {
            for (auto& e : p.getPresets().getEntries (EffectId::masteri))
                if (e.name == name)
                {
                    p.getPresets().load (e);
                    p.serviceEffects();
                    return;
                }
            FAIL ("no preset " << name);
        }

        /** Runs `in` through the plugin (ticking the message-thread service as a host
            would), returning the output. */
        juce::AudioBuffer<float> run (const juce::AudioBuffer<float>& in)
        {
            // Every output sample is written (the last block may be short), so nothing is
            // left uninitialised: on macOS fresh memory is not zeroed.
            juce::AudioBuffer<float> out (2, in.getNumSamples());
            out.clear();
            for (int pos = 0; pos < in.getNumSamples(); pos += block)
            {
                const int len = std::min (block, in.getNumSamples() - pos);
                juce::AudioBuffer<float> chunk (buf.getArrayOfWritePointers(), 2, len);
                for (int ch = 0; ch < 2; ++ch)
                    chunk.copyFrom (ch, 0, in, std::min (ch, in.getNumChannels() - 1), pos, len);
                p.processBlock (chunk, midi);
                for (int ch = 0; ch < 2; ++ch)
                    out.copyFrom (ch, pos, chunk, ch, 0, len);
                processed += len;
                if (processed % tickSamples < len)
                    p.serviceEffects();
            }
            return out;
        }
    };

    float integratedLufs (const juce::AudioBuffer<float>& b, int from)
    {
        dsp::LoudnessMeter m;
        m.prepare (sr);
        juce::AudioBuffer<float> part (2, b.getNumSamples() - from);
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, from, part.getNumSamples());
        m.process (part, part.getNumSamples());
        return m.integrated;
    }

    /** True peak measured independently: 4x FIR oversampling. */
    float truePeakDb (const juce::AudioBuffer<float>& b)
    {
        juce::dsp::Oversampling<float> os (2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true);
        os.initProcessing ((size_t) b.getNumSamples());
        juce::AudioBuffer<float> copy (b);
        juce::dsp::AudioBlock<float> blk (copy);
        auto up = os.processSamplesUp (blk);
        float peak = 0.0f;
        for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                peak = std::max (peak, std::abs (up.getSample ((int) ch, (int) i)));
        return juce::Decibels::gainToDecibels (peak, -100.0f);
    }

    juce::AudioBuffer<float> silence (double seconds) { juce::AudioBuffer<float> b (2, (int) (sr * seconds)); b.clear(); return b; }

    /** A sound on disk that Maisteri has loaded as its reference track. */
    struct Reference
    {
        Reference (Rig& rig, const juce::AudioBuffer<float>& sound) : r (rig)
        {
            {
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (file);
                auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
                REQUIRE (w != nullptr);
                w->writeFromAudioSampleBuffer (sound, 0, sound.getNumSamples());
            }
            r.m().loadReference (file);
            for (int i = 0; i < 300 && ! r.m().hasReference(); ++i)
            {
                std::this_thread::sleep_for (std::chrono::milliseconds (10));
                r.p.serviceEffects();
            }
            REQUIRE (r.m().hasReference());
        }
        ~Reference()
        {
            r.m().clearReference();
            file.deleteFile();
        }

        Rig& r;
        const juce::File file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("afax-ref", ".wav", false);
    };

    void listenAndPropose (Rig& r, const juce::AudioBuffer<float>& music)
    {
        r.setM ("assistant", 1.0f);
        r.run (music);
        r.run (music);
        r.run (silence (2.0)); // playback stops: the Assistant finishes
        REQUIRE (r.getM ("assistant") < 0.5f);
    }

    void applyAll (Rig& r)
    {
        UndoHistory::ScopedGroup group (r.p.getUndo(), "Assistant");
        for (const auto& s : r.m().getSuggestions())
            if (auto* prm = r.p.getState().getParameter (r.m().paramId (s.param)))
                UndoHistory::setAsGesture (*prm, prm->convertTo0to1 (s.value));
        r.m().clearSuggestions();
        r.p.serviceEffects();
    }
} // namespace

TEST_CASE ("Maisteri presets keep their v0.3 loudness (within 0.5 dB)", "[dsp][masteri]")
{
    static const std::map<std::string, float> before {
        { "Default", -13.26f },
        { "Master: Streaming, Balanced", -12.47f },
        { "Master: Club, Loud and Wide", -9.19f },
        { "Acoustic: Gentle", -13.81f },
        { "Master: Analog Warm", -12.28f },
        { "Voice: Podcast", -11.37f },
        { "Electronic: House", -10.26f },
        { "Electronic: Deep House", -11.33f },
        { "Electronic: Techno", -9.61f },
        { "Electronic: Trance", -9.85f },
        { "Electronic: Drum and Bass", -8.57f },
        { "Electronic: Dubstep", -8.42f },
        { "Electronic: Hardstyle", -8.31f },
        { "Electronic: Future Bass", -9.44f },
        { "Electronic: Synthwave", -11.32f },
        { "Electronic: Ambient", -13.87f },
        { "Hip-Hop: Trap", -8.78f },
        { "Hip-Hop: Boom Bap", -11.46f },
        { "Hip-Hop: Drill", -8.62f },
        { "Hip-Hop: Lo-Fi Beats", -13.31f },
        { "Hip-Hop: Phonk", -8.79f },
        { "R&B: Modern Smooth", -11.46f },
        { "R&B: Neo Soul", -12.42f },
        { "Pop: Modern Radio", -10.25f },
        { "Pop: Ballad", -12.72f },
        { "Pop: Dance Pop", -9.86f },
        { "Pop: Indie", -12.29f },
        { "Pop: Hyperpop", -7.53f },
        { "Pop: Iskelmä", -11.55f },
        { "Rock: Modern", -10.76f },
        { "Rock: Classic", -12.64f },
        { "Rock: Punk", -10.60f },
        { "Metal: Modern Heavy", -9.12f },
        { "Metal: Melodic and Symphonic", -10.80f },
        { "Metal: Doom and Stoner", -11.64f },
        { "Acoustic: Folk and Songwriter", -13.65f },
        { "Acoustic: Country", -11.76f },
        { "Acoustic: Jazz", -14.31f },
        { "Acoustic: Classical", -14.73f },
        { "Funk: Funk and Disco", -11.74f },
        { "Reggae: Reggae and Dub", -11.81f },
        { "Latin: Reggaeton", -9.42f },
        { "World: Afrobeats", -10.49f },
        { "Cinematic: Film and Game Score", -13.68f },
        { "Electronic: Psytrance", -9.72f },
        { "Electronic: Minimal Techno", -10.37f },
        { "Electronic: Hard Techno", -8.85f },
        { "Electronic: UK Garage", -9.83f },
        { "Hip-Hop: Grime", -8.70f },
        { "Pop: K-Pop", -9.64f },
        { "Pop: Suomipop", -11.15f },
        { "Rock: Indie and Alternative", -11.50f },
        { "Metal: Metalcore", -9.38f },
        { "Metal: Black Metal", -10.24f },
        { "Latin: Latin and Salsa", -10.84f },
        { "Soul: Soul and Gospel", -11.38f },
    };
    const auto sig = test::makeMasterTestSignal (sr, 8.0);
    for (const auto& [name, lufs] : before)
    {
        Rig r;
        r.loadPreset (juce::String::fromUTF8 (name.c_str()));
        const auto out = r.run (sig);
        INFO ("preset " << name);
        CHECK (integratedLufs (out, (int) (2 * sr)) == Catch::Approx (lufs).margin (0.5));
    }
}

TEST_CASE ("Maisteri true peak never passes the ceiling", "[dsp][masteri]")
{
    for (float ceiling : { -1.0f, -0.3f, -2.0f })
    {
        Rig r;
        r.setM ("loudness", 16.0f);
        r.setM ("ceiling", ceiling);
        const auto out = r.run (test::makeMasterTestSignal (sr, 6.0));
        INFO ("ceiling " << ceiling);
        CHECK (truePeakDb (out) <= ceiling + 0.1f);
    }
}

TEST_CASE ("Maisteri Mono Bass removes stereo below its frequency (24 dB/oct)", "[dsp][masteri]")
{
    Rig r;
    for (auto [k, v] : std::initializer_list<std::pair<const char*, float>> { { "loudness", 0.0f }, { "glue", 0.0f }, { "warmth", 0.0f },
                                                                             { "monobass", 120.0f }, { "ceiling", 0.0f } })
        r.setM (k, v);
    juce::AudioBuffer<float> in (2, (int) (sr * 2));
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const float s = 0.1f * std::sin (2.0f * juce::MathConstants<float>::pi * 60.0f * (float) i / (float) sr);
        in.setSample (0, i, s);
        in.setSample (1, i, -s); // pure side at 60 Hz, one octave below the split
    }
    const auto out = r.run (in);
    double sideIn = 0, sideOut = 0;
    for (int i = (int) sr; i < in.getNumSamples(); ++i)
    {
        sideIn += std::pow (0.5 * (in.getSample (0, i) - in.getSample (1, i)), 2.0);
        sideOut += std::pow (0.5 * (out.getSample (0, i) - out.getSample (1, i)), 2.0);
    }
    CHECK (10.0 * std::log10 (sideOut / sideIn) < -24.0);
}

TEST_CASE ("Maisteri Compare plays the input at the master's loudness", "[dsp][masteri]")
{
    const auto sig = test::makeMasterTestSignal (sr, 10.0);
    Rig master;
    master.setM ("loudness", 8.0f);
    const float masterLufs = integratedLufs (master.run (sig), (int) (4 * sr));

    Rig r;
    r.setM ("loudness", 8.0f);
    r.setM ("compare", 1.0f);
    const float compareLufs = integratedLufs (r.run (sig), (int) (4 * sr));
    CHECK (compareLufs == Catch::Approx (masterLufs).margin (0.5));
}

TEST_CASE ("Maisteri reports its latency exactly, in every mode", "[dsp][masteri]")
{
    for (int mode = 0; mode < 4; ++mode)
    {
        Rig r;
        for (auto [k, v] : std::initializer_list<std::pair<const char*, float>> { { "loudness", 0.0f }, { "glue", 0.0f }, { "warmth", 0.0f },
                                                                                 { "monobass", 20.0f }, { "ceiling", 0.0f }, { "width", 100.0f } })
            r.setM (k, v);
        r.setM ("eqmode", (float) (mode & 1));
        r.setM ("quality", (float) (mode >> 1));
        r.setM ("lookahead", 2.0f);
        std::this_thread::sleep_for (std::chrono::milliseconds (100)); // linear kernel built in the background
        r.p.serviceEffects();
        r.run (silence (0.3));
        std::this_thread::sleep_for (std::chrono::milliseconds (100));
        r.run (silence (0.2));

        juce::AudioBuffer<float> in (2, (int) (sr * 0.5));
        in.clear();
        in.setSample (0, 1000, 0.5f);
        in.setSample (1, 1000, 0.5f);
        const auto out = r.run (in);
        int peakAt = 0;
        for (int i = 0; i < out.getNumSamples(); ++i)
            if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, peakAt)))
                peakAt = i;
        INFO ("eq mode " << (mode & 1) << ", quality " << (mode >> 1));
        CHECK (std::abs ((peakAt - 1000) - r.p.getLatencySamples()) <= 2);
    }
}

TEST_CASE ("Maisteri Linear-phase EQ matches the Natural curve within 0.5 dB above 40 Hz", "[dsp][masteri]")
{
    auto gainAt = [] (int mode, float freq)
    {
        Rig r;
        for (auto [k, v] : std::initializer_list<std::pair<const char*, float>> { { "loudness", 0.0f }, { "glue", 0.0f }, { "warmth", 0.0f },
                                                                                 { "monobass", 20.0f }, { "ceiling", 0.0f }, { "bass", 3.0f },
                                                                                 { "air", 2.0f }, { "b2gain", 3.0f }, { "b2freq", 300.0f },
                                                                                 { "b3gain", -2.5f }, { "b3freq", 2500.0f }, { "b1gain", 2.0f },
                                                                                 { "b1freq", 60.0f } })
            r.setM (k, v);
        r.setM ("eqmode", (float) mode);
        std::this_thread::sleep_for (std::chrono::milliseconds (100));
        r.p.serviceEffects();
        r.run (silence (0.2));
        juce::AudioBuffer<float> in (2, (int) (sr * 1.5));
        for (int i = 0; i < in.getNumSamples(); ++i)
        {
            const float s = 0.05f * std::sin (2.0f * juce::MathConstants<float>::pi * freq * (float) i / (float) sr);
            in.setSample (0, i, s);
            in.setSample (1, i, s);
        }
        const auto out = r.run (in);
        double a = 0, b = 0;
        for (int i = (int) sr; i < in.getNumSamples(); ++i)
        {
            a += in.getSample (0, i) * in.getSample (0, i);
            b += out.getSample (0, i) * out.getSample (0, i);
        }
        return 10.0 * std::log10 (b / a);
    };
    for (float f : { 45.0f, 60.0f, 120.0f, 300.0f, 1000.0f, 2500.0f, 6000.0f, 12000.0f })
    {
        INFO ("frequency " << f);
        CHECK (gainAt (1, f) == Catch::Approx (gainAt (0, f)).margin (0.5));
    }
}

TEST_CASE ("Maisteri reference track plays at the master's loudness", "[dsp][masteri]")
{
    auto ref = test::makeMasterTestSignal (sr, 6.0);
    ref.applyGain (juce::Decibels::decibelsToGain (-12.0f)); // the reference is the test signal, 12 dB quieter
    Rig r;
    r.setM ("loudness", 6.0f);
    const auto sig = test::makeMasterTestSignal (sr, 8.0);
    r.run (sig);
    const Reference reference (r, ref);
    CHECK (r.m().getReferenceStatus().contains ("LUFS"));
    CHECK (r.p.getState().state.getProperty (Masteri::referenceProperty).toString() == reference.file.getFullPathName());

    const float masterLufs = r.m().getMeters().integrated;
    r.setM ("reference", 1.0f);
    const auto out = r.run (sig);
    CHECK (integratedLufs (out, (int) sr) == Catch::Approx (masterLufs).margin (1.0));

    TonalBalance tb;
    REQUIRE (r.m().getTonalBalance (tb));
    CHECK (tb.haveReference);
    CHECK (tb.haveTarget);
    CHECK (tb.haveMaster);
}

TEST_CASE ("A reference track with a long pause in it plays on while nothing comes in", "[dsp][masteri][rest]")
{
    auto ref = silence (10.0);
    const auto sound = test::makeMasterTestSignal (sr, 1.0);
    for (int ch = 0; ch < 2; ++ch)
        for (const double at : { 0.0, 9.0 })
            ref.copyFrom (ch, (int) (at * sr), sound, ch, 0, sound.getNumSamples());
    Rig r;
    const Reference reference (r, ref);
    r.setM ("reference", 1.0f);
    const auto out = r.run (silence (10.0));
    CHECK (out.getMagnitude ((int) (0.2 * sr), (int) (0.6 * sr)) > 0.1f);
    CHECK (out.getMagnitude ((int) (2.0 * sr), (int) (6.0 * sr)) < 1.0e-4f);
    CHECK (out.getMagnitude ((int) (9.2 * sr), (int) (0.6 * sr)) > 0.1f);
}

TEST_CASE ("Maisteri Assistant proposes with reasons and never applies by itself", "[dsp][masteri][assistant]")
{
    Rig r;
    r.setM ("target", 1.0f); // Streaming -14
    r.setM ("loudness", 0.0f);
    const float bassBefore = r.getM ("bass"), loudBefore = r.getM ("loudness");
    const auto music = test::makeMasterTestSignal (sr, 6.0);
    listenAndPropose (r, music);

    const auto& s = r.m().getSuggestions();
    REQUIRE (! s.empty());
    bool hasLoudness = false;
    for (const auto& x : s)
    {
        if (x.param == "loudness")
        {
            hasLoudness = true;
            CHECK (x.text.contains ("LUFS"));
        }
    }
    CHECK (hasLoudness);
    CHECK (r.getM ("bass") == Catch::Approx (bassBefore));
    CHECK (r.getM ("loudness") == Catch::Approx (loudBefore));

    // Applied together, the suggestions are one undo step.
    applyAll (r);
    CHECK (r.getM ("loudness") > loudBefore);
    REQUIRE (r.p.getUndo().canUndo());
    r.p.getUndo().undo();
    r.p.serviceEffects();
    CHECK (r.getM ("loudness") == Catch::Approx (loudBefore));
}

TEST_CASE ("Maisteri Assistant lands on the loudness target within 0.5 LU", "[dsp][masteri][assistant]")
{
    for (int target : { 1, 2, 4, 6 }) // Streaming -14, Apple -16, CD -9, YouTube -14
    {
        Rig r;
        r.setM ("target", (float) target);
        const auto music = test::makeMasterTestSignal (sr, 6.0);
        listenAndPropose (r, music);
        applyAll (r);
        r.m().startLoudnessTrim();
        for (int pass = 0; pass < 4 && r.m().isTrimming(); ++pass)
            r.run (test::makeMasterTestSignal (sr, 10.0));
        CHECK (! r.m().isTrimming());
        const auto out = r.run (test::makeMasterTestSignal (sr, 8.0));
        INFO ("target " << Masteri::targetInfo (target).name);
        CHECK (integratedLufs (out, (int) (2 * sr)) == Catch::Approx (Masteri::targetLufs (target)).margin (0.5));
    }
}

TEST_CASE ("Maisteri at Simple-view defaults stays light on CPU", "[dsp][masteri][cpu]")
{
    Rig r;
    const auto sig = test::makeMasterTestSignal (sr, 10.0);
    const auto t0 = std::chrono::steady_clock::now();
    r.run (sig);
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    // Budget is 6 % of one core in the release build; allow slack for shared CI machines
    // and the service calls this loop makes.
    CHECK (secs < 10.0 * 0.25);
}

