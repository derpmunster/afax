// Viritys (v1.3.0): in tune to the cent, the same singer, the hard steps, harmonies in the key, Mumble, Find Key, Live.
#include "TestRig.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "effects/Viritys.h"
#include <catch2/catch_approx.hpp>
#include <functional>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi, rate = 48000.0;
    using Buffer = juce::AudioBuffer<float>;

    double hzOf (double midi) { return 440.0 * std::exp2 ((midi - 69.0) / 12.0); }

    /** Somebody singing "aah" on the note that `midi` says for each moment. The resonances stay where they are. */
    Buffer sing (double seconds, const std::function<double (double)>& midi, double sr = rate, float amp = 0.2f)
    {
        Buffer b (2, (int) (sr * seconds));
        b.clear();
        double phase = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double f = hzOf (midi (i / sr));
            phase += f / sr;
            double v = 0.0;
            for (int h = 1; h * f < 5000.0; ++h)
            {
                double strength = 0.03;
                for (auto [centre, width, height] : { std::array { 700.0, 130.0, 1.0 }, { 1150.0, 150.0, 0.7 }, { 2700.0, 250.0, 0.25 } })
                    strength += height / (1.0 + juce::square ((h * f - centre) / width));
                v += strength * std::sin (twoPi * h * phase + 0.4 * h * h);
            }
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) v);
        }
        return b;
    }

    Buffer part (const Buffer& b, double from, double seconds, double sr = rate)
    {
        Buffer out (2, (int) (sr * seconds));
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, 0, b, ch, (int) (sr * from), out.getNumSamples());
        return out;
    }

    /** The note of a sound that stands still, in MIDI notes: how long it takes to repeat itself. */
    double noteOf (const Buffer& b, double sr = rate)
    {
        const auto* x = b.getReadPointer (0);
        const int n = b.getNumSamples(), longest = (int) (sr / 50.0);
        std::vector<double> alike;
        for (int lag = 0; lag <= longest + 1; ++lag)
        {
            double cross = 0.0, energy = 1.0e-9;
            for (int i = 0; i + longest + 1 < n; ++i)
            {
                cross += (double) x[i] * x[i + lag];
                energy += (double) x[i + lag] * x[i + lag];
            }
            alike.push_back (cross / std::sqrt (energy));
        }
        const int shortest = (int) (sr / 1000.0);
        const double best = *std::max_element (alike.begin() + shortest, alike.end());
        for (int lag = shortest; lag <= longest; ++lag)
        {
            const auto k = (size_t) lag;
            if (alike[k] > 0.93 * best && alike[k] >= alike[k - 1] && alike[k] >= alike[k + 1])
                return 69.0 + 12.0 * std::log2 (sr / (lag + 0.5 * (alike[k - 1] - alike[k + 1]) / (alike[k - 1] - 2.0 * alike[k] + alike[k + 1])) / 440.0);
        }
        return 0.0;
    }

    double toneDb (const Buffer& b, double hz)
    {
        std::complex<double> sum;
        const int n = b.getNumSamples();
        for (int i = 0; i < n; ++i)
            sum += (double) b.getSample (0, i) * (0.5 - 0.5 * std::cos (twoPi * i / n)) * std::polar (1.0, -twoPi * hz * i / rate);
        return 20.0 * std::log10 (4.0 * std::abs (sum) / n + 1.0e-10);
    }

    struct Moped : Rig
    {
        explicit Moped (std::vector<std::pair<const char*, float>> settings, double sampleRate = rate) : Rig (EffectId::viritys, sampleRate)
        {
            for (const auto& [name, value] : settings)
                set (juce::String ("viritys.") + name, value);
            fx().reset();
        }
        Viritys& fx() { return static_cast<Viritys&> (p.getEffectHost().get ((int) EffectId::viritys)); }
    };
} // namespace

TEST_CASE ("Viritys brings a wrong note to the right one, to the cent", "[viritys]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (auto [sung, wanted] : { std::pair { 45.37, 45.0 }, { 57.3, 57.0 }, { 63.62, 64.0 }, { 72.45, 72.0 } })
        {
            INFO (sung << " at " << sr << " Hz");
            Moped r ({ { "speed", 0.0f } }, sr);
            const double midi = sung;
            const auto out = r.run (sing (1.0, [midi] (double) { return midi; }, sr));
            CHECK (noteOf (part (out, 0.6, 0.2, sr), sr) == Approx (wanted).margin (0.02));
        }
}

TEST_CASE ("Viritys keeps to the key", "[viritys]")
{
    for (auto [key, scale, sung, wanted] : { std::tuple { 0, (int) Viritys::major, 61.4, 62.0 }, { 0, (int) Viritys::minorPentatonic, 61.2, 60.0 },
                                             { 9, (int) Viritys::minor, 56.3, 57.0 }, { 2, (int) Viritys::major, 60.6, 61.0 } })
    {
        INFO ("key " << key << ", scale " << scale << ", sung " << sung);
        Moped r ({ { "speed", 0.0f }, { "key", (float) key }, { "scale", (float) scale } });
        const double midi = sung;
        CHECK (noteOf (part (r.run (sing (1.0, [midi] (double) { return midi; })), 0.6, 0.2)) == Approx (wanted).margin (0.02));
    }

    Moped own ({ { "speed", 0.0f }, { "scale", (float) Viritys::myNotes } });
    for (int k = 0; k < 12; ++k)
        own.set ("viritys.note" + juce::String (k), k == 5 ? 1.0f : 0.0f); // F only
    CHECK (noteOf (part (own.run (sing (1.0, [] (double) { return 62.8; })), 0.6, 0.2)) == Approx (65.0).margin (0.02));
}

