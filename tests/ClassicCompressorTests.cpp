// PaineKompura's six models of studio classics (D118), measured against what is published about the originals.
#include "TestRig.h"
#include "dsp/ClassicCompressors.h"
#include "effects/GrownChoice.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using dsp::Classic;
using dsp::Four;

namespace
{
    constexpr double sr = 48000.0;
    constexpr Classic everyModel[] { Classic::tubeOpto, Classic::allButtons, Classic::tubeBus, Classic::diodeBridge, Classic::consoleBus, Classic::talkbackSmash };

    /** One model by itself, fed with levels instead of sounds. */
    struct Bench
    {
        Bench (Classic m, dsp::ClassicSettings s, double rate = sr) : model (m), settings (s), fs (rate)
        {
            c.prepare (fs);
            c.setSettings (model, settings);
        }
        /** Holds a level for a while and returns the reduction after it. */
        float hold (float db, double ms)
        {
            const int n = juce::roundToInt (ms * 0.001 * fs);
            dsp::Run in, out;
            in.fill (Four (dsp::dbToGain (db)));
            dsp::inRuns (n, [&] (int, int len) { c.process (in, out, len); now = out[(size_t) len - 1].first(); });
            return now;
        }
        /** How long until the reduction has got from where it is to `part` of the way to `end`. */
        double msUntil (float db, float end, float part)
        {
            const float from = now, goal = from + part * (end - from);
            dsp::Run in, out;
            in.fill (Four (dsp::dbToGain (db)));
            for (int i = 0; i < (int) (60.0 * fs); ++i)
            {
                c.process (in, out, 1);
                now = out[0].first();
                if (end > from ? now >= goal : now <= goal)
                    return 1000.0 * (i + 1) / fs;
            }
            return 1.0e9;
        }
        Classic model;
        dsp::ClassicSettings settings;
        double fs;
        dsp::ClassicCompressor c;
        float now = 0.0f;
    };

    dsp::ClassicSettings at (float threshold, float ratio = 4.0f)
    {
        dsp::ClassicSettings s;
        s.threshold = threshold;
        s.ratio = ratio;
        return s;
    }
    /** What one dB more at the input gives at the output, around a level. */
    float slopeAt (Classic m, dsp::ClassicSettings s, float db)
    {
        Bench low (m, s), high (m, s);
        const float a = low.hold (db - 0.5f, 3000.0), b = high.hold (db + 0.5f, 3000.0);
        return 1.0f - (b - a);
    }

    juce::AudioBuffer<float> tone (double hz, double seconds, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }
    /** The level of one harmonic against the first, in dB, over the last half second. */
    double harmonicDb (const juce::AudioBuffer<float>& b, double hz, int number)
    {
        auto level = [&] (double f)
        {
            double re = 0.0, im = 0.0;
            for (int i = b.getNumSamples() - (int) (sr / 2); i < b.getNumSamples(); ++i)
            {
                const double w = juce::MathConstants<double>::twoPi * f * i / sr;
                re += b.getSample (0, i) * std::cos (w);
                im += b.getSample (0, i) * std::sin (w);
            }
            return std::sqrt (re * re + im * im);
        };
        return 20.0 * std::log10 (level (hz * number) / level (hz) + 1.0e-12);
    }
    float character (Classic m) { return 5.0f + (float) m; }
} // namespace

