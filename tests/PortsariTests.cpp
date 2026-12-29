// Portsari: who gets in, how the door moves, and Find Threshold.
#include "TestRig.h"
#include "effects/Portsari.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    /** A tone whose level is `db (seconds)`. */
    template <typename Level>
    Buffer tone (double seconds, double hz, Level&& db, double sr = rate)
    {
        Buffer b (2, (int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = dsp::dbToGain ((float) db (i / sr)) * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr);
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, v);
        }
        return b;
    }

    /** The highest level between two moments, in dB. */
    float peakDb (const Buffer& b, double from, double to, double sr = rate)
    {
        return juce::Decibels::gainToDecibels (b.getMagnitude (0, (int) (from * sr), (int) ((to - from) * sr)), -200.0f);
    }

    void mix (Buffer& into, const Buffer& what)
    {
        for (int ch = 0; ch < 2; ++ch)
            into.addFrom (ch, 0, what, ch, 0, std::min (into.getNumSamples(), what.getNumSamples()));
    }

    struct Door : Rig
    {
        explicit Door (std::initializer_list<std::pair<const char*, float>> values, double atRate = rate, bool key = false) : Rig (EffectId::portsari, atRate, key)
        {
            set ("portsari.lookahead", 0.0f);
            for (auto [name, v] : values)
                set (juce::String ("portsari.") + name, v);
            fx().reset();
        }
        Portsari& fx() { return static_cast<Portsari&> (p.getEffectHost().get ((int) EffectId::portsari)); }
    };

    auto steady (float db) { return [db] (double) { return db; }; }
    /** Loud for `length` seconds at the start of every second, and `quiet` in between. */
    auto hits (float loud, float quiet, double length) { return [=] (double t) { return std::fmod (t, 1.0) < length ? loud : quiet; }; }
} // namespace

TEST_CASE ("Portsari lets loud sounds in untouched and turns quiet ones down by Range", "[portsari]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (float range : { 12.0f, 40.0f })
        {
            INFO (sr << " Hz, Range " << range);
            Door r ({ { "threshold", -30.0f }, { "range", range } }, sr);
            const auto loud = tone (1.0, 440.0, steady (-20.0f), sr);
            const auto out = r.run (loud);
            float most = 0.0f;
            for (int i = loud.getNumSamples() / 2; i < loud.getNumSamples(); ++i)
                most = std::max (most, std::abs (out.getSample (0, i) - loud.getSample (0, i)));
            CHECK (most < 1.0e-6f);
            CHECK (r.fx().getOpening() == Approx (1.0f));
            CHECK (peakDb (r.run (tone (2.0, 440.0, steady (-40.0f), sr)), 1.5, 2.0, sr) == Approx (-40.0f - range).margin (0.1));
            CHECK (r.fx().getOpening() == Approx (0.0f).margin (0.001));
            CHECK (r.fx().getGainReductionDb() == Approx (range).margin (0.1));
        }
}

TEST_CASE ("Portsari with Range at 80 dB is silent when shut", "[portsari]")
{
    Door r ({ { "threshold", -30.0f }, { "range", 80.0f } });
    CHECK (peakDb (r.run (tone (2.0, 440.0, steady (-40.0f))), 1.5, 2.0) < -190.0f);
}

TEST_CASE ("Portsari holds, then lets go over Release", "[portsari]")
{
    for (float hold : { 50.0f, 300.0f })
        for (float release : { 100.0f, 400.0f })
        {
            INFO ("Hold " << hold << ", Release " << release);
            Door r ({ { "threshold", -30.0f }, { "range", 40.0f }, { "hold", hold }, { "release", release } });
            const auto out = r.run (tone (1.0, 1000.0, hits (-10.0f, -40.0f, 0.1)));
            // The listener waits for the next half wave of the lowest note it hears, 20 Hz here, before it believes that a sound has ended.
            const double shut = 0.1 + 0.034 + 0.001 * hold;
            CHECK (peakDb (out, shut - 0.02, shut - 0.01) == Approx (-40.0f).margin (0.6f));
            CHECK (peakDb (out, shut + 0.0005 * release - 0.002, shut + 0.0005 * release + 0.002) == Approx (-60.0f).margin (6.0f));
            CHECK (peakDb (out, shut + 0.001 * release + 0.02, shut + 0.001 * release + 0.05) == Approx (-80.0f).margin (0.6f));
        }
}

