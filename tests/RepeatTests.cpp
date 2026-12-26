// Peikko's Repeat (v1.2.0): the last beat or bar once more, in time, whatever the song does.
#include "TestRig.h"
#include "effects/Peikko.h"
#include <catch2/catch_approx.hpp>
#include <random>

using namespace afax;
using namespace afax::test;
using Catch::Approx;
using Repeat = dsp::BarRepeat;

namespace
{
    using Buffer = juce::AudioBuffer<float>;

    /** Plays through the engine and keeps, for every sample, the place in the input that came out: the input counts its own
        samples. A fade in between gives something else, so only whole numbers count. */
    struct Player
    {
        double sr = 48000.0, bpm = 120.0;
        Repeat engine;
        Repeat::Settings s;
        std::vector<int> heard; // which sample of the input
        std::vector<double> beats; // where the song was
        int in = 1;

        explicit Player (double rate = 48000.0, double tempo = 120.0) : sr (rate), bpm (tempo) { engine.prepare (sr); }

        void play (double lasts, int block = 256)
        {
            for (int left = juce::roundToInt (lasts * 60.0 * sr / bpm); left > 0;)
            {
                const int n = std::min (left, block);
                std::vector<float> l ((size_t) n), r ((size_t) n);
                for (int i = 0; i < n; ++i)
                {
                    beats.push_back (s.beats + i * bpm / (60.0 * sr));
                    l[(size_t) i] = r[(size_t) i] = (float) in++;
                }
                s.bpm = bpm;
                engine.process (l.data(), r.data(), n, s);
                for (float v : l)
                    heard.push_back (juce::roundToInt (v));
                s.beats += n * bpm / (60.0 * sr);
                left -= n;
            }
        }

        /** How many beats ago the sound at a place in the output came in: 0 is the sound itself. */
        double ago (size_t at) const { return ((double) (at + 1) - heard[at]) * bpm / (60.0 * sr); }
        size_t sampleAt (double beat) const { return (size_t) (std::lower_bound (beats.begin(), beats.end(), beat) - beats.begin()); }
        double agoAtBeat (double beat) const { return ago (sampleAt (beat)); }
    };
} // namespace

TEST_CASE ("Every 2nd bar plays the bar before it, from its first sample to its last", "[dsp][peikko][repeat]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (double bpm : { 61.0, 97.3, 128.0, 174.0 })
            for (int block : { 1, 100, 1024 })
            {
                INFO (sr << " Hz, " << bpm << " BPM, blocks of " << block);
                Player p (sr, bpm);
                p.s.length = Repeat::bar;
                p.s.when = Repeat::everyOther;
                p.play (16.0, block);
                for (int bar = 0; bar < 4; ++bar)
                    for (double at : { 0.0, 0.5, 1.0, 2.3, 3.0, 3.9 })
                        CHECK (p.agoAtBeat (4.0 * bar + at) == Approx (bar % 2 == 1 ? 4.0 : 0.0).margin (0.0002));
            }
}

TEST_CASE ("What comes out does not depend on the host's block size", "[dsp][peikko][repeat]")
{
    auto play = [] (int block)
    {
        Player p (44100.0, 133.0);
        p.s.length = Repeat::beat;
        p.s.when = Repeat::lastHalf;
        p.play (9.0, block);
        p.s.when = Repeat::untilOff;
        p.play (9.0, block);
        return p.heard;
    };
    const auto a = play (882);
    CHECK (a == play (441));
    CHECK (a == play (126));
}

TEST_CASE ("Every length and every When repeats what it says", "[dsp][peikko][repeat]")
{
    struct Case { int length, when; double first, last, ago; }; // repeats between these beats of eight bars, and what comes instead
    for (auto c : { Case { Repeat::beat, Repeat::lastBeat, 3.0, 4.0, 1.0 }, Case { Repeat::halfBar, Repeat::lastHalf, 2.0, 4.0, 2.0 }, Case { Repeat::bar, Repeat::lastOfFour, 12.0, 16.0, 4.0 },
                    Case { Repeat::twoBars, Repeat::lastTwoOfFour, 8.0, 16.0, 8.0 }, Case { Repeat::bar, Repeat::lastOfEight, 28.0, 32.0, 4.0 }, Case { Repeat::twoBars, Repeat::lastOfFour, 12.0, 16.0, 8.0 } })
    {
        INFO (Repeat::lengthNames()[c.length] << ", " << Repeat::whenNames()[c.when]);
        Player p;
        p.s.length = c.length;
        p.s.when = c.when;
        p.play (32.0);
        for (double b : { c.first - 0.5, c.last + 0.25 })
            if (b < 32.0)
                CHECK (p.agoAtBeat (b) == Approx (0.0).margin (0.001));
        for (double b = c.first; b < c.last; b += 0.25)
            CHECK (p.agoAtBeat (b) == Approx (c.ago).margin (0.001));
    }
    // A beat goes round four times in the last bar of four.
    Player p;
    p.s.length = Repeat::beat;
    p.s.when = Repeat::lastOfFour;
    p.play (16.0);
    for (int k = 0; k < 4; ++k)
        CHECK (p.agoAtBeat (12.5 + k) == Approx (1.0 + k).margin (0.001));
}