TEST_CASE ("Viritys sings a note outside the key only where it is clearly meant", "[viritys]")
{
    // C D E Eb D in C major, by somebody who is `off` semitones above every note.
    const auto tune = [] (double off)
    {
        return [off] (double t) { return (t < 0.8 ? 60.0 : t < 1.6 ? 62.0 : t < 2.4 ? 64.0 : t < 3.2 ? 63.0 : 62.0) + off; };
    };
    const auto sings = [&] (double off, std::vector<std::pair<const char*, float>> more, double from)
    {
        std::vector<std::pair<const char*, float>> settings { { "speed", 0.0f }, { "scale", (float) Viritys::major } };
        settings.insert (settings.end(), more.begin(), more.end());
        Moped r (settings);
        const auto out = r.run (sing (4.2, tune (off)));
        return noteOf (part (out, from + r.p.getLatencySamples() / rate, 0.2));
    };
    CHECK (sings (0.08, {}, 2.7) == Approx (63.0).margin (0.03));
    CHECK (sings (0.08, {}, 3.5) == Approx (62.0).margin (0.03));
    // Who is this far off all the time could mean either: the key decides.
    for (double off : { -0.4, 0.4 })
    {
        INFO ("off by " << off);
        const double note = sings (off, {}, 2.7);
        CHECK (std::abs (note - (off > 0.0 ? 64.0 : 62.0)) < 0.03);
    }
    // With Strict Key, with notes picked by hand, in Live and with Flutter it never leaves the key.
    for (const char* name : { "strict", "live", "flutter" })
    {
        INFO (name);
        const double note = sings (0.08, { { name, 1.0f } }, 2.7);
        CHECK (std::min (std::abs (note - 62.0), std::abs (note - 64.0)) < 0.03);
    }
    std::vector<std::pair<const char*, float>> mine { { "scale", (float) Viritys::myNotes } };
    for (const char* name : { "note1", "note3", "note6", "note8", "note10" })
        mine.push_back ({ name, 0.0f });
    CHECK (std::abs (sings (0.08, mine, 2.7) - 63.0) > 0.9);
}

TEST_CASE ("Viritys: a note outside the key is there from its start, in one piece", "[viritys]")
{
    // C E Eb C, half a second each. Every 5 ms the note it holds is written down.
    Moped r ({ { "speed", 0.0f }, { "scale", (float) Viritys::major } });
    const auto voice = sing (3.4, [] (double t) { return t < 1.0 ? 60.0 : t < 1.5 ? 64.0 : t < 2.0 ? 63.0 : 60.0; });
    std::vector<int> notes;
    for (int at = 0; at + 240 <= voice.getNumSamples(); at += 240)
    {
        auto block = part (voice, at / rate, 240 / rate);
        juce::MidiBuffer none;
        r.p.processBlock (block, none);
        const float hz = r.fx().getNotes().second;
        const double midi = hz > 0.0f ? 69.0 + 12.0 * std::log2 (hz / 440.0) : -1.0;
        const int note = juce::roundToInt (midi);
        if (note > 0 && std::abs (midi - note) < 0.1 && (notes.empty() || notes.back() != note))
            notes.push_back (note);
    }
    CHECK (notes == std::vector { 60, 64, 63, 60 });
}

TEST_CASE ("Viritys: choosing a key takes effect at once, and a note switched by hand stays switched", "[viritys]")
{
    Moped r ({});
    const auto pick = [&] (const char* control, int value)
    {
        const juce::String id = "viritys." + juce::String (control);
        if (! r.fx().pick (id, value, [&] (const juce::String& other, float v) { r.set (other, v); }))
            r.set (id, (float) value);
    };
    const int cMajor = 0b101010110101;
    CHECK (r.fx().getAllowedNotes() == dsp::NoteChooser::anyNote);
    CHECK (r.fx().getShown ("viritys.key") == Effect::none); // Chromatic has no key
    pick ("key", 0); // the key it stood on already
    CHECK (r.fx().getAllowedNotes() == cMajor);
    CHECK (r.fx().getShown ("viritys.key") == Effect::itself);
    CHECK (r.fx().getShown ("viritys.note1") == 0);
    CHECK (r.fx().getShown ("viritys.note2") == 1);
    pick ("scale", Viritys::minor);
    pick ("key", 9); // A minor: a scale that was chosen stays
    CHECK ((int) r.get ("viritys.scale") == Viritys::minor);
    CHECK (r.fx().getAllowedNotes() == cMajor);

    pick ("note10", 1); // and A#
    CHECK ((int) r.get ("viritys.scale") == Viritys::myNotes);
    CHECK (r.fx().getAllowedNotes() == (cMajor | 1 << 10));
    pick ("note11", 0); // instead of B
    CHECK (r.fx().getAllowedNotes() == ((cMajor | 1 << 10) & ~(1 << 11)));
    pick ("key", 2); // D: with an F and no F# that is minor
    CHECK ((int) r.get ("viritys.scale") == Viritys::minor);
    CHECK (r.fx().getAllowedNotes() == ((cMajor | 1 << 10) & ~(1 << 11)));

    // My Notes with nothing left out yet starts as what was allowed before. After that it is what it was.
    Moped q ({ { "key", 7.0f }, { "scale", (float) Viritys::major } });
    const int gMajor = q.fx().getAllowedNotes();
    CHECK (q.fx().pick ("viritys.scale", Viritys::myNotes, [&] (const juce::String& id, float v) { q.set (id, v); }));
    CHECK (q.fx().getAllowedNotes() == gMajor);
    CHECK_FALSE (q.fx().pick ("viritys.scale", Viritys::myNotes, [&] (const juce::String& id, float v) { q.set (id, v); }));

    // Out of all twelve notes it takes the mode that was sung.
    Moped a ({});
    const std::array<int, 8> minorTune { 0, 3, 7, 3, 8, 7, 3, 0 };
    a.run (sing (8.0, [&] (double t) { return 57.0 + minorTune[(size_t) std::min (7, (int) t)]; }));
    a.fx().pick ("viritys.key", 9, [&] (const juce::String& id, float v) { a.set (id, v); });
    CHECK ((int) a.get ("viritys.scale") == Viritys::minor);
}

