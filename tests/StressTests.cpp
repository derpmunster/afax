// Random chains, edits, controls, buffers and projects, as nobody would think of trying them by hand.
// A few rounds run with the other tests. For a long search: AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=500 afax_tests "[stress]"
#include "PluginEditor.h"
#include "StackPresets.h"
#include "TestRig.h"
#include <cstdlib>
#include <random>

using namespace afax;

namespace
{
    int fromEnvironment (const char* name, int otherwise)
    {
        const auto v = juce::SystemStats::getEnvironmentVariable (name, {});
        return v.isEmpty() ? otherwise : v.getIntValue();
    }

    /** A song position that jumps, stops and changes its tempo. */
    struct Song final : juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setBpm (bpm);
            p.setPpqPosition (beats);
            p.setIsPlaying (playing);
            return p;
        }
        double bpm = 120.0, beats = 0.0;
        bool playing = true;
    };

    class Session
    {
    public:
        explicit Session (unsigned seed) : random (seed), onlyUndoable (seed % 2 == 0)
        {
            p = std::make_unique<AfaxProcessor>();
            p->setPlayHead (&song);
            prepare();
            p->serviceEffects();
            start = describe (*p);
            if (seed % 5 == 0) // with its window open; drawn windows are tested elsewhere
                editor = std::make_unique<AfaxEditor> (*p);
        }

        void run (int steps)
        {
            for (int i = 0; i < steps && ! failed; ++i)
            {
                edit();
                play();
                if (editor != nullptr)
                {
                    editor->getView().pollNow();
                    if (chance (10))
                        p->getStack().select (upTo (p->getStack().size()));
                }
            }
            if (! failed)
                roundTrip();
            if (! failed)
                undoEverything();
        }

        bool failed = false;
        juce::String log;

    private:
        int upTo (int n) { return (int) (random() % (unsigned) n); }
        bool chance (int percent) { return upTo (100) < percent; }
        float any() { return (float) upTo (100001) / 100000.0f; }

        void note (const juce::String& s)
        {
            log << s << "\n";
            if (juce::SystemStats::getEnvironmentVariable ("AFAX_STRESS_TRACE", {}).isNotEmpty())
                std::fprintf (stderr, "%s\n", s.toRawUTF8());
        }
        void fail (const juce::String& s)
        {
            failed = true;
            juce::String chain;
            for (const auto& u : p->getStack().getLayout())
                chain << getEffectInfo (u->getSelectedEffect()).key.data() << (u->isUnitOn() ? "" : "(off)")
                      << " (" << u->getMeters().inPeak[0].load() << " to " << u->getMeters().outPeak[0].load() << ") ";
            note ("FAILED: " + s + "\nchain: " + chain);
        }

        void prepare()
        {
            constexpr double rates[] { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 22050.0, 11025.0, 16000.0, 32000.0 };
            constexpr int blocks[] { 16, 32, 64, 128, 441, 512, 1024, 2048 };
            rate = rates[upTo (chance (80) ? 4 : 9)];
            block = blocks[upTo (8)];
            juce::AudioProcessor::BusesLayout l;
            const auto main = chance (25) ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
            l.inputBuses.add (main);
            l.inputBuses.add (chance (50) ? juce::AudioChannelSet::disabled() : chance (30) ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
            l.outputBuses.add (main);
            p->releaseResources();
            if (! p->setBusesLayout (l))
                return fail ("the layout was refused");
            p->setNonRealtime (chance (20));
            p->setRateAndBufferSizeDetails (rate, block);
            p->prepareToPlay (rate, block);
            note ("prepare " + juce::String (rate) + " Hz, " + juce::String (block) + ", " + main.getDescription() + (p->isNonRealtime() ? ", offline" : ""));
        }

        void turn (AfaxProcessor& unit)
        {
            const auto& all = unit.getParameters();
            const auto prefix = test::key (unit.getSelectedEffect()) + ".";
            for (int tries = 0; tries < 400; ++tries)
                if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (all[upTo (all.size())]))
                    if (const auto id = prm->getParameterID(); id.startsWith (prefix) || ! id.contains (".") || chance (1))
                    {
                        if (id == ParamIDs::effect && unit.isAddedEffect())
                            continue;
                        if (onlyUndoable && (id.startsWith ("stack_control") || id == "limitteri.learn"))
                            continue; // the host's, and one that switches itself off: neither is a step to undo
                        const float v = chance (30) ? (float) upTo (2) : any();
                        note ("  " + id + " = " + prm->getText (v, 40));
                        if (onlyUndoable || chance (50))
                            UndoHistory::setAsGesture (*prm, v);
                        else
                            prm->setValueNotifyingHost (v);
                        return;
                    }
        }

        void edit()
        {
            auto& s = p->getStack();
            const int n = s.size(), a = upTo (n), b = upTo (n);
            const auto effect = static_cast<EffectId> (upTo (numEffects));
            const auto name = juce::String (getEffectInfo (effect).key.data());
            const auto unit = s.getLayout()[(size_t) a];
            const int what = upTo (22);
            if (onlyUndoable && (what == 8 || what == 9 || what == 14 || what == 15)) // steps back are tested at the end
                return;
            switch (what)
            {
                case 0: case 1: case 2: note ("add " + name + " at " + juce::String (a)); s.add (effect, a); break;
                case 3: note ("remove " + juce::String (a)); s.remove (a); break;
                case 4: note ("move " + juce::String (a) + " to " + juce::String (b)); s.move (a, b); break;
                case 5: note ("replace " + juce::String (a) + " by " + name); s.replace (a, effect); break;
                case 6: note ("duplicate " + juce::String (a)); s.duplicate (a); break;
                case 7: note ("switch " + juce::String (a)); s.setOn (a, ! s.isOn (a)); break;
                case 8: note ("undo"); p->getUndo().undo(); break;
                case 9: note ("redo"); p->getUndo().redo(); break;
                case 10:
                    if (chance (40))
                    {
                        const int i = upTo ((int) getStackPresets().size());
                        note ("stack preset " + juce::String (i));
                        s.load (getStackPresets()[(size_t) i]);
                    }
                    break;
                case 11: case 12:
                {
                    std::vector<const FactoryPreset*> its;
                    for (const auto& f : getFactoryPresets())
                        if (f.effect == unit->getSelectedEffect())
                            its.push_back (&f);
                    if (! its.empty())
                    {
                        const auto preset = juce::String::fromUTF8 (its[(size_t) upTo ((int) its.size())]->name);
                        note ("preset " + preset + " in " + juce::String (a));
                        unit->getPresets().loadFactory (unit->getSelectedEffect(), preset);
                    }
                    break;
                }
                case 13: if (chance (30)) prepare(); break;
                case 14:
                    note ("save and load");
                    p->getStateInformation (saved);
                    p->setStateInformation (saved.getData(), (int) saved.getSize());
                    break;
                case 15:
                    if (saved.getSize() > 0)
                    {
                        note ("load an earlier project");
                        p->setStateInformation (saved.getData(), (int) saved.getSize());
                    }
                    break;
                case 16:
                    if (unit->isAddedEffect())
                    {
                        const auto& specs = unit->getEffectHost().get ((int) unit->getSelectedEffect()).getUiParams();
                        const auto id = specs[(size_t) upTo ((int) specs.size())].id;
                        note ("automate " + juce::String (id));
                        s.automate (unit, id);
                    }
                    break;
                case 17: note ("stop automating"); s.stopAutomating (upTo (4)); break;
                default:
                    note ("turn controls of " + juce::String (a));
                    for (int i = 0; i < 4; ++i)
                        turn (*unit);
                    break;
            }
            if (! onlyUndoable && chance (30)) // the host's automation
                s.getControl (upTo (4)).setValueNotifyingHost (any());
            if (chance (10))
                song.bpm = 20.0 + 400.0 * any();
            if (chance (10))
                song.beats = 4096.0 * any();
            if (chance (10))
                song.playing = ! song.playing;
            if (chance (80))
                p->serviceEffects();
        }

        void play()
        {
            const int kind = upTo (6);
            double gainDb = 0.0; // eight effects at +24 dB each are loud, and that is what was asked for
            for (const auto& u : p->getStack().getLayout())
            {
                for (auto* id : { ParamIDs::inGain, ParamIDs::outGain })
                    gainDb += juce::jmax (0.0f, u->getState().getRawParameterValue (id)->load());
                if (u->getSelectedEffect() == EffectId::iikuu)
                    gainDb += 30.0; // its bands can boost as well
            }
            allowed = juce::jmax (allowed, 1000.0 * juce::Decibels::decibelsToGain (gainDb));
            juce::MidiBuffer midi;
            for (int k = 0; k < 6; ++k)
            {
                const int n = chance (70) ? block : 1 + upTo (block * (chance (10) ? 3 : 1));
                juce::AudioBuffer<float> b (juce::jmax (1, p->getTotalNumInputChannels()), n);
                for (int ch = 0; ch < b.getNumChannels(); ++ch)
                    for (int i = 0; i < n; ++i)
                    {
                        const float noise = any() * 2.0f - 1.0f, t = (float) (sample + i) / (float) rate;
                        float v = 0.0f;
                        switch (kind)
                        {
                            case 0: break;
                            case 1: v = noise; break;
                            case 2: v = std::sin (690.0f * t) > 0.0f ? 1.0f : -1.0f; break;
                            case 3: v = 1.0e-7f * noise; break;
                            default: v = 0.3f * std::sin (690.0f * t) + 0.3f * noise * std::exp (-10.0f * std::fmod (t, 0.5f)); break;
                        }
                        b.setSample (ch, i, v);
                    }
                p->processBlock (b, midi);
                sample += n;
                song.beats += n * song.bpm / (60.0 * rate);
                for (int ch = 0; ch < p->getMainBusNumOutputChannels(); ++ch)
                    for (int i = 0; i < n; ++i)
                        if (const float v = b.getSample (ch, i); ! std::isfinite (v))
                            return fail ("the output is not a number");
                        else
                            loudest = juce::jmax (loudest, std::abs (v));
                if (loudest > allowed)
                    return fail ("the output is " + juce::String (loudest) + " loud");
                if (chance (30))
                    p->serviceEffects();
            }
            p->serviceEffects();
            if (p->getLatencySamples() != p->getStack().getLatencySamples())
                fail ("the host knows another latency");
        }

        static juce::String describe (AfaxProcessor& a)
        {
            juce::String s;
            int k = 0;
            for (const auto& u : a.getStack().getLayout())
            {
                s << "effect " << k++ << (u->isUnitOn() ? " on\n" : " off\n");
                for (const auto& v : u->toSound())
                    s << v["id"].toString() << " " << juce::String ((double) v["v"], 3) << "\n";
            }
            for (int i = 0; i < Stack::numControls; ++i)
            {
                const auto id = a.getStack().getControl (i).getTargetId();
                const auto unit = a.getStack().getControl (i).getUnit();
                const auto l = a.getStack().getLayout();
                if (const auto at = std::find (l.begin(), l.end(), unit); unit != nullptr && at != l.end())
                    s << "control " << i << " " << id << " of " << (int) (at - l.begin()) << "\n";
            }
            return s;
        }

        /** Two lines of describe() with the same control and, but for rounding, the same value. */
        static bool sameValue (const juce::String& a, const juce::String& b)
        {
            const double x = a.fromFirstOccurrenceOf (" ", false, false).getDoubleValue(), y = b.fromFirstOccurrenceOf (" ", false, false).getDoubleValue();
            return a.contains (".") && a.upToFirstOccurrenceOf (" ", false, false) == b.upToFirstOccurrenceOf (" ", false, false)
                && std::abs (x - y) <= 0.0011 + 1.0e-5 * std::abs (x);
        }

        void compare (const juce::String& expected, const juce::String& got, const juce::String& what)
        {
            if (expected == got)
                return;
            const auto x = juce::StringArray::fromLines (expected), y = juce::StringArray::fromLines (got);
            for (int i = 0; i < juce::jmax (x.size(), y.size()); ++i)
                if (x[i] != y[i] && ! sameValue (x[i], y[i]))
                    return fail (what + ": \"" + x[i] + "\" became \"" + y[i] + "\"");
        }

        void roundTrip()
        {
            const auto before = describe (*p);
            juce::MemoryBlock project;
            p->getStateInformation (project);
            AfaxProcessor other;
            other.setStateInformation (project.getData(), (int) project.getSize());
            compare (before, describe (other), "saved and loaded elsewhere");
        }

        void undoEverything()
        {
            const auto last = withoutAutomation (describe (*p));
            int steps = 0;
            auto& undo = p->getUndo();
            for (; undo.canUndo() && steps < 5000; ++steps)
                undo.undo();
            play();
            if (onlyUndoable && ! failed)
                compare (withoutAutomation (start), withoutAutomation (describe (*p)), "everything undone");
            for (int i = 0; i < steps; ++i)
                undo.redo();
            play();
            if (onlyUndoable && ! failed)
                compare (last, withoutAutomation (describe (*p)), "everything done again");
        }

        static juce::String withoutAutomation (const juce::String& s) { return s.upToFirstOccurrenceOf ("control ", false, false); }

        std::mt19937 random;
        const bool onlyUndoable;
        juce::String start;
        Song song;
        std::unique_ptr<AfaxProcessor> p;
        std::unique_ptr<AfaxEditor> editor;
        juce::MemoryBlock saved;
        double rate = 48000.0;
        int block = 512;
        juce::int64 sample = 0;
        float loudest = 0.0f;
        double allowed = 1000.0;
    };
} // namespace

