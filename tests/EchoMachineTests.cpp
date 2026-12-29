// Kaikuu's Three-Head Tape and Drum Echo (DECISIONS.md D151).
#include "TestRig.h"
#include <set>
#include "dsp/EchoMachine.h"
#include "effects/Diilei.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    /** Echoes only, bright and clean, a second to the last head. */
    std::unique_ptr<Rig> machine (bool drum, float feedback = 0.0f, double rate = 48000.0)
    {
        auto r = std::make_unique<Rig> (EffectId::diilei, rate);
        for (auto& [n, v] : std::vector<std::pair<const char*, float>> { { "sync", 0.0f }, { "time", 1000.0f }, { "feedback", feedback }, { "level", 100.0f },
                                                                         { "mode", drum ? 4.0f : 3.0f }, { "drive", 0.0f }, { "tone", 20000.0f }, { "lowcut", 20.0f },
                                                                         { "killdry", 1.0f }, { "motor", 20.0f } })
            r->set (juce::String ("diilei.") + n, v);
        r->run (silence ((int) (2.5 * rate)));
        return r;
    }

    juce::AudioBuffer<float> click (double rate, double seconds)
    {
        auto b = silence ((int) (rate * seconds));
        b.setSample (0, 0, 0.5f);
        b.setSample (1, 0, 0.5f);
        return b;
    }
    juce::AudioBuffer<float> sine (double rate, double seconds, double hz, float amp = 0.2f)
    {
        auto b = silence ((int) (rate * seconds));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * std::fmod (hz * i / rate, 1.0)));
        return b;
    }

    float peakIn (const juce::AudioBuffer<float>& b, double rate, double from, double to)
    {
        const int a = (int) (from * rate), e = std::min (b.getNumSamples(), (int) (to * rate));
        return b.getMagnitude (0, a, e - a);
    }
    double levelDb (const juce::AudioBuffer<float>& b, double rate, double from, double to)
    {
        const int a = (int) (from * rate), e = std::min (b.getNumSamples(), (int) (to * rate));
        return 20.0 * std::log10 ((double) b.getRMSLevel (0, a, e - a) + 1.0e-12);
    }

    /** The pitch of a tone, from where it crosses zero. */
    double pitchAt (const juce::AudioBuffer<float>& b, double rate, double from, double to)
    {
        double first = -1.0, last = -1.0;
        int waves = 0;
        for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
        {
            const float x = b.getSample (0, i - 1), y = b.getSample (0, i);
            if (x < 0.0f && y >= 0.0f)
            {
                const double at = i - 1 + x / (x - y);
                if (first < 0.0)
                    first = at;
                else
                    ++waves;
                last = at;
            }
        }
        return waves > 0 ? waves * rate / (last - first) : 0.0;
    }
    double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
}

TEST_CASE ("Kaikuu's machines play at the place of every head", "[diilei][machine]")
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (bool drum : { false, true })
            for (int choice : { 0, 1, 2, 3, 4, 8, 11 })
            {
                auto r = machine (drum, 0.0f, rate);
                r->set ("diilei.heads", (float) choice);
                r->run (silence ((int) (0.5 * rate)));
                const auto out = r->run (click (rate, 1.3));
                const int playing = dsp::EchoMachine::headsFor (choice, drum);
                const auto& at = drum ? dsp::EchoMachine::drumHeads : dsp::EchoMachine::tapeHeads;
                for (size_t k = 0; k < (drum ? 4u : 3u); ++k)
                {
                    INFO ("rate " << rate << ", drum " << drum << ", choice " << choice << ", head " << k + 1);
                    const float there = peakIn (out, rate, at[k] - 0.0003, at[k] + 0.0008), around = peakIn (out, rate, at[k] - 0.02, at[k] - 0.0005);
                    if ((playing >> k & 1) != 0)
                    {
                        CHECK (there > 0.02f);
                        CHECK (around < 0.01f * there);
                    }
                    else
                        CHECK (there < 0.001f);
                }
            }
}