TEST_CASE ("Viritys: the menus, switches and the dial change the notes in one step, and show them", "[viritys]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, rate, 512);
    p.prepareToPlay (rate, 512);
    auto& state = p.getState();
    const auto value = [&] (const char* name) { return (int) std::lround (state.getRawParameterValue ("viritys." + juce::String (name))->load()); };
    auto* effect = state.getParameter (ParamIDs::effect);
    effect->setValueNotifyingHost (effect->convertTo0to1 ((float) EffectId::viritys));
    const auto find = [] (juce::Component& in, const juce::String& title, auto&& self) -> juce::Component*
    {
        for (auto* c : in.getChildren())
            if (c->getTitle() == title && (dynamic_cast<juce::ComboBox*> (c) != nullptr || dynamic_cast<juce::Button*> (c) != nullptr))
                return c;
            else if (auto* found = self (*c, title, self))
                return found;
        return nullptr;
    };
    const auto withWindow = [&] (bool advanced, const std::function<void (EditorView&)>& f)
    {
        p.setUiAdvanced (advanced);
        p.serviceEffects();
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* view = dynamic_cast<EditorView*> (editor->getChildComponent (0));
        REQUIRE (view != nullptr);
        f (*view);
    };
    withWindow (true, [&] (EditorView& view)
    {
        auto* key = dynamic_cast<juce::ComboBox*> (find (view, "Key", find));
        auto* cSharp = dynamic_cast<juce::Button*> (find (view, "C#", find));
        REQUIRE (key != nullptr);
        REQUIRE (cSharp != nullptr);
        CHECK (key->getSelectedId() == 0);
        CHECK (key->getTextWhenNothingSelected() == "Any");
        CHECK (cSharp->getToggleState());
        p.getUndo().clear();
        key->setSelectedItemIndex (0, juce::sendNotificationSync); // C, which it stood on all along
        CHECK (value ("scale") == Viritys::major);
        CHECK (key->getText() == "C");
        CHECK_FALSE (cSharp->getToggleState());
        cSharp->setToggleState (true, juce::sendNotificationSync);
        cSharp->onClick();
        CHECK (value ("scale") == Viritys::myNotes);
        CHECK (value ("note1") == 1);
        CHECK (value ("note3") == 0);
        CHECK (p.getUndo().undo()); // one step for all of it
        CHECK (value ("scale") == Viritys::major);
        CHECK (value ("note3") == 1);
    });
    withWindow (false, [&] (EditorView& view)
    {
        NoteDial* dial = nullptr;
        for (auto* c : view.getChildren())
            if (auto* d = dynamic_cast<NoteDial*> (c))
                dial = d;
        REQUIRE (dial != nullptr);
        const auto place = NoteDial::Place::in (dial->getLocalBounds().toFloat());
        const auto click = [&] (juce::Point<float> at)
        {
            const auto now = juce::Time::getCurrentTime();
            dial->mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             dial, dial, now, at, now, 1, false });
        };
        for (int k = 0; k < 12; ++k)
            CHECK (place.noteAt (place.ofNote (k)) == k);
        CHECK (place.noteAt (place.centre) == -1);
        CHECK_FALSE (dial->hitTest (2, 2));
        click (place.ofNote (11)); // C major without its B
        CHECK (value ("scale") == Viritys::myNotes);
        CHECK (value ("note11") == 0);
        CHECK (value ("note0") == 1);
        CHECK (value ("note1") == 0);
        click (place.ofNote (11));
        CHECK (value ("note11") == 1);
    });
}

TEST_CASE ("Viritys at Speed 0 sings a slide in steps", "[viritys]")
{
    for (bool flutter : { false, true })
    {
        INFO ("Flutter " << (flutter ? "on" : "off"));
        Moped slide ({ { "speed", 0.0f }, { "flutter", flutter ? 1.0f : 0.0f } });
        const auto out = slide.run (sing (2.5, [] (double t) { return 57.0 + 2.0 * t; }));
        double furthest = 0.0;
        int onNote = 0, all = 0;
        for (double t = 0.3; t < 2.3; t += 0.05, ++all)
        {
            const double note = noteOf (part (out, t, 0.05)), off = std::abs (note - std::round (note));
            furthest = std::max (furthest, note);
            onNote += off < 0.04 ? 1 : 0;
        }
        CHECK (onNote > 0.7 * all); // the others have a step in them
        CHECK (furthest == Approx (61.5).margin (0.6));
    }
}

TEST_CASE ("Viritys holds one note through a vibrato and lets it swing, unless Flutter is on", "[viritys]")
{
    // Sung 0.2 sharp, and as wide as opera: it crosses the middle to the notes on both sides. What swings by more than
    // half a semitone each way is kept to that.
    for (double wide : { 0.3, 0.62, 1.1 })
        for (double hz : { 4.6, 5.5, 6.8 })
        {
            INFO (wide << " semitones, " << hz << " Hz");
            const auto voice = sing (3.0, [=] (double t) { return 60.2 + wide * std::sin (twoPi * hz * t); });
            auto notes = [&] (bool flutter)
            {
                Moped r ({ { "speed", 0.0f }, { "flutter", flutter ? 1.0f : 0.0f }, { "trills", 100.0f } });
                const auto out = r.run (voice);
                std::vector<double> n;
                for (double t = 1.0; t < 2.9; t += 0.01)
                    n.push_back (noteOf (part (out, t, 0.032)));
                return n;
            };
            const auto held = notes (false);
            const auto [low, high] = std::minmax_element (held.begin(), held.end());
            double middle = 0.0, fastest = 0.0;
            for (size_t k = 0; k < held.size(); ++k)
            {
                middle += held[k] / (double) held.size();
                if (k > 0)
                    fastest = std::max (fastest, std::abs (held[k] - held[k - 1]));
            }
            CHECK (middle == Approx (60.0).margin (0.08));
            CHECK (*high - *low > 1.4 * std::min (0.5, wide)); // of 2, less what a reading of 45 ms evens out
            CHECK (*high - *low < 1.3);
            CHECK (*high - *low < 2.4 * wide);
            CHECK (fastest < 0.01 * twoPi * hz * wide * 1.3 + 0.05); // it swings, it doesn't jump
            if (wide > 0.5)
            {
                const auto jumping = notes (true);
                int steps = 0;
                for (size_t k = 1; k < jumping.size(); ++k)
                    steps += std::abs (jumping[k] - jumping[k - 1]) > 0.2 ? 1 : 0;
                CHECK (steps > 15);
            }
        }
}