TEST_CASE ("Repeat counts in the song's time signature", "[dsp][peikko][repeat]")
{
    struct Case { int numerator, denominator; double bar, half, beat; };
    for (auto c : { Case { 4, 4, 4.0, 2.0, 1.0 }, Case { 3, 4, 3.0, 2.0, 1.0 }, Case { 6, 8, 3.0, 1.5, 1.5 }, Case { 7, 8, 3.5, 2.0, 0.5 }, Case { 5, 4, 5.0, 3.0, 1.0 }, Case { 12, 8, 6.0, 3.0, 1.5 } })
    {
        INFO (c.numerator << "/" << c.denominator);
        Player p;
        p.s.meter = dsp::Meter::from (c.numerator, c.denominator, 0.0, true);
        CHECK (p.s.meter.bar == Approx (c.bar));
        CHECK (p.s.meter.halfBar() == Approx (c.half));
        CHECK (p.s.meter.beat == Approx (c.beat));
        p.s.length = Repeat::bar;
        p.s.when = Repeat::lastOfFour;
        p.play (4.0 * c.bar + 1.0);
        CHECK (p.agoAtBeat (3.0 * c.bar - 0.1) == Approx (0.0).margin (0.001));
        CHECK (p.agoAtBeat (3.0 * c.bar) == Approx (c.bar).margin (0.001));
        CHECK (p.agoAtBeat (4.0 * c.bar) == Approx (0.0).margin (0.001));
    }
    // After a bar of 3/4 the bars of 4/4 begin on beats 3, 7, 11.
    const auto m = dsp::Meter::from (4, 4, 11.0, true);
    CHECK (m.shift == Approx (-1.0));
}

TEST_CASE ("Until Off goes round without a change until it is switched off", "[dsp][peikko][repeat]")
{
    for (double bpm : { 120.0, 133.7 })
    {
        INFO (bpm << " BPM");
        Player p (44100.0, bpm);
        p.play (7.95); // on the bar line, as an automation does it: Peikko hears that before the sound that belongs to it
        p.s.length = Repeat::bar;
        p.play (400.0);
        p.s.length = Repeat::off;
        p.play (4.0);
        for (double b : { 0.0, 1.0, 3.5, 5.0, 100.25, 399.0 })
            CHECK (p.agoAtBeat (8.0 + b) == Approx (4.0 * (std::floor (b / 4.0) + 1.0)).margin (0.0015 * bpm / 60.0)); // a thousandth of a second, after three minutes
        CHECK (p.agoAtBeat (407.8) > 3.0);
        CHECK (p.agoAtBeat (408.0) == Approx (0.0).margin (0.001));
    }
}

TEST_CASE ("A switch that comes a little early waits for the beat", "[dsp][peikko][repeat]")
{
    Player p;
    p.play (7.93); // 35 ms before the bar
    p.s.length = Repeat::halfBar;
    p.play (3.99);
    p.s.length = Repeat::off;
    p.play (2.0);
    CHECK (p.agoAtBeat (7.97) == Approx (0.0).margin (0.001));
    CHECK (p.agoAtBeat (8.0) == Approx (2.0).margin (0.001));
    CHECK (p.agoAtBeat (11.97) == Approx (4.0).margin (0.001));
    CHECK (p.agoAtBeat (12.0) == Approx (0.0).margin (0.001));
}