TEST_CASE ("The tape has no fourth head, and one head always plays", "[diilei][machine]")
{
    Rig r (EffectId::diilei);
    auto* heads = dynamic_cast<juce::AudioParameterChoice*> (r.p.getState().getParameter ("diilei.heads"));
    REQUIRE (heads != nullptr);
    REQUIRE (heads->choices.size() == (int) dsp::EchoMachine::headChoices.size());
    std::set<int> all;
    for (int k = 0; k < heads->choices.size(); ++k)
    {
        int said = 0;
        for (int h = 0; h < 4; ++h)
            if (k == 0 || heads->choices[k].containsChar ((juce::juce_wchar) ('1' + h)))
                said |= 1 << h;
        CHECK (dsp::EchoMachine::headsFor (k, true) == said);
        const int tape = dsp::EchoMachine::headsFor (k, false);
        CHECK (tape > 0);
        CHECK (tape < 8);
        CHECK (((said & 7) == 0 || tape == (said & 7)));
        all.insert (said);
    }
    CHECK (all.size() == 15);
}

TEST_CASE ("Old automation of Kaikuu's Mode stays where it was", "[diilei][machine]")
{
    Rig r (EffectId::diilei);
    auto* mode = r.p.getState().getParameter ("diilei.mode");
    for (const auto& [position, choice] : { std::pair { 0.0f, 0 }, std::pair { 0.5f, 1 }, std::pair { 1.0f, 2 } })
    {
        CHECK (juce::roundToInt (mode->convertFrom0to1 (position)) == choice);
        CHECK (mode->convertTo0to1 ((float) choice) == Approx (position));
    }
}

TEST_CASE ("A machine keeps the pitch until its motor changes speed, and then bends it", "[diilei][machine][pitch]")
{
    for (bool drum : { false, true })
    {
        auto r = machine (drum);
        r->set ("diilei.heads", 3.0f); // one head, so that the pitch is one
        r->set ("diilei.time", 600.0f);
        r->set ("diilei.motor", 600.0f);
        r->run (sine (48000.0, 2.0, 440.0));
        const auto still = r->run (sine (48000.0, 1.0, 440.0));
        CHECK (std::abs (cents (pitchAt (still, 48000.0, 0.1, 0.9), 440.0)) < 1.0);

        r->set ("diilei.time", 300.0f); // the motor speeds up to twice its speed
        const auto up = r->run (sine (48000.0, 3.0, 440.0));
        double highest = 0.0;
        for (double t = 0.05; t < 1.0; t += 0.02)
            highest = std::max (highest, pitchAt (up, 48000.0, t, t + 0.02));
        INFO ("drum " << drum << ", up to " << highest);
        CHECK (highest > 440.0 * 1.4);
        CHECK (highest < 440.0 * 2.02);
        CHECK (std::abs (cents (pitchAt (up, 48000.0, 2.0, 2.9), 440.0)) < 1.0);

        // And there it has arrived at exactly the new time.
        r->run (silence (48000 * 2));
        const auto hit = r->run (click (48000.0, 0.5));
        const float there = peakIn (hit, 48000.0, (drum ? 0.225 : 0.3) - 0.0003, (drum ? 0.225 : 0.3) + 0.0008);
        CHECK (there > 0.05f);
        CHECK (peakIn (hit, 48000.0, 0.1, (drum ? 0.225 : 0.3) - 0.0005) < 0.01f * there);
    }
}

TEST_CASE ("Motor sets how long a new speed takes", "[diilei][machine]")
{
    auto settles = [] (float motor)
    {
        auto r = machine (false);
        r->set ("diilei.motor", motor);
        r->set ("diilei.time", 500.0f);
        for (int k = 0; k < 1000; ++k)
        {
            r->run (silence (480));
            if (r->p.getEffectHost().get ((int) EffectId::diilei).getStatusText().getIntValue() <= 510)
                return 10.0 * (k + 1);
        }
        return 1.0e6;
    };
    const double quick = settles (50.0f), middle = settles (800.0f), heavy = settles (4000.0f);
    INFO (quick << " " << middle << " " << heavy);
    CHECK (quick <= 560.0); // what was recorded at the old speed has to come round first
    CHECK (middle > 700.0);
    CHECK (heavy > 3000.0);
    CHECK (heavy < 7000.0);
}

