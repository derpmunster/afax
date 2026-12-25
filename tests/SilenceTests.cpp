// Where nothing plays, nothing sounds (DECISIONS.md D102): no click when playback starts, and none when a control is turned.
// For a long search: AFAX_STRESS_FROM=1 AFAX_STRESS_ROUNDS=200 afax_tests "[silence]"
#include "TestRig.h"
#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

using namespace afax;
using namespace afax::test;

namespace
{
    float peakDb (const juce::AudioBuffer<float>& b) { return juce::Decibels::gainToDecibels (b.getMagnitude (0, b.getNumSamples()), -200.0f); }

    /** Turns each control while music plays and back again once everything has died away. Whatever the control switches
        off keeps the end of the music, and must not let it out when it's switched on again. */
    class QuietSession
    {
    public:
        QuietSession (EffectId effect, unsigned seed) : random (seed), rig (effect, upTo (4) == 0 ? 96000.0 : 48000.0), id (effect)
        {
            loadAnything();
            for (auto* prm : rig.p.getParameters())
                if (auto* control = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    const auto name = control->getParameterID();
                    if (name == "bittikrassari.noise" || name == "masteri.eqmode") // a hiss on purpose; a filter that is built on another thread
                        continue;
                    if (name.startsWith (key (id) + ".") || (! name.contains (".") && ! name.startsWith ("stack_control") && name != ParamIDs::effect))
                        controls.push_back (control);
                }
            std::shuffle (controls.begin(), controls.end(), random);
        }

        void run()
        {
            const auto music = noise (rig.sr, 0.1, 0.4f, 7);
            const auto moment = silence ((int) (0.05 * rig.sr));
            for (auto* control : controls)
            {
                const float before = turn (*control);
                rig.run (music);
                turn (*control);
                if (upTo (2) == 0)
                    rig.run (music);
                if (! diesAway())
                {
                    loadAnything();
                    continue;
                }
                const auto from = control->getCurrentValueAsText();
                set (*control, before);
                if (const float heard = peakDb (rig.run (moment)); heard > loudest)
                {
                    loudest = heard;
                    worst = control->getParameterID() + " from " + from + " to " + control->getCurrentValueAsText();
                }
            }
        }

        float loudest = -200.0f; // in dB, of what was heard in silence
        juce::String log, worst;

    private:
        int upTo (int n) { return (int) (random() % (unsigned) n); }

        void loadAnything()
        {
            const auto entries = rig.p.getPresets().getEntries (id);
            const auto& entry = entries[random() % entries.size()];
            rig.p.getPresets().load (entry);
            log << "| \"" << entry.name << "\", " << rig.sr << " Hz | ";
            rig.p.prepareToPlay (rig.sr, block);
        }

        void set (juce::RangedAudioParameter& control, float to)
        {
            control.setValueNotifyingHost (to);
            rig.p.serviceEffects();
            log << control.getParameterID() << " = " << control.getCurrentValueAsText() << "; ";
        }
        /** To any other place, and often to one of its ends. Returns where it is now. */
        float turn (juce::RangedAudioParameter& control)
        {
            const auto was = control.getCurrentValueAsText();
            for (int tries = 0; tries < 20 && control.getCurrentValueAsText() == was; ++tries)
                control.setValueNotifyingHost (upTo (10) < 4 ? (float) upTo (2) : (float) upTo (100001) / 100000.0f);
            set (control, control.getValue());
            return control.getValue();
        }

        /** Silence until nothing is left in the effect, not even behind Bypass or Mix. An echo comes round within 4 seconds.
            Murskaaja repeats up to 8 seconds, Peikko takes pieces from seconds ago, and Löyly's grain fades slowly: that's what
            they are for, so it has to go by too. */
        bool diesAway()
        {
            rig.set ("motion", 0.0f);
            const double seconds = id == EffectId::bittikrassari ? 9.0 : id == EffectId::peikko || id == EffectId::loyly ? 5.0
                                                                       : juce::jlimit (0.5, 4.2, rig.p.getUnitTail());
            const auto wanted = (int) (seconds * rig.sr) + rig.p.getUnitLatency();
            juce::AudioBuffer<float> b (2, block);
            for (int left = (int) (20.0 * rig.sr); left > 0; left -= block)
            {
                b.clear();
                rig.p.processBlock (b, rig.midi); // not run(), which also does the work for the window
                if (rig.p.idle.quietFor > wanted && rig.p.canRest())
                    return true;
            }
            return false;
        }

        std::mt19937 random;
        Rig rig;
        EffectId id;
        std::vector<juce::RangedAudioParameter*> controls;
    };
} // namespace

TEST_CASE ("Playback starts without a click in every preset", "[silence]")
{
    for (int e = 0; e < numEffects; ++e)
    {
        const auto id = static_cast<EffectId> (e);
        Rig r (id);
        const auto nothing = silence (4 * block);
        for (const auto& entry : r.p.getPresets().getEntries (id))
        {
            r.p.getPresets().load (entry);
            r.p.serviceEffects();
            r.p.prepareToPlay (48000.0, block);
            INFO (key (id) << " \"" << entry.name << "\"");
            CHECK (peakDb (r.run (nothing)) < -65.0f); // a few hiss
        }
    }
}

TEST_CASE ("A control that is turned while nothing plays makes no sound", "[silence]")
{
    const int first = fromEnvironment ("AFAX_STRESS_FROM", 1), rounds = fromEnvironment ("AFAX_STRESS_ROUNDS", 1);
    const auto only = juce::SystemStats::getEnvironmentVariable ("AFAX_STRESS_ONLY", {});
    const bool told = juce::SystemStats::getEnvironmentVariable ("AFAX_STRESS_TRACE", {}).isNotEmpty();
    for (int e = 0; e < numEffects; ++e)
        for (int seed = first; seed < first + rounds; ++seed)
        {
            const auto id = static_cast<EffectId> (e);
            if (only.isNotEmpty() && only != key (id))
                continue;
            QuietSession session (id, (unsigned) (1000 * seed + e));
            session.run();
            if (told)
                std::printf ("%s\t%d\t%.1f\t%s\n", key (id).toRawUTF8(), seed, session.loudest, session.worst.toRawUTF8());
            INFO ("round " << seed << ": " << session.log);
            INFO ("at " << session.worst);
            CHECK (session.loudest < -55.0f); // some hiss, softly
        }
}
