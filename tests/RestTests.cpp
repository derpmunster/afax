// Effects rest while there is nothing to hear (DECISIONS.md D101), and nobody may hear that they did.
// A few tours run with the other tests. For a long search: AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=500 afax_tests "[tours]"
#include "TestRig.h"
#include "effects/MasterMetered.h"
#include <catch2/catch_approx.hpp>
#include <array>
#include <cstdio>
#include <random>

using namespace afax;
using namespace afax::test;

namespace
{
    using Buffer = juce::AudioBuffer<float>;

    /** The same session in two processors: one may rest, the other never does. */
    class Twins
    {
    public:
        Twins (EffectId id, unsigned seed) : random (seed)
        {
            constexpr double rates[] { 48000.0, 48000.0, 44100.0, 96000.0 };
            constexpr int blocks[] { 32, 64, 100, 256, 441, 1024 };
            rate = rates[upTo (4)];
            block = blocks[upTo (6)];
            channels = chance (20) ? 1 : 2;
            keyChannels = chance (50) ? 0 : 1 + upTo (2);
            song.playing = chance (70);
            const auto main = juce::AudioChannelSet::canonicalChannelSet (channels);
            for (auto& p : both)
            {
                juce::AudioProcessor::BusesLayout l;
                l.inputBuses.add (main);
                l.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (keyChannels));
                l.outputBuses.add (main);
                REQUIRE (p.setBusesLayout (l));
                p.setPlayHead (&song);
                p.setRateAndBufferSizeDetails (rate, block);
                p.prepareToPlay (rate, block);
            }
            both[1].getStack().setRestingAllowed (false);

            const int others = chance (30) ? 1 + upTo (2) : 0, at = upTo (others + 1); // now and then in a chain
            for (int k = 0; k <= others; ++k)
                load (k, k == at ? id : static_cast<EffectId> (upTo (numEffects)));
            log << juce::String (rate) << " Hz, " << block << ", " << channels << " channels, key " << keyChannels << (song.playing ? "" : ", song stands still");
            for (int k = upTo (2) * upTo (4); k > 0; --k)
                turn();
        }

        /** Music, a pause in which something may happen, and the music again. */
        void run()
        {
            play (0.5 + 1.5 * any(), true, any() < 0.5f);
            for (int k = upTo (3); k >= 0; --k)
            {
                play (chance (60) ? 5.5 + 2.5 * any() : 3.0 * any(), false, chance (15));
                if (k > 0)
                    something();
            }
            play (0.8, true, any() < 0.5f);
        }

        /** How loud the difference between the two is at most, against the loudest there was. */
        double getDifferenceDb() const { return 10.0 * std::log10 (juce::jmax (1.0e-20, apart / juce::jmax (1.0e-4, loudest))); }
        /** What the rounding in one effect becomes in those after it, most of all in Peikko, which measures how long a wave is. */
        double getLimitDb() { return both[0].getStack().size() > 1 ? -80.0 : -90.0; }
        double getWorstMoment() const { return worstAt; } // in seconds
        double getRestedSeconds() const { return (double) rested / rate; }
        juce::String log;

    private:
        int upTo (int n) { return (int) (random() % (unsigned) n); }
        bool chance (int percent) { return upTo (100) < percent; }
        float any() { return (float) upTo (100001) / 100000.0f; }

        AfaxProcessor& unit (int twin, int k) { return *both[(size_t) twin].getStack().getLayout()[(size_t) k]; }