TEST_CASE ("More heads are neither louder nor longer than Feedback says", "[diilei][machine]")
{
    const auto in = [] { auto b = noise (48000.0, 10.0, 0.2f, 3); b.clear (9600, b.getNumSamples() - 9600); return b; }();
    for (bool drum : { false, true })
    {
        double one = 0.0;
        for (int choice : { drum ? 4 : 3, 5, 0 })
        {
            auto r = machine (drum);
            r->set ("diilei.heads", (float) choice);
            r->run (silence (48000));
            const double all = levelDb (r->run (in), 48000.0, 0.0, 3.0);
            INFO ("drum " << drum << ", choice " << choice << ": " << all << " against " << one);
            if (one == 0.0)
                one = all;
            CHECK (all == Approx (one).margin (1.0));

            r->set ("diilei.feedback", 95.0f);
            r->set ("diilei.time", 300.0f);
            r->run (silence (48000 * 2));
            const auto out = r->run (in);
            CHECK (levelDb (out, 48000.0, 8.0, 10.0) < levelDb (out, 48000.0, 1.0, 3.0) - 3.0);
        }
    }
}

TEST_CASE ("The echoes of a machine last as long whichever heads play", "[diilei][machine]")
{
    const auto in = sine (48000.0, 0.2, 440.0);
    std::vector<double> lost;
    for (int choice : { 4, 1, 2, 0, 10 })
    {
        auto r = machine (true, 50.0f);
        r->set ("diilei.heads", (float) choice);
        r->set ("diilei.time", 400.0f);
        r->run (silence (48000));
        r->run (in);
        const auto out = r->run (silence (48000 * 4));
        lost.push_back (levelDb (out, 48000.0, 0.0, 0.8) - levelDb (out, 48000.0, 2.4, 3.2)); // six ways: 36 dB
        INFO ("choice " << choice << ": " << lost.back());
        CHECK (lost.back() == Approx (36.0).margin (5.0));
    }
}