TEST_CASE ("Viritys holds one note while the singer wanders around it, and still follows the tune", "[viritys]")
{
    // Out of tune by up to 0.6 either way, slowly, with a little shaking on top.
    Moped wander ({ { "speed", 0.0f } });
    const auto out = wander.run (sing (4.0, [] (double t) { return 60.0 + 0.6 * std::sin (twoPi * 0.4 * t) + 0.05 * std::sin (twoPi * 9.0 * t); }));
    for (double t = 0.4; t < 3.9; t += 0.05)
        CHECK (noteOf (part (out, t, 0.045)) == Approx (60.0).margin (0.06));

    // Half and whole steps at 200 ms a note, each sung 0.2 flat, slurred over 40 ms.
    const std::array<int, 10> tune { 60, 62, 64, 65, 64, 62, 60, 59, 60, 67 };
    Moped r ({ { "speed", 0.0f } });
    const auto sung = sing (2.2, [&] (double t)
    {
        const double at = t / 0.2;
        const int k = std::min (9, (int) at), before = std::max (0, k - 1);
        const double way = std::min (1.0, (at - k) * 5.0);
        return tune[(size_t) before] + way * (tune[(size_t) k] - tune[(size_t) before]) - 0.2;
    });
    const auto tuned = r.run (sung);
    const double late = r.fx().getLatencySamples() / rate;
    for (size_t k = 0; k < tune.size(); ++k)
    {
        INFO ("note " << k);
        CHECK (noteOf (part (tuned, 0.2 * (double) k + 0.13 + late, 0.05)) == Approx (tune[k]).margin (0.05));
    }
}

TEST_CASE ("Viritys doesn't waver between two notes when the voice is halfway between them", "[viritys]")
{
    for (const double swing : { 0.0, 1.0 }) // straight, and with a vibrato
    {
        Moped r ({ { "speed", 0.0f } });
        const auto out = r.run (sing (5.0, [swing] (double t)
        {
            return 60.5 + 0.12 * std::sin (twoPi * 1.3 * t) + 0.08 * std::sin (twoPi * 3.1 * t) + swing * std::sin (twoPi * 5.5 * t);
        }));
        int changes = 0;
        double before = -1.0;
        for (double t = 0.5; t < 4.6; t += 0.0909) // half a swing
        {
            const double held = 0.5 * (noteOf (part (out, t, 0.04)) + noteOf (part (out, t + 0.0909, 0.04)));
            if (before > 0.0 && std::abs (held - before) > 0.6)
                ++changes;
            before = held;
        }
        INFO ("a vibrato of " << swing);
        CHECK (changes <= 1);
    }
}

TEST_CASE ("Viritys stays in its octave when the voice is rough", "[viritys]")
{
    // Every other wave is quieter, as in a growl, and the lowest overtone comes and goes: half a wave, a wave and two waves
    // look nearly the same then. A little breath goes with it.
    for (float speed : { 0.0f, 10.0f, 40.0f })
        for (double note : { 46.2, 53.8, 60.3 })
        {
            INFO ("sung " << note << ", Speed " << speed);
            Buffer voice (2, (int) (rate * 4.0));
            juce::Random random (7);
            double phase = 0.0;
            for (int i = 0; i < voice.getNumSamples(); ++i)
            {
                const double t = i / rate;
                phase += hzOf (note + 0.2 * std::sin (twoPi * 0.7 * t)) / rate;
                const double growl = 0.22 * std::max (0.0, std::sin (twoPi * 0.9 * t)), thin = 0.5 + 0.45 * std::sin (twoPi * 0.63 * t);
                const double v = thin * std::sin (twoPi * phase) + std::sin (twoPi * 2.0 * phase + 1.0) + 0.3 * std::sin (twoPi * 3.0 * phase)
                               + 0.4 * std::sin (twoPi * 4.0 * phase + 2.0) + 0.1 * std::sin (twoPi * 7.0 * phase);
                const auto x = (float) (0.12 * (v * (1.0 + growl * std::cos (juce::MathConstants<double>::pi * phase)) + 0.06 * (random.nextDouble() - 0.5)));
                voice.setSample (0, i, x);
                voice.setSample (1, i, x);
            }
            Moped r ({ { "speed", speed } });
            r.run (voice); // twice: what comes first doesn't matter here
            int wrong = 0, all = 0;
            for (int at = 0; at + 512 <= voice.getNumSamples(); at += 512, ++all)
            {
                auto block = part (voice, at / rate, 512 / rate);
                juce::MidiBuffer midi;
                r.p.processBlock (block, midi);
                const auto [in, out] = r.fx().getNotes();
                wrong += at > rate && (in <= 0.0f || std::abs (12.0 * std::log2 (in / hzOf (note))) > 2.0) ? 1 : 0;
                wrong += at > rate && (out <= 0.0f || std::abs (12.0 * std::log2 (out / hzOf (note))) > 2.0) ? 1 : 0;
            }
            CHECK (wrong == 0);
        }
}