        void load (int k, EffectId id)
        {
            using Sound = Effect::Sound;
            const auto sound = chance (70) ? Sound::latest : chance (80) ? Sound::v1 : Sound::beforeV1;
            const bool plain = chance (10);
            const unsigned preset = random();
            for (int twin = 0; twin < 2; ++twin)
            {
                auto& stack = both[(size_t) twin].getStack();
                if (k == 0)
                    set (both[(size_t) twin], ParamIDs::effect, (float) id);
                else
                    REQUIRE (stack.add (id));
                auto& p = unit (twin, k);
                const auto& entries = p.getPresets().getEntries (id);
                const auto& entry = entries[preset % entries.size()];
                if (! plain)
                    p.getPresets().load (entry);
                if (id == EffectId::masteri)
                    set (p, "masteri.eqmode", 0.0f); // the linear one is built on another thread, never at the same moment
                p.getEffectHost().get ((int) id).setSound (sound);
                both[(size_t) twin].serviceEffects();
                if (twin == 0)
                    log << key (id) << (plain ? juce::String() : " \"" + entry.name + "\"") << (sound == Sound::latest ? "" : ", an old sound") << "; ";
            }
        }

        void set (AfaxProcessor& p, const juce::String& id, float plain)
        {
            auto* prm = p.getState().getParameter (id);
            REQUIRE (prm != nullptr);
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
        }

        void turn()
        {
            const int k = upTo (both[0].getStack().size());
            const auto& all = unit (0, k).getParameters();
            const auto prefix = key (unit (0, k).getSelectedEffect()) + ".";
            for (int tries = 0; tries < 1000; ++tries)
            {
                const int i = upTo (all.size());
                const auto* prm = dynamic_cast<juce::RangedAudioParameter*> (all[i]);
                if (prm == nullptr)
                    continue;
                const auto id = prm->getParameterID();
                if (! id.startsWith (prefix) && (id.contains (".") || id.startsWith ("stack_control") || id == ParamIDs::effect || ! chance (20)))
                    continue;
                if (id == "masteri.eqmode")
                    continue;
                const float v = chance (30) ? (float) upTo (2) : any();
                log << "; " << id << " = " << prm->getText (v, 40);
                for (int twin = 0; twin < 2; ++twin)
                {
                    unit (twin, k).getParameters()[i]->setValueNotifyingHost (v);
                    both[(size_t) twin].serviceEffects();
                }
                return;
            }
        }

        void something()
        {
            switch (upTo (6))
            {
                case 0: case 1: turn(); break;
                case 2: song.bpm = 60.0 + 120.0 * any(); log << "; " << juce::String (song.bpm) << " BPM"; break;
                case 3: song.beats = 256.0 * any(); log << "; jumps to beat " << juce::String (song.beats); break;
                case 4: song.playing = ! song.playing; log << (song.playing ? "; starts" : "; stops"); break;
                default: break;
            }
        }