TEST_CASE ("Until Off that is on from the start plays one round first", "[dsp][peikko][repeat]")
{
    Player p;
    p.s.length = Repeat::bar;
    p.s.beats = 16.0;
    p.play (12.0);
    CHECK (p.agoAtBeat (19.9) == Approx (0.0).margin (0.001));
    CHECK (p.agoAtBeat (20.0) == Approx (4.0).margin (0.001));
    CHECK (p.agoAtBeat (24.0) == Approx (8.0).margin (0.001));

    // When the song stops, it lets go, and it starts afresh with the next one.
    CHECK (p.engine.isRepeating());
    p.s.meter.playing = false;
    p.play (4.0);
    CHECK_FALSE (p.engine.isRepeating());
    CHECK (p.ago (p.heard.size() - 1) == Approx (0.0).margin (0.001));
    p.s.meter.playing = true;
    p.s.beats = 100.0;
    p.play (8.0);
    CHECK (p.agoAtBeat (103.5) == Approx (0.0).margin (0.001));
    CHECK (p.agoAtBeat (104.5) == Approx (4.0).margin (0.001));
}

TEST_CASE ("Repeat follows jumps and short loops", "[dsp][peikko][repeat]")
{
    // One bar goes round in the host, as a pattern does while somebody works on it. Bar 4 still comes.
    Player p;
    p.s.length = Repeat::beat;
    p.s.when = Repeat::lastOfFour;
    const int bar = 96000;
    for (int k = 0; k < 8; ++k)
    {
        p.s.beats = 0.0;
        p.play (4.0);
    }
    for (int k = 0; k < 8; ++k)
        CHECK (p.ago ((size_t) (k * bar + bar / 8)) == Approx (k % 4 == 3 ? 1.0 : 0.0).margin (0.001));

    // Somebody clicks into the middle of the fourth bar: nothing of the old place may come.
    Player q;
    q.s = p.s;
    q.s.beats = 0.0;
    q.play (5.3);
    const auto jump = q.heard.size();
    q.s.beats = 13.1;
    q.play (2.9);
    q.play (13.0);
    for (size_t i = jump + 1000; i < jump + 24000 * 2; i += 500)
        CHECK (q.ago (i) == Approx (0.0).margin (0.001));
    CHECK (q.ago (jump + (size_t) ((2.9 + 12.5) * 24000.0)) == Approx (1.0).margin (0.001));
}

TEST_CASE ("Repeat never leaves its memory, however slow the song", "[dsp][peikko][repeat]")
{
    for (double bpm : { 10.0, 29.0, 45.0, 60.0 })
    {
        INFO (bpm << " BPM");
        Player p (48000.0, bpm);
        p.s.length = Repeat::twoBars;
        p.s.when = Repeat::lastTwoOfFour;
        p.play (16.0);
        const double wanted = bpm < 11.0 ? 1.0 : bpm < 30.0 ? 2.0 : bpm < 59.0 ? 4.0 : 8.0;
        CHECK (p.agoAtBeat (8.3) == Approx (wanted).margin (0.001));
        CHECK (p.agoAtBeat (7.7) == Approx (0.0).margin (0.001));
        CHECK (Repeat::lengthNames()[(int) p.engine.getLength()] == juce::StringArray { "Last Beat", "Last Half Bar", "Last Bar", "Last 2 Bars" }[juce::roundToInt (std::log2 (wanted))]);
    }
}

TEST_CASE ("Repeat follows the tempo while a piece goes round", "[dsp][peikko][repeat]")
{
    Player p;
    p.play (8.0);
    p.s.length = Repeat::beat;
    p.play (4.0);
    p.bpm = 100.0;
    p.play (8.0);
    // From now on every round is as long as a beat of the new tempo.
    const size_t round = 28800, from = p.heard.size() - 3 * round;
    int same = 0;
    for (size_t i = from; i < from + round; ++i)
        same += p.heard[i] == p.heard[i + round] && p.heard[i] == p.heard[i + 2 * round] ? 1 : 0;
    CHECK (same == (int) round);
}

TEST_CASE ("A host that counts in rough steps doesn't play a beat twice", "[dsp][peikko][repeat]")
{
    Player p;
    p.s.length = Repeat::bar;
    p.s.when = Repeat::everyOther;
    std::mt19937 random (4);
    double beats = 0.0;
    int turns = 0;
    for (int k = 0; k < 2990; ++k)
    {
        p.s.beats = beats + ((double) (random() % 1000) / 1000.0 - 0.5) * 0.006; // 3 ms
        const bool was = p.engine.isRepeating();
        p.play (256.0 / 24000.0);
        turns += was != p.engine.isRepeating() ? 1 : 0;
        beats += 256.0 / 24000.0;
    }
    CHECK (turns == 7); // nearly 32 beats
}