TEST_CASE ("Viritys glides where the voice slides and holds the note where it only slips", "[viritys]")
{
    // The most the pitch moves in a hundredth of a second, and the furthest it gets from `held`.
    const auto listen = [] (float speed, const std::function<double (double)>& sung, double from, double to, double held)
    {
        Moped r ({ { "speed", speed } });
        const auto out = r.run (sing (3.0, sung));
        const double late = r.fx().getLatencySamples() / rate;
        double before = -1.0, jump = 0.0, off = 0.0;
        for (double t = from; t < to; t += 0.01)
        {
            const double n = noteOf (part (out, t + late, 0.045));
            if (before > 0.0)
                jump = std::max (jump, std::abs (n - before));
            off = std::max (off, std::abs (n - held));
            before = n;
        }
        return std::pair { jump, off };
    };

    // Up by eight semitones in a quarter of a second: 0.33 in a hundredth of a second.
    const auto slide = [] (double t) { return 52.1 + 8.0 * juce::jlimit (0.0, 1.0, (t - 1.0) * 4.0); };
    CHECK (listen (0.0f, slide, 0.8, 1.6, 56.0).first < 1.1);
    CHECK (listen (10.0f, slide, 0.8, 1.6, 56.0).first < 0.8);

    // Three semitones down and back within a tenth of a second, as at a B or a G.
    const auto slip = [] (double t) { return 57.1 - (std::abs (t - 1.5) < 0.05 ? 3.0 * (0.5 + 0.5 * std::cos (twoPi * (t - 1.5) * 10.0)) : 0.0); };
    CHECK (listen (0.0f, slip, 1.2, 1.8, 57.0).second < 0.4);

    // An uneven wobble isn't a vibrato.
    const auto wobble = [] (double t) { return 57.2 + 0.7 * std::sin (twoPi * 1.7 * t) * std::sin (twoPi * (3.1 * t + 0.6 * std::sin (twoPi * 0.9 * t))); };
    CHECK (listen (0.0f, wobble, 0.5, 2.7, 57.0).second < 0.6);
}

TEST_CASE ("Viritys jumps to no note that is shorter than Shortest Note", "[viritys]")
{
    // A scale up and down in notes of this many milliseconds. Counts the notes that come out, and how long the shortest one is.
    const auto run = [] (float shortest, double each)
    {
        const std::array<int, 16> scale { 60, 62, 64, 65, 67, 69, 71, 72, 74, 72, 71, 69, 67, 65, 64, 62 };
        const auto tune = [&] (double t) // a singer takes a hundredth of a second from one note to the next
        {
            const double x = std::max (0.0, 1000.0 * (t - 0.5) / each), part = x - std::floor (x);
            const auto at = [&] (int k) { return (double) scale[(size_t) (k % 16)]; };
            const int k = std::min (32, (int) x);
            return k == 32 ? 60.0 : at (k) + (at (k + 1) - at (k)) * juce::jlimit (0.0, 1.0, (part - 1.0) * each / 10.0 + 1.0);
        };
        Moped r ({ { "speed", 0.0f }, { "shortest", shortest } });
        const auto voice = sing (0.5 + 0.032 * each + 0.8, tune);
        int notes = 0, before = 0;
        double since = 0.0, least = 10.0;
        for (int at = 0; at + 64 <= voice.getNumSamples(); at += 64)
        {
            auto block = part (voice, at / rate, 64 / rate);
            juce::MidiBuffer midi;
            r.p.processBlock (block, midi);
            const float hz = r.fx().getNotes().second;
            const int note = hz > 0.0f ? juce::roundToInt (69.0 + 12.0 * std::log2 (hz / 440.0)) : 0;
            const double off = hz > 0.0f ? std::abs (69.0 + 12.0 * std::log2 (hz / 440.0) - note) : 1.0;
            if (note == before || off > 0.1)
                continue;
            if (before > 0 && notes > 0)
                least = std::min (least, at / rate - since);
            ++notes;
            before = note;
            since = at / rate;
        }
        return std::pair { notes, 1000.0 * least };
    };

    CHECK (run (60.0f, 62.5).first >= 29); // 32nd notes at 120 BPM: nearly all of them
    CHECK (run (30.0f, 45.0).first >= 28);
    CHECK (run (160.0f, 200.0).first >= 31);
    for (float shortest : { 100.0f, 160.0f, 250.0f, 400.0f })
        for (double each : { 62.5, 90.0, 130.0 })
        {
            INFO ("Shortest Note " << shortest << " ms, notes of " << each << " ms");
            if (each < 0.8 * shortest)
                CHECK (run (shortest, each).second > 0.8 * shortest);
        }
}

TEST_CASE ("Viritys closes the holes in a word and passes over scraps of a note", "[viritys]")
{
    // The voice squeaks for 12 ms, rumbles for 16 ms without a note, and ends each word in 20 ms of something else.
    Moped r ({ { "speed", 10.0f } });
    auto voice = sing (4.0, [] (double t)
                       {
                           const double x = std::fmod (t, 0.8);
                           return x > 0.3 && x < 0.312 ? 66.0 : x > 0.6 ? 49.0 : 57.3;
                       });
    juce::Random random (3);
    float rumble = 0.0f;
    for (int i = 0; i < voice.getNumSamples(); ++i)
    {
        const double x = std::fmod (i / rate, 0.8);
        const bool hole = x > 0.45 && x < 0.466, quiet = x > 0.62;
        rumble += 0.05f * (random.nextFloat() - 0.5f - rumble);
        if (hole || quiet)
            for (int ch = 0; ch < 2; ++ch)
                voice.setSample (ch, i, (hole ? 1.0f : 0.001f) * rumble);
    }
    int silent = 0, off = 0, all = 0;
    const double late = r.fx().getLatencySamples() / rate;
    for (int at = 0; at + 64 <= voice.getNumSamples(); at += 64)
    {
        auto block = part (voice, at / rate, 64 / rate);
        juce::MidiBuffer midi;
        r.p.processBlock (block, midi);
        const double t = at / rate - late, x = std::fmod (t, 0.8);
        if (t < 0.8 || x < 0.02 || x > 0.7)
            continue;
        const float hz = r.fx().getNotes().second;
        const double note = hz > 0.0f ? 69.0 + 12.0 * std::log2 (hz / 440.0) : 0.0;
        ++all;
        silent += x < 0.58 && hz <= 0.0f ? 1 : 0;
        off += hz > 0.0f && std::abs (note - 57.0) > 0.5 ? 1 : 0;
    }
    CHECK (all > 1000);
    CHECK (silent == 0);
    CHECK (off == 0);
}