        void play (double seconds, bool music, bool withKey)
        {
            log << "; " << juce::String (seconds, 2) << (music ? " s of music" : " s of silence") << (withKey && keyChannels > 0 ? " with a key" : "");
            juce::MidiBuffer midi;
            for (juce::int64 end = sample + (juce::int64) (seconds * rate); sample < end;)
            {
                const int n = chance (90) ? block : 1 + upTo (block);
                Buffer in (juce::jmax (1, channels + keyChannels), n);
                in.clear();
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) (sample + i) / rate, beat = std::fmod (t, 0.25);
                    const float hit = 0.3f * (float) std::exp (-20.0 * beat) * (2.0f * any() - 1.0f);
                    const float tone = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * t) + 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 663.0 * t);
                    if (music)
                        for (int ch = 0; ch < channels; ++ch)
                            in.setSample (ch, i, hit + (ch == 0 ? tone : 0.8f * tone));
                    if (withKey)
                        for (int ch = 0; ch < keyChannels; ++ch)
                            in.setSample (channels + ch, i, 2.0f * hit);
                }
                std::array<Buffer, 2> out { in, in };
                for (int twin = 0; twin < 2; ++twin)
                    both[(size_t) twin].processBlock (out[(size_t) twin], midi);
                for (int i = 0; i < n; ++i, ++sample)
                    compare (out[0], out[1], i);
                song.beats += n * song.bpm / (60.0 * rate);
                if (both[0].getStack().getNumResting() == both[0].getStack().size())
                    rested += n;
            }
        }

        /** Both as mean powers over 10 ms. */
        void compare (const Buffer& withRest, const Buffer& without, int i)
        {
            for (int ch = 0; ch < channels; ++ch)
            {
                const double b = without.getSample (ch, i), d = withRest.getSample (ch, i) - b;
                power += b * b;
                differing += std::isfinite (d) ? d * d : 1.0e12;
            }
            if (++counted < (int) (0.01 * rate))
                return;
            loudest = juce::jmax (loudest, power / counted);
            if (differing / counted > apart)
            {
                apart = differing / counted;
                worstAt = (double) sample / rate;
            }
            power = differing = 0.0;
            counted = 0;
        }

        std::mt19937 random;
        Song song;
        std::array<AfaxProcessor, 2> both;
        double rate = 48000.0;
        int block = 256, channels = 2, keyChannels = 0;
        juce::int64 sample = 0, rested = 0;
        double power = 0.0, differing = 0.0, loudest = 0.0, apart = 0.0, worstAt = 0.0;
        int counted = 0;
    };

    /** Seconds of silence until the effect rests, or 1000 if that takes longer than `most`. */
    double untilRest (Rig& r, double most)
    {
        for (double t = 0.0; t < most; t += 0.1)
        {
            if (r.p.getStack().getNumResting() == 1)
                return t;
            r.run (silence ((int) (0.1 * r.sr)));
        }
        return 1000.0;
    }
} // namespace

TEST_CASE ("Every effect rests in silence, alone in its instance too, but not before its sound has died away", "[rest]")
{
    for (int e = 0; e < numEffects; ++e)
    {
        const auto id = static_cast<EffectId> (e);
        INFO (key (id));
        Rig r (id);
        const auto sound = noise (48000.0, 0.5, 0.2f, 7);
        r.run (sound);
        const double tail = r.p.getTailLengthSeconds(), after = untilRest (r, tail + 15.0);
        CHECK (after >= juce::jmax (4.8, tail)); // in case something still comes, five seconds
        CHECK (after < 1000.0);
        r.run (sound);
        CHECK (r.p.getStack().getNumResting() == 0);
    }
}

TEST_CASE ("What wakes an effect, and what doesn't", "[rest]")
{
    Rig r (EffectId::presoori, 48000.0, true);
    Song song;
    r.p.setPlayHead (&song);
    const auto nothing = silence (block);
    const auto sound = noise (48000.0, 0.1, 0.2f, 7);
    auto rests = [&] { return r.p.getStack().getNumResting() == 1; };
    REQUIRE (untilRest (r, 8.0) < 1000.0);

    song.beats = 100.0;
    r.run (nothing);
    CHECK (rests());

    SECTION ("a sound")
    {
        r.run (sound);
        CHECK_FALSE (rests());
    }
    SECTION ("a control of the effect")
    {
        r.set ("presoori.ratio", 7.0f);
        r.run (nothing);
        CHECK_FALSE (rests());
        CHECK (untilRest (r, 6.0) > 4.8); // it may be turned again
        CHECK (rests());
    }
    SECTION ("a control that every effect has")
    {
        r.set (ParamIDs::outGain, -3.0f);
        r.run (nothing);
        CHECK_FALSE (rests());
    }
    SECTION ("a sound on its sidechain")
    {
        r.run (nothing, &sound);
        CHECK_FALSE (rests());
    }
    SECTION ("a new tempo")
    {
        song.bpm = 90.0;
        r.run (nothing);
        CHECK_FALSE (rests());
    }
    SECTION ("Motion, for as long as it is on")
    {
        r.set (ParamIDs::motion, 1.0f);
        r.run (nothing);
        CHECK (untilRest (r, 10.0) == 1000.0);
        r.set (ParamIDs::motion, 0.0f);
        CHECK (untilRest (r, 8.0) < 1000.0);
    }
    SECTION ("a preset")
    {
        r.p.getPresets().load (r.p.getPresets().getEntries (EffectId::presoori)[3]);
        r.run (nothing);
        CHECK_FALSE (rests());
    }
    SECTION ("another effect")
    {
        r.set (ParamIDs::effect, (float) EffectId::chorus);
        r.run (nothing);
        CHECK_FALSE (rests());
        CHECK (untilRest (r, 8.0) < 1000.0);
        r.run (nothing, &sound); // this one doesn't listen to the sidechain
        CHECK (rests());
    }
    SECTION ("nothing that has no part in the sound")
    {
        r.set ("chorus.rate", 3.0f); // of an effect that isn't in use
        r.run (nothing);
        CHECK (rests());
    }
}