TEST_CASE ("The tube opto model lets go in two stages and remembers", "[classic][presoori]")
{
    Bench b (Classic::tubeOpto, at (-30.0f));
    const float full = Bench (Classic::tubeOpto, at (-30.0f)).hold (-10.0f, 3000.0);
    CHECK (full > 8.0f);
    const double attack = b.msUntil (-10.0f, full, 0.63f);
    CHECK (attack > 7.0);
    CHECK (attack < 13.0); // 10 ms on average

    // Half of it is back in about 60 ms, and the rest takes from one second to fifteen.
    auto letGo = [&] (double seconds)
    {
        Bench x (Classic::tubeOpto, at (-30.0f));
        x.hold (-10.0f, 1000.0 * seconds);
        const double half = x.msUntil (-100.0f, 0.0f, 0.5f), rest = x.msUntil (-100.0f, 0.0f, 0.9f);
        return std::pair { half, half + rest };
    };
    const auto [halfShort, restShort] = letGo (1.0);
    const auto [halfLong, restLong] = letGo (20.0);
    INFO (halfShort << " " << restShort << " " << halfLong << " " << restLong);
    CHECK (halfShort > 40.0);
    CHECK (halfShort < 85.0);
    CHECK (halfLong > 40.0);
    CHECK (halfLong < 85.0);
    CHECK (restShort > 600.0);
    CHECK (restShort < 2500.0);
    CHECK (restLong > 6000.0);
    CHECK (restLong < 17000.0);
    CHECK (letGo (0.02).second < 0.4 * restShort); // a single hit hardly gets into the slow part

    CHECK (slopeAt (Classic::tubeOpto, at (-30.0f, 4.0f), -10.0f) == Catch::Approx (0.25f).margin (0.02f));
    CHECK (slopeAt (Classic::tubeOpto, at (-30.0f, 20.0f), -10.0f) < 0.1f); // Limit
}

TEST_CASE ("The all-buttons model lets the hit through, then bites too far", "[classic][presoori]")
{
    auto s = at (-30.0f);
    s.attackMs = 0.05f;
    s.releaseMs = 50.0f;
    Bench b (Classic::allButtons, s);
    CHECK (b.hold (-10.0f, 0.2) < 6.0f); // later than its attack time
    float deepest = 0.0f;
    for (int k = 0; k < 40; ++k)
        deepest = std::max (deepest, b.hold (-10.0f, 0.5));
    const float settled = b.hold (-10.0f, 1000.0);
    INFO ("deepest " << deepest << ", settled " << settled);
    CHECK (settled == Catch::Approx (18.75f).margin (0.5f)); // 16:1, between 12:1 and 20:1
    CHECK (deepest > settled + 2.0f);
    CHECK (deepest < settled + 8.0f);

    // After a dense passage it lets go more slowly than after a hit.
    Bench hit (Classic::allButtons, s), dense (Classic::allButtons, s);
    hit.hold (-10.0f, 10.0);
    dense.hold (-10.0f, 2000.0);
    CHECK (dense.msUntil (-100.0f, 0.0f, 0.8f) > 1.5 * hit.msUntil (-100.0f, 0.0f, 0.8f));
}

TEST_CASE ("The tube bus model bends from 1:1 to 20:1 and has six time settings", "[classic][presoori]")
{
    CHECK (slopeAt (Classic::tubeBus, at (-30.0f), -26.0f) > 0.75f);
    CHECK (slopeAt (Classic::tubeBus, at (-30.0f), -20.0f) == Catch::Approx (0.5f).margin (0.1f));
    CHECK (slopeAt (Classic::tubeBus, at (-30.0f), -5.0f) < 0.06f);

    const double release[] { 300.0, 800.0, 2000.0, 5000.0 };
    for (int t = 0; t < 4; ++t)
    {
        auto s = at (-30.0f);
        s.tubeTime = t;
        Bench b (Classic::tubeBus, s);
        b.hold (0.0f, 1000.0);
        INFO ("setting " << t + 1);
        CHECK (b.msUntil (-100.0f, 0.0f, 0.632f) == Catch::Approx (release[t]).epsilon (0.12));
    }
    // 5 and 6: quick after one peak, slow after a passage.
    for (int t : { 4, 5 })
    {
        auto s = at (-30.0f);
        s.tubeTime = t;
        Bench peak (Classic::tubeBus, s), passage (Classic::tubeBus, s);
        peak.hold (0.0f, 10.0);
        passage.hold (0.0f, 20000.0);
        const double quick = peak.msUntil (-100.0f, 0.0f, 0.632f), slow = passage.msUntil (-100.0f, 0.0f, 0.632f);
        INFO ("setting " << t + 1 << ": " << quick << " " << slow);
        CHECK (quick < (t == 4 ? 4000.0 : 500.0));
        CHECK (slow > 6000.0);
        CHECK (slow < 26000.0);
    }
}