TEST_CASE ("Random sessions never break the sound or lose a setting", "[stress]")
{
    juce::ScopedJuceInitialiser_GUI init;
    const int from = fromEnvironment ("AFAX_STRESS_FROM", 1), rounds = fromEnvironment ("AFAX_STRESS_ROUNDS", 12);
    for (int seed = from; seed < from + rounds; ++seed)
    {
        Session s ((unsigned) seed);
        s.run (60);
        INFO ("round " << seed << "\n" << s.log);
        CHECK_FALSE (s.failed);
    }
}

TEST_CASE ("A broken signal from another plugin does no lasting harm", "[stress]")
{
    for (int e = 0; e < numEffects; ++e)
        for (const float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
        {
            const auto id = static_cast<EffectId> (e);
            INFO (test::key (id) << ", " << bad);
            test::Rig r (id, 48000.0, true);
            auto in = test::noise (48000.0, 0.5, 0.2f, 3);
            const auto good = in;
            in.setSample (0, 5000, bad);
            in.setSample (1, 9000, -bad);
            r.run (in, &in);
            const auto after = r.run (good, &good);
            float peak = 0.0f;
            bool finite = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < after.getNumSamples(); ++i)
                {
                    finite = finite && std::isfinite (after.getSample (ch, i));
                    peak = juce::jmax (peak, std::abs (after.getSample (ch, i)));
                }
            CHECK (finite);
            CHECK (peak > 0.01f);
            CHECK (peak < 4.0f);
        }
}