TEST_CASE ("Viritys starts a word on its own note when a low breath runs into it, however rough the voice", "[viritys]")
{
    // Nothing lies between the two, as on a rough take. The pitch moves by most of a semitone from one wave to the next.
    for (int k = 0; k < 6; ++k)
    {
        INFO ("moved by " << 4 * k << " ms");
        dsp::NotePath path;
        path.reset();
        path.setShortest (160.0f);
        const int word = 120 + k, ahead = 48;
        std::vector<int> notes;
        for (int i = 0; i < 260; ++i)
        {
            const float t = 0.004f * (float) i, in = 0.004f * (float) (i - word), rough = (i / 2) % 2 == 0 ? -0.45f : 0.45f;
            const float sung = i < word ? 46.6f + 1.2f * std::sin (juce::MathConstants<float>::twoPi * 7.0f * t) + 0.5f * rough : std::min (57.0f, 54.7f + 18.0f * in) + rough;
            path.add (192.0 * i, sung, i < word + 8 ? 0.001f : 0.03f, 0b101011010110, false);
            if (i < ahead)
                continue;
            path.look (192.0 * (i - ahead), 0.06f);
            notes.push_back (path.getNote());
        }
        CHECK (notes[(size_t) word - 5] < 50);
        CHECK (notes[(size_t) word + 3] >= 54);
        CHECK (notes[(size_t) word + 60] == 57);
    }
}

TEST_CASE ("Viritys doesn't flicker when the voice falls at the end of a word", "[viritys]")
{
    // Down by ten semitones in a tenth of a second, in steps, as a rough voice does. The steps used to let go of the note.
    for (double later : { 0.0, 0.0021, 0.0045 })
    {
        INFO ("moved by " << 1000.0 * later << " ms");
        Moped r ({ { "speed", 10.0f }, { "key", 0.0f }, { "scale", 1.0f } });
        auto& fx = r.fx();
        const double falls = 1.2 + later, block = 128.0 / rate;
        auto voice = sing (2.0, [falls] (double t) { return t < falls ? 57.1 : 57.1 - 2.0 * std::min (5.0, std::floor ((t - falls) / 0.02) + 1.0); });
        for (int ch = 0; ch < 2; ++ch)
            for (int i = (int) (rate * (falls + 0.11)); i < voice.getNumSamples(); ++i)
                voice.setSample (ch, i, 0.0f);
        float before = 0.0f, furthest = 0.0f, letsGo = 0.0f;
        for (int i = 0; (i + 1) * block < 2.0; ++i)
        {
            r.run (part (voice, i * block, block));
            const auto [in, out] = fx.getNotes();
            if (i * block < 1.0 || in <= 0.0f || out <= 0.0f)
                continue;
            const float moved = 12.0f * std::log2 (out / in);
            furthest = std::max (furthest, moved);
            letsGo = std::max (letsGo, before - moved);
            before = moved;
        }
        CHECK (furthest > 3.0f); // it holds the note, or goes on to a lower one on the way
        CHECK (letsGo < 1.0f);
    }
}

TEST_CASE ("Viritys doesn't dive when a voice starts or stops creaking", "[viritys]")
{
    // A creaking voice makes every other wave weaker, so it repeats after two of them: the same note, an octave lower.
    for (double sung : { 57.2, 60.3 })
        for (double weak : { 0.4, 0.25 })
        {
            INFO (sung << ", every other wave at " << weak);
            auto voice = sing (2.0, [sung] (double) { return sung; });
            const double f = hzOf (sung);
            for (int i = 0; i < voice.getNumSamples(); ++i)
                if (const double t = i / rate; t > 1.0 && t < 1.35)
                {
                    const double wave = t * f, into = wave - std::floor (wave); // from the one to the other in a tenth of a wave
                    const double here = (long) wave % 2 != 0 ? weak : 1.0, before = (long) wave % 2 != 0 ? 1.0 : weak;
                    for (int ch = 0; ch < 2; ++ch)
                        voice.setSample (ch, i, voice.getSample (ch, i) * (float) (before + (here - before) * std::min (1.0, 10.0 * into)));
                }
            Moped r ({ { "speed", 10.0f } });
            auto& fx = r.fx();
            float furthest = 0.0f;
            bool low = false;
            const double block = 256.0 / rate;
            for (int i = 0; (i + 1) * block < 2.0; ++i)
            {
                r.run (part (voice, i * block, block));
                const auto [in, out] = fx.getNotes();
                if (in <= 0.0f || out <= 0.0f)
                    continue;
                if (i * block > 0.5)
                    furthest = std::max (furthest, std::abs (12.0f * std::log2 (out / in)));
                low = low || in < 0.6f * (float) f;
            }
            CHECK (low); // it does hear the lower one
            CHECK (furthest < 0.5f);
        }
}

TEST_CASE ("Viritys follows the voice that Voice names", "[viritys]")
{
    const auto choices = juce::StringArray { "Any", "Low Voice", "High Voice", "Instrument" };
    for (auto [voice, sung] : { std::pair { 0, 57.3 }, { 1, 45.3 }, { 2, 60.3 }, { 2, 81.3 }, { 3, 76.3 } })
    {
        INFO (choices[voice] << " on " << sung);
        Moped r ({ { "speed", 0.0f }, { "voice", (float) voice } });
        const double midi = sung;
        const auto out = r.run (sing (1.0, [midi] (double) { return midi; }));
        CHECK (noteOf (part (out, 0.6, 0.2)) == Approx (std::round (sung)).margin (0.03));
    }
}