TEST_CASE ("The diode bridge and console bus models keep to the positions of the originals", "[classic][presoori]")
{
    using namespace dsp::classics;
    for (auto [asked, given] : { std::pair { 1.0f, 1.5f }, std::pair { 2.4f, 2.0f }, std::pair { 5.5f, 6.0f }, std::pair { 20.0f, 6.0f } })
        CHECK (ratio (Classic::diodeBridge, asked) == given);
    for (auto [asked, given] : { std::pair { 1.0f, 2.0f }, std::pair { 4.0f, 4.0f }, std::pair { 20.0f, 10.0f } })
        CHECK (ratio (Classic::consoleBus, asked) == given);
    for (auto [asked, given] : { std::pair { 0.05f, 0.1f }, std::pair { 12.0f, 10.0f }, std::pair { 200.0f, 30.0f } })
        CHECK (attackMs (Classic::consoleBus, asked) == given);
    CHECK (releaseMs (Classic::consoleBus, 120.0f) == 100.0f);
    CHECK (releaseMs (Classic::diodeBridge, 2000.0f) == 1500.0f);

    for (float r : { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f })
        CHECK (slopeAt (Classic::diodeBridge, at (-30.0f, r), -15.0f) == Catch::Approx (1.0f / r).margin (0.02f)); // 10 dB above it is all there
    for (float r : { 2.0f, 4.0f, 10.0f })
        CHECK (slopeAt (Classic::consoleBus, at (-30.0f, r), -15.0f) == Catch::Approx (1.0f / r).margin (0.02f));

    // Auto: a hit is over quickly, a passage isn't.
    for (auto m : { Classic::diodeBridge, Classic::consoleBus })
    {
        auto s = at (-30.0f);
        s.autoRelease = true;
        s.attackMs = 0.1f;
        Bench hit (m, s), passage (m, s);
        hit.hold (0.0f, 10.0);
        passage.hold (0.0f, 5000.0);
        const double quick = hit.msUntil (-100.0f, 0.0f, 0.632f), slow = passage.msUntil (-100.0f, 0.0f, 0.632f);
        INFO ("model " << (int) m << ": " << quick << " " << slow);
        CHECK (quick < 120.0);
        CHECK (slow > 300.0);
        CHECK (slow > 5.0 * quick);
    }
}

TEST_CASE ("The talkback model flattens everything", "[classic][presoori]")
{
    Bench quiet (Classic::talkbackSmash, at (-50.0f)), loud (Classic::talkbackSmash, at (-50.0f));
    const float a = -40.0f - quiet.hold (-40.0f, 500.0), b = -loud.hold (0.0f, 500.0);
    CHECK (b - a < 1.0f); // 40 dB in, less than 1 dB out
}

TEST_CASE ("The classic models work alike at every sample rate", "[classic][presoori]")
{
    for (auto m : everyModel)
        for (double fs : { 44100.0, 96000.0, 192000.0 })
        {
            auto s = at (-30.0f);
            s.autoRelease = true;
            s.tubeTime = 5;
            s.attackMs = 1.0f;
            Bench here (m, s), there (m, s, fs);
            for (auto [db, ms] : { std::pair { -8.0f, 2.0 }, std::pair { -8.0f, 300.0 }, std::pair { -100.0f, 40.0 }, std::pair { -15.0f, 2000.0 }, std::pair { -100.0f, 500.0 } })
            {
                INFO ("model " << (int) m << " at " << fs << ", " << db << " dB for " << ms);
                CHECK (std::abs (here.hold (db, ms) - there.hold (db, ms)) < 0.3f);
            }
        }
}