TEST_CASE ("A machine sings by itself above 100 % and stays below full scale", "[diilei][machine]")
{
    auto in = noise (48000.0, 14.0, 1.0f, 17);
    for (int i = 0; i < in.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            in.setSample (ch, i, i < 6 * 48000 ? 0.5f * in.getSample (ch, i) * std::exp (-(float) (i % 12000) / 2000.0f) : 0.0f);
    for (float mode : { 3.0f, 4.0f })
        for (float drive : { 0.0f, 100.0f })
        {
            Rig r (EffectId::diilei);
            for (auto& [n, v] : std::vector<std::pair<const char*, float>> { { "mode", mode }, { "feedback", 110.0f }, { "level", 100.0f }, { "drive", drive }, { "sync", 0.0f }, { "time", 300.0f }, { "mod", 100.0f } })
                r.set (juce::String ("diilei.") + n, v);
            const auto out = r.run (in);
            INFO ("mode " << mode << ", drive " << drive << ": " << levelDb (out, 48000.0, 12.0, 14.0));
            CHECK (std::max (out.getMagnitude (0, 0, out.getNumSamples()), out.getMagnitude (1, 0, out.getNumSamples())) < 1.0f);
            CHECK (levelDb (out, 48000.0, 12.0, 14.0) > -25.0);
        }
}

TEST_CASE ("A drum runs more evenly than tape", "[diilei][machine][pitch]")
{
    auto sway = [] (bool drum)
    {
        auto r = machine (drum);
        r->set ("diilei.heads", 3.0f);
        r->set ("diilei.time", 400.0f);
        r->set ("diilei.mod", 100.0f);
        r->run (sine (48000.0, 2.0, 1000.0));
        const auto out = r->run (sine (48000.0, 4.0, 1000.0));
        double most = 0.0;
        for (double t = 0.05; t < 3.9; t += 0.02)
            most = std::max (most, std::abs (cents (pitchAt (out, 48000.0, t, t + 0.02), 1000.0)));
        return most;
    };
    const double tape = sway (false), drum = sway (true);
    INFO ("tape " << tape << " cents, drum " << drum);
    CHECK (tape > 8.0);
    CHECK (tape < 45.0);
    CHECK (drum < 0.6 * tape);
}

TEST_CASE ("Freeze holds what a machine plays", "[diilei][machine]")
{
    for (float mode : { 3.0f, 4.0f })
    {
        auto r = machine (mode > 3.5f, 40.0f);
        r->set ("diilei.time", 500.0f);
        r->run (sine (48000.0, 3.0, 440.0));
        r->set ("diilei.freeze", 1.0f);
        const auto out = r->run (silence (48000 * 20));
        INFO ("mode " << mode << ": " << levelDb (out, 48000.0, 1.0, 2.0) << " then " << levelDb (out, 48000.0, 18.0, 19.0));
        CHECK (levelDb (out, 48000.0, 18.0, 19.0) > levelDb (out, 48000.0, 1.0, 2.0) - 1.0);
    }
}

TEST_CASE ("Kaikuu's machines switch without clicks", "[diilei][machine][smoothing]")
{
    const auto low = sine (48000.0, 1.0, 100.0, 0.3f);
    for (const auto& [name, from, to] : { std::tuple { "mode", 0.0f, 3.0f }, std::tuple { "mode", 1.0f, 4.0f }, std::tuple { "mode", 3.0f, 4.0f }, std::tuple { "mode", 4.0f, 2.0f }, std::tuple { "heads", 0.0f, 1.0f },
                                          std::tuple { "heads", 5.0f, 3.0f }, std::tuple { "time", 400.0f, 250.0f }, std::tuple { "motor", 20.0f, 4000.0f }, std::tuple { "drive", 0.0f, 100.0f } })
    {
        auto r = machine (false, 40.0f);
        r->set ("diilei.time", 300.0f);
        r->set ("diilei.motor", 400.0f);
        r->set (juce::String ("diilei.") + name, from);
        for (int k = 0; k < 4; ++k)
            r->run (low);
        auto both = silence (96000); // the change is in the middle, or the measuring filter would click by itself
        const auto first = r->run (low);
        const double before = loudestClickDb (first, 4800);
        r->set (juce::String ("diilei.") + name, to);
        const auto second = r->run (low);
        for (int ch = 0; ch < 2; ++ch)
        {
            both.copyFrom (ch, 0, first, ch, 0, 48000);
            both.copyFrom (ch, 48000, second, ch, 0, 48000);
        }
        const double after = loudestClickDb (both, 4800);
        INFO (name << " from " << from << " to " << to << ": " << before << " then " << after);
        CHECK (after < std::max (before + 6.0, -60.0));
    }
}

TEST_CASE ("The motor goes on while Kaikuu rests, also when the tempo changes meanwhile", "[diilei][machine][rest]")
{
    for (float mode : { 3.0f, 4.0f })
    {
        Song song;
        Rig one (EffectId::diilei), other (EffectId::diilei);
        const auto both = [&] (const juce::AudioBuffer<float>& in) { return std::pair { one.run (in), other.run (in) }; };
        other.p.getStack().setRestingAllowed (false);
        for (auto* r : { &one, &other })
        {
            r->p.setPlayHead (&song);
            for (auto& [n, v] : std::vector<std::pair<const char*, float>> { { "mode", mode }, { "feedback", 30.0f }, { "mod", 80.0f }, { "motor", 4000.0f }, { "note", 6.0f } })
                r->set (juce::String ("diilei.") + n, v);
        }
        const auto music = sine (48000.0, 2.0, 330.0);
        both (music);
        both (silence (48000 * 25));
        REQUIRE (one.p.getStack().getNumResting() == 1);
        song.bpm = 90.0; // the motor needs seconds for it, and the music comes back before it is there
        both (silence (48000));
        const auto [rested, awake] = both (music);
        float worst = 0.0f;
        for (int i = 0; i < rested.getNumSamples(); ++i)
            worst = std::max (worst, std::abs (rested.getSample (0, i) - awake.getSample (0, i)));
        INFO ("mode " << mode << ": " << dsp::gainToDb (worst));
        CHECK (dsp::gainToDb (worst) < -110.0f);
        for (auto* r : { &one, &other })
            r->p.setPlayHead (nullptr);
    }
}