TEST_CASE ("Portsari listens for the snare and not for the hi-hat or the kick", "[portsari]")
{
    const auto kick = tone (1.0, 55.0, steady (-6.0f)), snare = tone (1.0, 220.0, steady (-14.0f)), hat = tone (1.0, 9000.0, steady (-10.0f));
    for (auto [choice, opens] : { std::pair { 1.0f, 0 }, std::pair { 2.0f, 1 }, std::pair { 4.0f, 2 } })
    {
        INFO ("Listen For " << choice);
        Door r ({ { "threshold", -24.0f }, { "listenfor", choice } });
        int k = 0;
        for (const auto* sound : { &kick, &snare, &hat })
        {
            r.run (silence (48000));
            r.run (*sound);
            CHECK ((r.fx().getOpening() > 0.5f) == (k++ == opens));
        }
    }
    // The limits work on top of it, and what comes out isn't filtered.
    Door r ({ { "threshold", -24.0f }, { "low", 4000.0f } });
    CHECK (peakDb (r.run (kick), 0.5, 1.0) < -40.0f);
    auto both = kick;
    mix (both, hat);
    const auto out = r.run (both);
    float most = 0.0f;
    for (int i = 24000; i < 48000; ++i)
        most = std::max (most, std::abs (out.getSample (0, i) - both.getSample (0, i)));
    CHECK (most < 1.0e-6f);
}

TEST_CASE ("Portsari Duck makes room and Expand opens bit by bit", "[portsari]")
{
    Door duck ({ { "mode", 1.0f }, { "threshold", -30.0f }, { "range", 12.0f } });
    CHECK (peakDb (duck.run (tone (1.0, 440.0, steady (-20.0f))), 0.5, 1.0) == Approx (-32.0f).margin (0.1));
    CHECK (peakDb (duck.run (tone (2.0, 440.0, steady (-40.0f))), 1.5, 2.0) == Approx (-40.0f).margin (0.1));

    for (float ratio : { 1.5f, 3.0f })
        for (float below : { 4.0f, 10.0f })
        {
            INFO (ratio << ":1, " << below << " dB below");
            Door expand ({ { "mode", 2.0f }, { "threshold", -30.0f }, { "range", 60.0f }, { "ratio", ratio } });
            CHECK (peakDb (expand.run (tone (3.0, 1000.0, steady (-30.0f - below))), 2.0, 3.0) == Approx (-30.0f - below * ratio).margin (1.0f));
        }
}

TEST_CASE ("Portsari opens for the key alone, and says when there is none", "[portsari]")
{
    const auto pad = tone (1.0, 300.0, steady (-12.0f)), key = tone (1.0, 60.0, steady (-10.0f));
    {
        Door r ({ { "scsource", 1.0f }, { "threshold", -30.0f }, { "range", 80.0f } }, rate, true);
        CHECK (peakDb (r.run (pad), 0.5, 1.0) < -150.0f);
        CHECK (peakDb (r.run (pad, &key), 0.5, 1.0) == Approx (-12.0f).margin (0.1));
        for (int k = 0; k < 5; ++k)
            r.run (pad);
        CHECK (r.fx().isWarning());
        CHECK (r.fx().getStatusText().startsWith ("No key"));
    }
    Door none ({ { "scsource", 1.0f }, { "threshold", -30.0f }, { "range", 80.0f } }); // the host offers no such input
    CHECK (peakDb (none.run (pad), 0.5, 1.0) == Approx (-12.0f).margin (0.1));
}

TEST_CASE ("Portsari Lookahead saves the start of a hit", "[portsari]")
{
    // A hit that starts at full level, with 5 ms of Attack.
    const auto in = tone (1.0, 2000.0, [] (double t) { return t < 0.5 ? -200.0f : -10.0f; });
    float lost[2];
    for (int k = 0; k < 2; ++k)
    {
        Door r ({ { "threshold", -30.0f }, { "range", 60.0f }, { "attack", 1.0f }, { "lookahead", k == 0 ? 0.0f : 8.0f } });
        const double late = k == 0 ? 0.0 : 0.008;
        lost[k] = -10.0f - peakDb (r.run (in), 0.5 + late, 0.5005 + late);
        CHECK (r.p.getLatencySamples() == juce::roundToInt (late * rate));
    }
    CHECK (lost[0] > 6.0f);
    CHECK (lost[1] < 0.2f);
}

TEST_CASE ("Portsari Soft Tail takes the highs first", "[portsari]")
{
    auto in = tone (1.0, 100.0, hits (-20.0f, -45.0f, 0.1));
    mix (in, tone (1.0, 6000.0, hits (-20.0f, -45.0f, 0.1)));
    auto highs = [] (const Buffer& b, double from, double to)
    {
        dsp::CutFilter f;
        f.setup (true, rate, 2000.0f, 8);
        Buffer h (2, b.getNumSamples());
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                h.setSample (ch, i, f.process (b.getSample (ch, i), ch));
        return peakDb (h, from, to);
    };
    Door plain ({ { "threshold", -30.0f }, { "release", 600.0f } }), soft ({ { "threshold", -30.0f }, { "release", 600.0f }, { "tail", 100.0f } });
    const auto a = plain.run (in), b = soft.run (in);
    CHECK (highs (b, 0.05, 0.1) == Approx (highs (a, 0.05, 0.1)).margin (0.05)); // the hit itself is the same
    CHECK (highs (b, 0.38, 0.42) < highs (a, 0.38, 0.42) - 10.0f);
    CHECK (peakDb (b, 0.38, 0.42) > peakDb (a, 0.38, 0.42) - 6.0f);
}