TEST_CASE ("Where there was nothing, Repeat puts nothing", "[dsp][peikko][repeat]")
{
    // A singer comes in with the fourth bar. The silent third one must not take their place.
    Rig r (EffectId::peikko);
    Song song;
    r.p.setPlayHead (&song);
    song.beats = 0.0;
    r.set ("peikko.repeat", (float) Repeat::bar);
    r.set ("peikko.repeatwhen", (float) Repeat::lastOfFour);
    auto in = noise (48000.0, 8.0, 0.2f, 4);
    in.clear (0, 6 * 48000);
    Buffer out (in);
    for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
    {
        Buffer b (out.getArrayOfWritePointers(), 2, pos, block);
        song.beats = pos / 24000.0;
        r.p.processBlock (b, r.midi);
    }
    for (int i = 6 * 48000; i < 7 * 48000; ++i)
        REQUIRE (out.getSample (0, i + 1920) == Approx (in.getSample (0, i)).margin (1.0e-4));
    r.p.setPlayHead (nullptr);
}

TEST_CASE ("In the plugin the repeated bar is the one before, with everything that was done to it", "[peikko][repeat]")
{
    for (double sr : { 44100.0, 96000.0 })
    {
        INFO (sr << " Hz");
        Rig r (EffectId::peikko, sr);
        Song song;
        r.p.setPlayHead (&song);
        r.set ("peikko.mode", 1.0f);
        r.set ("peikko.pitch", 4.0f);
        r.set ("peikko.scatter", 60.0f);
        r.set ("peikko.repeat", (float) Repeat::bar);
        r.set ("peikko.repeatwhen", (float) Repeat::everyOther);
        const int bar = (int) (2.0 * sr), late = r.p.getLatencySamples();
        auto out = noise (sr, 8.2, 0.2f, 4);
        for (int k = 0; k < 32; ++k) // sixteenths
            out.applyGainRamp ((int) (k * 0.25 * sr), (int) (0.25 * sr), 1.0f, 0.05f);
        for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
        {
            Buffer b (out.getArrayOfWritePointers(), 2, pos, block);
            song.beats = 2.0 * pos / sr;
            r.p.processBlock (b, r.midi);
        }
        for (int first : { 1, 3 })
            for (int i = 10; i < bar - (int) (0.011 * sr); ++i)
                REQUIRE (out.getSample (0, first * bar + late + i) == Approx (out.getSample (0, (first - 1) * bar + late + i)).margin (1.0e-6));
        r.p.setPlayHead (nullptr);
    }
}

TEST_CASE ("Repeat starts and stops without a click", "[dsp][peikko][repeat][smoothing]")
{
    for (int when = 0; when < Repeat::whenNames().size(); ++when)
        for (int length : { Repeat::beat, Repeat::halfBar, Repeat::bar })
        {
            Repeat engine;
            engine.prepare (48000.0);
            Buffer b (2, 48000 * 18);
            for (int i = 0; i < b.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 151.3 * i / 48000.0));
            for (int pos = 0; pos < b.getNumSamples(); pos += 400)
                engine.process (b.getWritePointer (0, pos), b.getWritePointer (1, pos), 400, { pos < 48000 * 14 ? length : 0, when, 120.0, pos / 24000.0, {} });
            INFO (Repeat::lengthNames()[length] << ", " << Repeat::whenNames()[when]);
            CHECK (loudestClickDb (b, 2000) < -52.0);
        }
}

TEST_CASE ("Peikko says what it repeats", "[peikko][repeat][look]")
{
    Rig r (EffectId::peikko);
    Song song;
    r.p.setPlayHead (&song);
    const auto& e = r.p.getEffectHost().get ((int) EffectId::peikko);
    auto play = [&] (double seconds)
    {
        for (int left = (int) (seconds * 48000.0); left > 0; left -= block)
        {
            auto b = noise (48000.0, (block + 0.5) / 48000.0, 0.2f, 4);
            r.p.processBlock (b, r.midi);
            song.beats += block / 24000.0;
        }
    };
    CHECK (e.getStatusText().isEmpty());
    r.set ("peikko.repeat", (float) Repeat::bar);
    play (0.5);
    CHECK (e.getStatusText() == "Waits for something to repeat");
    play (2.5);
    CHECK (e.getStatusText() == "Repeats the last bar");
    r.set ("peikko.repeatwhen", (float) Repeat::lastOfFour);
    play (0.5);
    CHECK (e.getStatusText() == "Will repeat the last bar");
    r.p.setPlayHead (nullptr);
}