TEST_CASE ("Viritys: Speed, Correct, Tolerance and Humanize leave as much of the singer as they say", "[viritys]")
{
    const auto flat = [] (double) { return 59.7; };
    auto noteWith = [&] (std::vector<std::pair<const char*, float>> settings, double from)
    {
        Moped r (settings);
        return noteOf (part (r.run (sing (2.0, flat)), from, 0.12));
    };
    CHECK (noteWith ({ { "speed", 0.0f }, { "correct", 50.0f } }, 1.0) == Approx (59.85).margin (0.02));
    CHECK (noteWith ({ { "speed", 0.0f }, { "correct", 0.0f } }, 1.0) == Approx (59.7).margin (0.02));
    CHECK (noteWith ({ { "speed", 0.0f }, { "tolerance", 40.0f } }, 1.0) == Approx (59.7).margin (0.02));
    CHECK (noteWith ({ { "speed", 0.0f }, { "tolerance", 10.0f } }, 1.0) == Approx (59.9).margin (0.02));
    CHECK (noteWith ({ { "speed", 300.0f } }, 0.12) < 59.85); // on its way
    CHECK (noteWith ({ { "speed", 300.0f } }, 1.8) == Approx (60.0).margin (0.02));

    // Shaking around a note that is 0.2 flat, too fast for a vibrato: Humanize brings it up and lets it shake.
    auto swing = [] (float speed, float humanize)
    {
        Moped r ({ { "speed", speed }, { "humanize", humanize } });
        const auto out = r.run (sing (3.0, [] (double t) { return 59.8 + 0.25 * std::sin (twoPi * 13.0 * t); }));
        double low = 1000.0, high = 0.0;
        for (double t = 2.0; t < 2.8; t += 0.02)
        {
            const double n = noteOf (part (out, t, 0.045));
            low = std::min (low, n);
            high = std::max (high, n);
        }
        return std::pair { 0.5 * (low + high), high - low };
    };
    const auto [hardMiddle, hard] = swing (0.0f, 0.0f);
    const auto [softMiddle, soft] = swing (0.0f, 100.0f);
    CHECK (hard < 0.03);
    CHECK (soft > 0.33); // of 0.5, a little less because each reading takes a quarter of a turn
    CHECK (hardMiddle == Approx (60.0).margin (0.02));
    CHECK (softMiddle == Approx (60.0).margin (0.06));
}

TEST_CASE ("Viritys with Correct at zero gives the voice back as it was", "[viritys]")
{
    Moped r ({ { "correct", 0.0f } });
    const auto in = sing (4.0, [] (double t) { return 57.0 + 0.3 * std::sin (twoPi * 0.7 * t); });
    const auto out = r.run (in);
    const int late = r.fx().getLatencySamples();
    double off = 0.0, all = 0.0;
    for (int i = 3 * 48000; i < in.getNumSamples() - late; ++i)
    {
        off += juce::square ((double) out.getSample (0, i + late) - in.getSample (0, i));
        all += juce::square ((double) in.getSample (0, i));
    }
    CHECK (10.0 * std::log10 (off / all) < -25.0);
}

TEST_CASE ("Viritys leaves breath and S sounds alone, and the level", "[viritys]")
{
    for (float speed : { 0.0f, 60.0f })
    {
        Moped r ({ { "speed", speed } });
        const auto hiss = noise (rate, 2.0, 0.1f, 5);
        CHECK (rmsDb (r.run (hiss), 24000) == Approx (rmsDb (hiss, 24000)).margin (0.4));
        const auto voice = sing (3.0, [] (double t) { return 55.4 + (t > 1.5 ? 4.0 : 0.0); });
        CHECK (rmsDb (r.run (voice), 48000) == Approx (rmsDb (voice, 48000)).margin (0.8));
    }
}

TEST_CASE ("Viritys Formant changes the singer and not the note", "[viritys]")
{
    auto middle = [] (float formant)
    {
        Moped r ({ { "speed", 0.0f }, { "formant", formant } });
        const auto out = part (r.run (sing (1.5, [] (double) { return 50.2; })), 1.0, 0.3);
        CHECK (noteOf (out) == Approx (50.0).margin (0.03));
        double sum = 0.0, all = 0.0;
        for (int h = 2; h < 34; ++h)
        {
            const double hz = h * hzOf (50.0), power = std::pow (10.0, 0.1 * toneDb (out, hz));
            sum += power * 12.0 * std::log2 (hz);
            all += power;
        }
        return sum / all;
    };
    const double own = middle (0.0f);
    CHECK (middle (6.0f) - own == Approx (6.0).margin (2.0));
    CHECK (middle (-6.0f) - own == Approx (-6.0).margin (2.0));
}

TEST_CASE ("Viritys harmonies stay in the key", "[viritys]")
{
    using T = dsp::Tuner;
    const int cMajor = Viritys::notesOf (Viritys::major);
    CHECK (T::harmonyNote (60, 3, cMajor) == 64);  // C and E
    CHECK (T::harmonyNote (62, 3, cMajor) == 65);  // D and F
    CHECK (T::harmonyNote (60, -3, cMajor) == 57); // C and A
    CHECK (T::harmonyNote (60, 5, cMajor) == 67);
    CHECK (T::harmonyNote (71, 5, cMajor) == 77);  // B and F: a small fifth
    CHECK (T::harmonyNote (60, -12, cMajor) == 48);

    // D in C major with a third and a fifth: F and A, next to a D that is louder than both.
    Moped r ({ { "speed", 0.0f }, { "scale", (float) Viritys::major }, { "harmony", (float) T::Harmony::thirdAndFifth }, { "harmonylevel", 0.0f } });
    const auto out = part (r.run (sing (2.0, [] (double) { return 62.2; })), 1.0, 0.8);
    for (double note : { 62.0, 65.0, 69.0 })
        CHECK (std::max (toneDb (out, hzOf (note)), toneDb (out, 2.0 * hzOf (note))) > -50.0);
    CHECK (toneDb (out, hzOf (66.0)) < toneDb (out, hzOf (65.0)) - 15.0); // no F sharp

    auto off = part (r.run (sing (1.0, [] (double) { return 62.2; })), 0.5, 0.4);
    r.set ("viritys.harmony", 0.0f);
    r.run (sing (1.0, [] (double) { return 62.2; }));
    off = part (r.run (sing (1.0, [] (double) { return 62.2; })), 0.5, 0.4);
    CHECK (toneDb (off, hzOf (65.0)) < -70.0);
}