TEST_CASE ("Portsari doesn't chatter on a sound that hovers around the threshold", "[portsari]")
{
    // A low note that beats by 3 dB around it.
    const auto in = tone (4.0, 60.0, [] (double t) { return -30.0 + 1.5 * std::sin (juce::MathConstants<double>::twoPi * 5.0 * t); });
    Door r ({ { "threshold", -30.0f }, { "hold", 0.0f }, { "release", 5.0f } });
    r.run (in);
    std::array<GainMoment, 300> m;
    r.fx().readGainHistory (m.data(), (int) m.size());
    int moves = 0;
    for (size_t k = 1; k < m.size(); ++k)
        moves += (m[k].reductionDb > 6.0f) != (m[k - 1].reductionDb > 6.0f) ? 1 : 0;
    CHECK (moves == 0);
}

TEST_CASE ("Portsari Find Threshold puts the line between the hits and the bleed", "[portsari]")
{
    // Snares of different strength, a hi-hat 14 dB below the softest of them, and hiss.
    for (float gain : { 0.0f, -18.0f })
    {
        INFO ("everything " << gain << " dB louder");
        auto in = tone (8.0, 220.0, [gain] (double t)
        {
            const double within = std::fmod (t, 0.5);
            return gain - 6.0 - 4.0 * (((int) (t / 0.5)) % 2) - 120.0 * within;
        });
        mix (in, tone (8.0, 7000.0, [gain] (double t) { return gain - 24.0 - 200.0 * std::fmod (t, 0.125); }));
        mix (in, noise (rate, 8.0, 0.0007f, 5));
        Door r ({ { "threshold", -60.0f }, { "find", 1.0f } });
        r.p.serviceEffects();
        r.run (in);
        r.run (in);
        CHECK (r.get ("portsari.find") == 0.0f);
        CHECK (r.get ("portsari.threshold") > gain - 23.0f);
        CHECK (r.get ("portsari.threshold") < gain - 10.0f);
    }
}

TEST_CASE ("Portsari Find Threshold lets a voice in and keeps the hiss out", "[portsari]")
{
    // Words at -14 dB or so with a slow end, and hiss at -50.
    auto in = tone (12.0, 300.0, [] (double t)
    {
        const double within = std::fmod (t, 1.3);
        return within < 0.8 ? -14.0 - 5.0 * (((int) (t / 1.3)) % 3) - 12.0 * within : -120.0;
    });
    mix (in, noise (rate, 12.0, 0.003f, 6));
    Door r ({ { "threshold", -10.0f }, { "find", 1.0f } });
    r.p.serviceEffects();
    r.run (in);
    CHECK (r.get ("portsari.find") == 0.0f);
    CHECK (r.get ("portsari.threshold") > -46.0f);
    CHECK (r.get ("portsari.threshold") < -27.0f);
}

TEST_CASE ("Portsari Find Threshold waits for something to play", "[portsari]")
{
    Door r ({ { "threshold", -33.0f }, { "find", 1.0f } });
    r.run (silence (48000 * 12));
    CHECK (r.get ("portsari.find") == 1.0f);
    CHECK (r.get ("portsari.threshold") == Approx (-33.0f).margin (0.01));
}

TEST_CASE ("Portsari says when a track is too quiet to get in at all", "[portsari]")
{
    Door door ({ { "threshold", -20.0f }, { "find", 0.0f } });
    const auto nobody = [&] { return door.fx().getStatusText().startsWith ("Nobody gets in") && door.fx().isWarning(); };
    auto quiet = tone (3.0, 300.0, hits (-28.0f, -60.0f, 0.2));
    door.run (quiet);
    CHECK_FALSE (nobody()); // it may still come
    quiet = tone (12.0, 300.0, hits (-28.0f, -60.0f, 0.2));
    door.run (quiet);
    CHECK (nobody());
    auto loud = tone (1.0, 300.0, hits (-10.0f, -60.0f, 0.2));
    door.run (loud);
    CHECK_FALSE (nobody());
    quiet = tone (12.0, 300.0, hits (-28.0f, -60.0f, 0.2)); // a long pause with some bleed is no reason to complain
    door.run (quiet);
    CHECK_FALSE (nobody());
}