TEST_CASE ("Every classic model has the color of its circuit", "[classic][presoori]")
{
    auto play = [] (Classic m, float level, float threshold, double hz)
    {
        Rig r (EffectId::presoori);
        r.set ("presoori.character", character (m));
        r.set ("presoori.threshold", threshold);
        r.set ("presoori.automakeup", 0.0f);
        r.set ("presoori.tubetime", 3.0f);
        r.set ("presoori.release", 1000.0f);
        return r.run (tone (hz, 2.0, level));
    };
    const auto opto = play (Classic::tubeOpto, 0.5f, -10.0f, 1000.0);
    CHECK (harmonicDb (opto, 1000.0, 2) > harmonicDb (opto, 1000.0, 3)); // a tube on one side only
    CHECK (harmonicDb (opto, 1000.0, 2) < -30.0);
    const auto bridge = play (Classic::diodeBridge, 0.5f, -20.0f, 1000.0);
    CHECK (harmonicDb (bridge, 1000.0, 3) > harmonicDb (bridge, 1000.0, 2)); // a bridge is even on both sides
    const auto console = play (Classic::consoleBus, 0.5f, -10.0f, 1000.0);
    CHECK (harmonicDb (console, 1000.0, 2) < -50.0);
    CHECK (harmonicDb (console, 1000.0, 3) < -50.0);
    // All buttons: the harder it works, the dirtier it gets.
    const auto light = play (Classic::allButtons, 0.12f, -20.0f, 1000.0), hard = play (Classic::allButtons, 0.9f, -20.0f, 1000.0);
    INFO ("third harmonic " << harmonicDb (light, 1000.0, 3) << " and " << harmonicDb (hard, 1000.0, 3));
    CHECK (harmonicDb (hard, 1000.0, 3) > harmonicDb (light, 1000.0, 3) + 6.0);
    // Iron: lows get thick before anything else does.
    const auto low = play (Classic::tubeBus, 0.5f, 0.0f, 50.0), high = play (Classic::tubeBus, 0.5f, 0.0f, 1000.0);
    CHECK (harmonicDb (low, 50.0, 3) > harmonicDb (high, 1000.0, 3) + 3.0);
}

TEST_CASE ("Changing the Character or Mid/Side while it plays makes no click", "[classic][presoori]")
{
    const auto in = tone (110.0, 0.5, 0.5f);
    Rig r (EffectId::presoori);
    r.set ("presoori.threshold", -30.0f);
    double before = loudestClickDb (r.run (in), 4800);
    for (int to : { 5, 0, 6, 2, 7, 8, 9, 10, 1, 10, 5 })
    {
        r.set ("presoori.character", (float) to);
        const auto change = r.run (in);
        const double after = loudestClickDb (r.run (in), 4800); // the overtones that the sound itself has by then
        INFO ("to " << to << ", which has " << after << " by itself, after " << before);
        CHECK (loudestClickDb (change, 100) < std::max ({ -55.0, before + 3.0, after + 3.0 }));
        CHECK (change.getMagnitude (0, change.getNumSamples()) < 1.0f);
        before = after;
    }
    for (float on : { 1.0f, 0.0f, 1.0f })
    {
        r.set ("presoori.midside", on);
        CHECK (loudestClickDb (r.run (in), 100) < -55.0);
    }
}

TEST_CASE ("Mid/Side turns down a loud middle and leaves the sides alone", "[classic][presoori]")
{
    for (float type : { 0.0f, character (Classic::tubeBus) })
    {
        // A loud tone in the middle, a quiet one at the sides.
        juce::AudioBuffer<float> in (2, (int) sr);
        for (int i = 0; i < in.getNumSamples(); ++i)
        {
            const float mid = 0.7f * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / sr), side = 0.02f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000.0 * i / sr);
            in.setSample (0, i, mid + side);
            in.setSample (1, i, mid - side);
        }
        auto sideLevel = [&] (float on)
        {
            Rig r (EffectId::presoori);
            r.set ("presoori.character", type);
            r.set ("presoori.threshold", -30.0f);
            r.set ("presoori.automakeup", 0.0f);
            r.set ("presoori.midside", on);
            const auto out = r.run (in);
            double s = 0.0, m = 0.0;
            for (int i = out.getNumSamples() / 2; i < out.getNumSamples(); ++i)
            {
                s += std::pow (0.5 * (out.getSample (0, i) - out.getSample (1, i)), 2.0);
                m += std::pow (0.5 * (out.getSample (0, i) + out.getSample (1, i)), 2.0);
            }
            const double half = out.getNumSamples() / 2.0;
            return std::pair { 10.0 * std::log10 (m / half) - 20.0 * std::log10 (0.7 / std::sqrt (2.0)), 10.0 * std::log10 (s / half) - 20.0 * std::log10 (0.02 / std::sqrt (2.0)) };
        };
        const auto together = sideLevel (0.0f), apart = sideLevel (1.0f);
        INFO ("type " << type << ": together " << together.first << ", " << together.second << "; apart " << apart.first << ", " << apart.second);
        CHECK (together.second < -5.0);
        CHECK (apart.first < -5.0);
        CHECK (std::abs (apart.second) < 0.5);
    }
}