TEST_CASE ("Whatever holds a sound or makes one of its own doesn't rest", "[rest]")
{
    struct Case { EffectId id; const char* control; float value; };
    for (const auto& c : { Case { EffectId::peikko, "peikko.freeze", 1.0f }, Case { EffectId::diilei, "diilei.feedback", 110.0f }, Case { EffectId::limitteri, "limitteri.dither", 1.0f } })
    {
        INFO (c.control);
        Rig r (c.id);
        r.set (c.control, c.value);
        r.run (noise (48000.0, 1.0, 0.2f, 7));
        CHECK (untilRest (r, 20.0) == 1000.0);
    }
}

TEST_CASE ("Loudness meters go on while the effect rests", "[rest]")
{
    for (const auto id : { EffectId::limitteri, EffectId::masteri })
    {
        INFO (key (id));
        Rig r (id);
        auto& effect = dynamic_cast<MasterMetered&> (r.p.getEffectHost().get ((int) id));
        r.run (noise (48000.0, 4.0, 0.2f, 7));
        const float whole = effect.getMeters().integrated;
        CHECK (whole > -30.0f);
        REQUIRE (untilRest (r, 15.0) < 1000.0);
        CHECK (effect.getMeters().integrated == Catch::Approx (whole).margin (0.3)); // a pause doesn't count
        CHECK (effect.getMeters().shortTerm < -69.0f);
        effect.requestMeterReset(); // a click on the figures
        r.run (silence (block));
        CHECK (r.p.getStack().getNumResting() == 1);
        CHECK (effect.getMeters().integrated < -69.0f);
    }
}

TEST_CASE ("Nobody hears that an effect has rested, whatever happened meanwhile", "[rest][tours]")
{
    juce::ScopedJuceInitialiser_GUI init;
    const int from = fromEnvironment ("AFAX_STRESS_FROM", 1), rounds = fromEnvironment ("AFAX_STRESS_ROUNDS", 1);
    const auto only = juce::SystemStats::getEnvironmentVariable ("AFAX_STRESS_ONLY", {});
    const bool told = juce::SystemStats::getEnvironmentVariable ("AFAX_STRESS_TRACE", {}).isNotEmpty();
    int slept = 0, tours = 0;
    for (int seed = from; seed < from + rounds; ++seed)
        for (int e = 0; e < numEffects; ++e)
        {
            const auto id = static_cast<EffectId> (e);
            if (only.isNotEmpty() && only != key (id))
                continue;
            Twins twins (id, (unsigned) (seed * numEffects + e));
            twins.run();
            ++tours;
            slept += twins.getRestedSeconds() > 0.0 ? 1 : 0;
            if (told)
                std::printf ("%s\t%d\t%.1f\t%.2f\t%s; worst at %.2f s\n", key (id).toRawUTF8(), seed, twins.getDifferenceDb(), twins.getRestedSeconds(), twins.log.toRawUTF8(), twins.getWorstMoment());
            INFO ("round " << seed << ": " << twins.log);
            CHECK (twins.getDifferenceDb() < twins.getLimitDb());
        }
    CHECK (slept > tours / 4);
}