TEST_CASE ("Viritys Mumble hushes S sounds, dulls the voice and evens out the words", "[viritys]")
{
    // Loud and soft words in turn, with an S after each.
    Buffer in = sing (6.0, [] (double) { return 50.0; });
    const auto hiss = noise (rate, 6.0, 0.12f, 3);
    juce::dsp::IIR::Filter<float> high (juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 5000.0f));
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const double t = std::fmod (i / rate, 1.0);
        const bool soft = ((int) (i / rate) & 1) != 0, s = t > 0.6 && t < 0.8;
        const float word = t < 0.55 ? (soft ? 0.35f : 1.0f) * (float) std::min ({ 1.0, t / 0.02, (0.55 - t) / 0.02 }) : 0.0f;
        const float h = high.processSample (hiss.getSample (0, i));
        for (int ch = 0; ch < 2; ++ch)
            in.setSample (ch, i, word * in.getSample (ch, i) + (s ? h : 0.0f));
    }
    auto measure = [&] (float mumble)
    {
        Moped r ({ { "speed", 0.0f }, { "mumble", mumble } });
        const auto out = r.run (in);
        const double late = r.fx().getLatencySamples() / rate;
        auto level = [&] (double from, double to) { return rmsDb (part (out, from + late, to - from), 0); };
        return std::array { level (4.2, 4.5) - level (5.2, 5.5), level (4.66, 4.78) - level (4.2, 4.5) };
    };
    const auto off = measure (0.0f), full = measure (100.0f);
    CHECK (off[0] == Approx (9.1).margin (0.8));
    CHECK (full[0] < off[0] - 3.0); // the soft word came closer
    CHECK (full[1] < off[1] - 8.0); // the S stepped back
}

TEST_CASE ("Viritys Find Key hears which key a tune is in and sets it", "[viritys]")
{
    // The tunes start and end on their key's own note, as tunes do.
    for (auto [root, isMinor] : { std::pair { 7, false }, { 9, true } })
    {
        INFO (Viritys::keyNames()[root] << (isMinor ? " minor" : " major"));
        const std::vector<int> steps = isMinor ? std::vector { 0, 3, 7, 5, 3, 2, 0, 0, 7, 8, 7, 3, 2, 0, 0, 0 } : std::vector { 0, 4, 7, 5, 4, 2, 0, 0, 7, 9, 7, 4, 2, 0, 0, 0 };
        const int key = root;
        const auto tune = sing (8.0, [&] (double t) { return 48.1 + key + steps[(size_t) std::min (15, (int) (2.0 * t))]; });
        Moped r ({ { "key", 3.0f } });
        r.run (sing (3.0, [] (double) { return 61.0; })); // this was sung before it was switched on
        r.set ("viritys.findkey", 1.0f);
        r.run (tune);
        r.run (tune);
        CHECK (r.get ("viritys.findkey") == 0.0f);
        CHECK ((int) r.get ("viritys.key") == root);
        CHECK ((int) r.get ("viritys.scale") == (isMinor ? Viritys::minor : Viritys::major));
    }
}

TEST_CASE ("Viritys Live is 10 ms late and still in tune", "[viritys]")
{
    Moped r ({ { "speed", 0.0f } });
    CHECK (r.p.getLatencySamples() == Approx (0.200 * rate).margin (1.0));
    r.set ("viritys.live", 1.0f);
    r.run (silence (4800));
    CHECK (r.p.getLatencySamples() == Approx (0.010 * rate).margin (1.0));
    for (double sung : { 45.3, 57.3, 69.4 })
        CHECK (noteOf (part (r.run (sing (1.0, [sung] (double) { return sung; })), 0.6, 0.2)) == Approx (std::round (sung)).margin (0.02));
}

TEST_CASE ("Viritys presets leave the key of the song alone", "[viritys][presets]")
{
    Moped r ({ { "key", 9.0f }, { "scale", (float) Viritys::minor }, { "a4", 442.0f }, { "speed", 200.0f } });
    for (const auto& entry : r.p.getPresets().getEntries (EffectId::viritys))
        if (entry.name == "Start Here: Vocal, Tuned Hard")
            REQUIRE (r.p.getPresets().load (entry));
    CHECK (r.get ("viritys.key") == 9.0f);
    CHECK (r.get ("viritys.scale") == (float) Viritys::minor);
    CHECK (r.get ("viritys.a4") == Approx (442.0f));
    CHECK (r.get ("viritys.speed") == Approx (0.0f).margin (0.001));
    r.p.getPresets().loadDefault (EffectId::viritys);
    CHECK (r.get ("viritys.key") == 0.0f);
}

TEST_CASE ("Viritys doesn't depend on the buffer size", "[viritys]")
{
    const auto in = sing (1.5, [] (double t) { return 57.0 + 1.5 * std::sin (twoPi * 1.1 * t); });
    std::array<Buffer, 2> outs;
    for (int k = 0; k < 2; ++k)
    {
        Moped r ({ { "speed", 5.0f }, { "mumble", 60.0f }, { "harmony", 6.0f } });
        outs[(size_t) k].makeCopyOf (in);
        const int size = k == 0 ? 256 : 77;
        for (int pos = 0; pos < in.getNumSamples(); pos += size)
        {
            const int n = std::min (size, in.getNumSamples() - pos);
            Buffer b (outs[(size_t) k].getArrayOfWritePointers(), 2, pos, n);
            r.fx().process ({ b, nullptr });
        }
    }
    float most = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
        most = std::max (most, std::abs (outs[0].getSample (0, i) - outs[1].getSample (0, i)));
    CHECK (most < 1.0e-5f);
}