TEST_CASE ("PaineKompura says which controls a model has and where a knob really stands", "[classic][presoori]")
{
    Rig r (EffectId::presoori);
    auto& fx = r.p.getEffectHost().get ((int) EffectId::presoori);
    auto number = [&] (const char* name)
    {
        for (int i = 0; i < fx.getNumControls(); ++i)
            if (fx.getControlId (i) == juce::String ("presoori.") + name)
                return i;
        FAIL (name);
        return -1;
    };
    for (int old = 0; old < 5; ++old)
    {
        r.set ("presoori.character", (float) old);
        for (int i = 0; i < fx.getNumControls(); ++i)
            CHECK (fx.usesControl (i) == (i != number ("tubetime")));
    }
    r.set ("presoori.character", character (Classic::consoleBus));
    r.set ("presoori.attack", 12.0f);
    float v = 0.0f;
    CHECK (fx.getWorkingValue (number ("attack"), v));
    CHECK (v == 10.0f);
    CHECK_FALSE (fx.usesControl (number ("knee")));
    CHECK (fx.usesControl (number ("release")));
    r.set ("presoori.autorelease", 1.0f);
    CHECK_FALSE (fx.usesControl (number ("release")));
    r.set ("presoori.character", character (Classic::talkbackSmash));
    for (const char* gone : { "ratio", "attack", "release", "knee", "rms", "autorelease", "tubetime" })
        CHECK_FALSE (fx.usesControl (number (gone)));
    for (const char* here : { "threshold", "makeup", "character", "punch", "saturation", "schp" })
        CHECK (fx.usesControl (number (here)));
    r.set ("presoori.character", character (Classic::tubeBus));
    CHECK (fx.usesControl (number ("tubetime")));
}

TEST_CASE ("Automation of Character from before the classics stays where it was", "[classic][presoori]")
{
    Rig r (EffectId::presoori);
    auto* character = r.p.getState().getParameter ("presoori.character");
    for (int k = 0; k < 5; ++k)
    {
        CHECK (character->convertFrom0to1 ((float) k / 4.0f) == (float) k);
        CHECK (character->convertTo0to1 ((float) k) == Catch::Approx ((float) k / 4.0f));
    }
    std::set<int> places; // each on a step of its own, for hosts that count steps
    for (int k = 0; k < 11; ++k)
    {
        const float at = character->convertTo0to1 ((float) k), step = at * (float) (character->getNumSteps() - 1);
        CHECK (character->convertFrom0to1 (at) == (float) k);
        CHECK (std::abs (step - std::round (step)) < 1.0e-3f);
        places.insert (juce::roundToInt (step));
    }
    CHECK (places.size() == 11);

    // The lists that had grown before keep their positions as well.
    auto* style = r.p.getState().getParameter ("flainsari.style");
    CHECK (style->convertTo0to1 (4.0f) == Catch::Approx (2.5f / 3.0f));
    CHECK (style->convertTo0to1 (5.0f) == Catch::Approx (1.5f / 3.0f));
    CHECK (style->getNumSteps() == 7);
    auto* detection = r.p.getState().getParameter ("diiassari.detection");
    CHECK (detection->convertTo0to1 (2.0f) == Catch::Approx (0.5f));
    CHECK (detection->getNumSteps() == 3);
}
