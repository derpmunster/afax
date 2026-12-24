// v0.6.0: reliability fixes from the audit (A3, A4, A6, A7, A8, B5, B6, C6).
#include "TestRig.h"
#include "PluginEditor.h"
#include "PresetTags.h"
#include "effects/ControlHelp.h"
#include "effects/Masteri.h"
#include "ui/KnobSlider.h"
#include <catch2/catch_approx.hpp>
#include <chrono>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    juce::AudioBuffer<float> sine (double sr, double seconds, double hz, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    /** Level above 6 kHz: clicks and zipper noise on a low, clean tone. */
    double highDb (const juce::AudioBuffer<float>& b, double sr, int start)
    {
        const auto c = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 6000.0f);
        juce::dsp::IIR::Filter<float> f[3];
        for (auto& x : f)
            x.coefficients = c;
        double s = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float v = b.getSample (0, i);
            for (auto& x : f)
                v = x.processSample (v);
            if (i >= start)
                s += (double) v * v;
        }
        return 10.0 * std::log10 (s / (b.getNumSamples() - start) + 1.0e-20);
    }

    /** Runs a steady tone while `move` changes parameters before every block. */
    template <typename Fn>
    juce::AudioBuffer<float> sweep (Rig& r, const juce::AudioBuffer<float>& in, Fn&& move)
    {
        juce::AudioBuffer<float> out (2, in.getNumSamples()), buf (2, block);
        for (int pos = 0; pos + block <= in.getNumSamples(); pos += block)
        {
            move (pos);
            for (int ch = 0; ch < 2; ++ch)
                buf.copyFrom (ch, 0, in, ch, pos, block);
            r.p.processBlock (buf, r.midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, block);
        }
        out.setSize (2, in.getNumSamples() / block * block, true);
        return out;
    }
} // namespace

//==============================================================================
TEST_CASE ("MultiKompro: Solo plays one band, Bypass leaves one alone, and each band has its meter", "[v060][moltibandi]")
{
    Rig r (EffectId::moltibandi);
    r.set ("moltibandi.autogain", 0.0f);
    for (auto* n : { "lowamount", "midamount", "highamount" })
        r.set (juce::String ("moltibandi.") + n, 0.0f);

    auto levelAt = [&] (double hz)
    {
        const auto in = sine (48000.0, 1.0, hz, 0.25f);
        return rmsDb (r.run (in), 24000) - rmsDb (in, 24000);
    };
    r.set ("moltibandi.lowsolo", 1.0f);
    CHECK (levelAt (50.0) == Approx (0.0).margin (0.5));
    CHECK (levelAt (1000.0) < -40.0);
    CHECK (levelAt (10000.0) < -40.0);
    r.set ("moltibandi.highsolo", 1.0f); // solos add up
    CHECK (levelAt (10000.0) == Approx (0.0).margin (0.5));
    CHECK (levelAt (1000.0) < -30.0);
    r.set ("moltibandi.lowsolo", 0.0f);
    r.set ("moltibandi.highsolo", 0.0f);
    CHECK (levelAt (50.0) == Approx (0.0).margin (0.1));
    CHECK (levelAt (1000.0) == Approx (0.0).margin (0.1));

    // Peak -6 dB, threshold -24 dB, ratio 8:1: 18 dB over, so 15.75 dB of reduction.
    r.set ("moltibandi.midamount", 100.0f);
    const auto tone = sine (48000.0, 1.0, 1000.0, 0.501f);
    const auto squashed = r.run (tone);
    auto& fx = r.p.getEffectHost().get ((int) EffectId::moltibandi);
    REQUIRE (fx.getNumGainReductionBands() == 3);
    CHECK (fx.getBandGainReductionDb (1) == Approx (15.75f).margin (1.0f));
    CHECK (fx.getBandGainReductionDb (0) < 0.5f);
    CHECK (rmsDb (squashed, 24000) - rmsDb (tone, 24000) == Approx (-15.75).margin (1.5));

    r.set ("moltibandi.midbypass", 1.0f);
    CHECK (rmsDb (r.run (tone), 24000) - rmsDb (tone, 24000) == Approx (0.0).margin (0.1));
    CHECK (fx.getBandGainReductionDb (1) < 0.01f);
}

TEST_CASE ("MultiKompro: soloing a band doesn't upset Auto Gain", "[v060][moltibandi]")
{
    Rig r (EffectId::moltibandi);
    const auto in = noise (48000.0, 2.0, 0.3f, 5);
    r.run (in);
    r.set ("moltibandi.lowsolo", 1.0f);
    const double soloed = rmsDb (r.run (in), 48000);
    r.set ("moltibandi.autogain", 0.0f);
    // Without the fix the lone low band is pushed up to the level of the whole signal.
    CHECK (soloed < rmsDb (r.run (in), 48000) + 9.0);
    CHECK (soloed < rmsDb (in, 0) - 8.0);
}

TEST_CASE ("PaineKompura: External with no key says NO KEY and leaves the sound alone", "[v060][presoori]")
{
    const auto in = noise (48000.0, 1.0, 0.5f, 3);
    {
        Rig r (EffectId::presoori);
        r.set ("presoori.scsource", 1.0f);
        r.set ("presoori.threshold", -40.0f);
        r.set ("presoori.ratio", 10.0f);
        const auto out = r.run (in);
        auto& fx = r.p.getEffectHost().get ((int) EffectId::presoori);
        CHECK (fx.getGainReductionDb() < 0.1f);
        CHECK (fx.getStatusText().startsWith ("No key"));
        CHECK (rmsDb (out, 0) == Approx (rmsDb (in, 0)).margin (0.1));
        r.set ("presoori.scsource", 0.0f);
        r.run (in);
        CHECK (fx.getGainReductionDb() > 10.0f);
        CHECK (fx.getStatusText().startsWith ("GR"));
    }
    Rig r (EffectId::presoori, 48000.0, true);
    r.set ("presoori.scsource", 1.0f);
    r.set ("presoori.threshold", -40.0f);
    r.set ("presoori.ratio", 10.0f);
    r.run (in, &in);
    auto& fx = r.p.getEffectHost().get ((int) EffectId::presoori);
    CHECK (fx.getGainReductionDb() > 10.0f);
    CHECK (fx.getStatusText().startsWith ("GR"));
    const auto quiet = silence (48000 * 5);
    r.run (quiet, &quiet); // the input exists but nothing is routed to it
    CHECK (fx.getStatusText().startsWith ("No key"));
}

//==============================================================================
TEST_CASE ("The fast true-peak detector matches the plain 8x sinc it replaces", "[v060][dynamics]")
{
    // Reference: 384-tap Kaiser sinc (beta 8), each phase normalised, computed one phase at a time.
    constexpr int phases = 8, length = 48, taps = phases * length;
    auto bessel = [] (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 30; ++k)
            sum += term *= (x / (2.0 * k)) * (x / (2.0 * k));
        return sum;
    };
    std::vector<std::vector<double>> c (phases, std::vector<double> (length));
    for (int n = 0; n < taps; ++n)
    {
        const double t = juce::MathConstants<double>::pi * (n - (taps - 1) / 2.0) / phases, x = 2.0 * n / (taps - 1) - 1.0;
        c[(size_t) (n % phases)][(size_t) (n / phases)] = std::sin (t) / t * bessel (8.0 * std::sqrt (std::max (0.0, 1.0 - x * x)));
    }
    for (auto& phase : c)
    {
        double sum = 0.0;
        for (double v : phase) sum += v;
        for (double& v : phase) v /= sum;
    }

    const auto in = noise (48000.0, 0.1, 0.9f, 11);
    dsp::TruePeakDetector fast;
    double worst = 0.0;
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        double peak = std::abs (in.getSample (0, i));
        for (auto& phase : c)
        {
            double acc = 0.0;
            for (int k = 0; k < std::min (length, i + 1); ++k)
                acc += phase[(size_t) k] * in.getSample (0, i - k);
            peak = std::max (peak, std::abs (acc));
        }
        worst = std::max (worst, std::abs (peak - (double) fast.process (in.getSample (0, i))));
    }
    CHECK (worst < 2.0e-5);
}

TEST_CASE ("Maisteri costs no more than a few reverbs' worth of CPU", "[v060][masteri]")
{
    // Relative to Kaivo on the same machine, best of several runs, so a busy build server
    // doesn't fail it. v0.5.0 was at about 2.5 times Kaivo and v0.6.0 at about 1. After 1.0
    // Kaivo became more than four times lighter and Maisteri about two times, so it is about 2.5 again.
    const auto in = noise (48000.0, 1.0, 0.3f, 2);
    auto best = [&in] (EffectId id)
    {
        Rig r (id);
        double t = 1.0e9;
        for (int k = 0; k < 6; ++k)
        {
            const auto t0 = std::chrono::steady_clock::now();
            r.run (in);
            t = std::min (t, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        }
        return t;
    };
    CHECK (best (EffectId::masteri) < 5.0 * best (EffectId::riiverbi));
}

TEST_CASE ("Maisteri: an offline bounce has the Linear EQ right from its first sample", "[v060][masteri]")
{
    Rig r (EffectId::masteri);
    for (auto* n : { "loudness", "glue", "warmth" })
        r.set (juce::String ("masteri.") + n, 0.0f);
    r.set ("masteri.monobass", 20.0f);
    r.p.setNonRealtime (true);

    // The host restores the project after preparing, then renders with no message loop at all.
    for (auto [id, v] : { std::pair { "masteri.b3gain", 6.0f }, { "masteri.b1gain", -4.0f }, { "masteri.eqmode", 1.0f } })
    {
        auto* prm = r.p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
    constexpr int order = 15, size = 1 << order;
    juce::AudioBuffer<float> out (2, size), buf (2, block);
    for (int pos = 0; pos < size; pos += block)
    {
        buf.clear();
        if (pos == 0)
            for (int ch = 0; ch < 2; ++ch)
                buf.setSample (ch, 0, 0.1f);
        r.p.processBlock (buf, r.midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, buf, ch, 0, block);
    }

    auto& fx = r.p.getEffectHost().get ((int) EffectId::masteri);
    int peakAt = 0;
    for (int i = 0; i < size; ++i)
        if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, peakAt)))
            peakAt = i;
    CHECK (std::abs (peakAt - fx.getLatencySamples()) <= 1);

    std::vector<float> d ((size_t) size * 2, 0.0f);
    std::copy (out.getReadPointer (0), out.getReadPointer (0) + size, d.begin());
    juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (d.data());
    for (double hz : { 60.0, 100.0, 300.0, 1000.0, 2500.0, 5000.0, 10000.0 })
    {
        INFO (hz << " Hz");
        const double db = juce::Decibels::gainToDecibels ((double) d[(size_t) std::lround (hz * size / 48000.0)] / 0.1);
        CHECK (db == Approx ((double) fx.getResponseDb ((float) hz)).margin (0.5));
    }
}

//==============================================================================
TEST_CASE ("Every control has a plain one-sentence tooltip", "[v060][ui]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            INFO (rp->paramID);
            const auto help = controlHelp (rp->paramID);
            CHECK (help.isNotEmpty());
            CHECK (help.endsWithChar ('.'));
            CHECK (help.length() <= 130);
        }
    for (int e = 0; e < numEffects; ++e)
        for (auto& s : p.getEffectHost().get (e).getUiParams())
            CHECK (s.help == controlHelp (s.id));
}

TEST_CASE ("Typed values are read the way people write them", "[v060][ui]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    auto typed = [&p] (const char* id, const char* text)
    {
        auto* prm = p.getState().getParameter (id);
        REQUIRE (prm != nullptr);
        return prm->convertFrom0to1 (prm->getValueForText (juce::String::fromUTF8 (text)));
    };
    CHECK (typed ("iikuu.b3freq", "2k") == Approx (2000.0f).epsilon (0.001));
    CHECK (typed ("iikuu.b3freq", "2.5 kHz") == Approx (2500.0f).epsilon (0.001));
    CHECK (typed ("iikuu.b3freq", "440") == Approx (440.0f).epsilon (0.001));
    CHECK (typed ("iikuu.b3gain", "-3 dB") == Approx (-3.0f).margin (0.01));
    CHECK (typed ("iikuu.b3gain", "-3,5") == Approx (-3.5f).margin (0.01)); // decimal comma
    CHECK (typed ("iikuu.b3gain", "+4") == Approx (4.0f).margin (0.01));
    CHECK (typed ("iikuu.b3gain", "99") == Approx (24.0f)); // out of range: the limit
    CHECK (typed ("riiverbi.decay", "1500 ms") == Approx (1.5f).epsilon (0.001));
    CHECK (typed ("riiverbi.decay", "8 s") == Approx (8.0f).epsilon (0.001));
    CHECK (typed ("diilei.time", "1.2 s") == Approx (1200.0f).epsilon (0.001));
    CHECK (typed ("presoori.ratio", "4:1") == Approx (4.0f).epsilon (0.001));
    CHECK (typed ("presoori.ratio", "\xe2\x88\x9e:1") == Approx (20.0f));
    CHECK (typed ("riiverbi.size", "75%") == Approx (75.0f).margin (0.1));

    // Whatever a control displays, it can read back.
    for (auto* prm : p.getParameters())
        if (dynamic_cast<juce::AudioParameterFloat*> (prm) != nullptr)
            for (float v : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            {
                const auto text = prm->getText (v, 64);
                INFO (prm->getName (64) << " \"" << text << "\"");
                CHECK (prm->getText (prm->getValueForText (text), 64) == text);
            }
}

TEST_CASE ("Knobs: Shift makes drags and the wheel ten times finer", "[v060][ui]")
{
    juce::ScopedJuceInitialiser_GUI init;
    KnobSlider k;
    k.setRange (0.0, 100.0);
    k.setDoubleClickReturnValue (true, 25.0);
    k.setSize (80, 80);
    auto event = [&k] (float y, int mods)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 40.0f, y }, juce::ModifierKeys (mods),
                                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                 &k, &k, now, { 40.0f, 40.0f }, now, 1, true);
    };
    const int left = juce::ModifierKeys::leftButtonModifier, shift = left | juce::ModifierKeys::shiftModifier;

    k.setValue (50.0);
    k.mouseDown (event (40.0f, left));
    k.mouseDrag (event (15.0f, left)); // 25 px up = a tenth of a turn
    CHECK (k.getValue() == Approx (60.0));
    k.mouseDrag (event (15.0f, shift)); // pressing Shift doesn't jump
    CHECK (k.getValue() == Approx (60.0));
    k.mouseDrag (event (-10.0f, shift));
    CHECK (k.getValue() == Approx (61.0));
    k.mouseUp (event (-10.0f, left));

    juce::MouseWheelDetails wheel { 0.0f, 0.5f, false, false, false };
    k.mouseWheelMove (event (40.0f, 0), wheel);
    CHECK (k.getValue() == Approx (62.0));
    k.mouseWheelMove (event (40.0f, juce::ModifierKeys::shiftModifier), wheel);
    CHECK (k.getValue() == Approx (62.1));

    k.mouseDown (event (40.0f, left | juce::ModifierKeys::altModifier));
    CHECK (k.getValue() == Approx (25.0));
    k.mouseUp (event (40.0f, left));
}

//==============================================================================
TEST_CASE ("Moving Gain, Freq, Loudness or Size makes no zipper noise", "[v060][smoothing]")
{
    // A clean 200 Hz tone: anything above 6 kHz comes from the control's steps.
    const auto in = sine (48000.0, 1.0, 200.0, 0.3f);
    auto wobble = [] (int pos) { return 0.5f + 0.5f * (float) std::sin (pos / 48000.0 * juce::MathConstants<double>::twoPi * 3.0); };
    auto measure = [&] (Rig& r, const juce::String& id, float from, float to)
    {
        auto* prm = r.p.getState().getParameter (id);
        const auto out = sweep (r, in, [&] (int pos) { prm->setValueNotifyingHost (prm->convertTo0to1 (from + (to - from) * wobble (pos))); });
        return highDb (out, 48000.0, 9600);
    };
    {
        Rig r (EffectId::iikuu);
        r.set ("iikuu.b3freq", 200.0f);
        CHECK (measure (r, "iikuu.b3gain", -12.0f, 12.0f) < -75.0);
        r.set ("iikuu.b3gain", 12.0f);
        CHECK (measure (r, "iikuu.b3freq", 100.0f, 800.0f) < -85.0);
    }
    {
        Rig r (EffectId::riiverbi);
        r.set ("riiverbi.level", 100.0f);
        CHECK (measure (r, "riiverbi.size", 20.0f, 80.0f) < -75.0);
    }
    {
        Rig r (EffectId::limitteri);
        CHECK (measure (r, "limitteri.gain", 0.0f, 6.0f) < -85.0);
    }
    {
        Rig r (EffectId::masteri);
        CHECK (measure (r, "masteri.loudness", 0.0f, 6.0f) < -75.0);
    }
}

TEST_CASE ("Iikuu: switching a band fades instead of clicking, and settles on the exact curve", "[v060][smoothing]")
{
    Rig r (EffectId::iikuu);
    const auto in = sine (48000.0, 1.0, 200.0, 0.3f);
    r.set ("iikuu.b3freq", 200.0f);
    r.set ("iikuu.b3gain", 9.0f);
    auto* on = r.p.getState().getParameter ("iikuu.b3on");
    const auto out = sweep (r, in, [&] (int pos) { on->setValueNotifyingHost ((pos / 4800) % 2 == 0 ? 1.0f : 0.0f); });
    CHECK (highDb (out, 48000.0, 4800) < -70.0);

    on->setValueNotifyingHost (1.0f);
    CHECK (rmsDb (r.run (in), 24000) - rmsDb (in, 24000) == Approx (9.0).margin (0.1));
}

//==============================================================================
namespace
{
    /** Magnitude (dB) of an impulse response at `hz`. */
    double responseAt (const juce::AudioBuffer<float>& ir, int ch, double hz, float impulse)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < ir.getNumSamples(); ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * hz * i / 48000.0;
            re += ir.getSample (ch, i) * std::cos (a);
            im -= ir.getSample (ch, i) * std::sin (a);
        }
        return 20.0 * std::log10 (std::sqrt (re * re + im * im) / impulse + 1.0e-9);
    }

    juce::AudioBuffer<float> impulse (int samples, float l, float r)
    {
        auto b = silence (samples);
        b.setSample (0, 0, l);
        b.setSample (1, 0, r);
        return b;
    }
} // namespace

TEST_CASE ("Focus: an effect that does nothing leaves the sound whole", "[v060][focus]")
{
    // Shhh! has no latency, Loyly has 1.5 ms: a misaligned rest would comb-filter the result.
    for (auto id : { EffectId::diiassari, EffectId::loyly })
    {
        Rig r (id);
        if (id == EffectId::loyly)
            for (auto* n : { "warmth", "grain", "autogain", "body", "age" })
                r.set (juce::String ("loyly.") + n, 0.0f);
        auto ir = [&r] { r.run (silence (9600)); return r.run (impulse (1 << 14, 0.1f, 0.05f)); };
        r.set (ParamIDs::focus, 1.0f);
        r.set (ParamIDs::focusLow, 300.0f);
        r.set (ParamIDs::focusHigh, 3000.0f);
        for (int part = 0; part < 3; ++part)
        {
            r.set (ParamIDs::focusPart, (float) part);
            const auto out = ir();
            for (double hz : { 50.0, 200.0, 300.0, 420.0, 1000.0, 2500.0, 3000.0, 4000.0, 12000.0 })
            {
                INFO ("part " << part << ", " << hz << " Hz");
                CHECK (responseAt (out, 0, hz, 0.1f) == Approx (0.0).margin (0.6));
            }
        }
    }
}

TEST_CASE ("Focus: only the chosen part changes", "[v060][focus]")
{
    // Input drives only the effect's part, so -24 dB there shows exactly what Focus picked.
    Rig r (EffectId::diiassari);
    r.set (ParamIDs::inGain, -24.0f);
    r.set (ParamIDs::focus, 1.0f);

    SECTION ("a frequency range")
    {
        r.set (ParamIDs::focusLow, 250.0f);
        r.set (ParamIDs::focusHigh, 4000.0f);
        r.run (silence (9600));
        const auto out = r.run (impulse (1 << 14, 0.1f, 0.1f));
        CHECK (responseAt (out, 0, 60.0, 0.1f) == Approx (0.0).margin (0.3));
        CHECK (responseAt (out, 0, 1000.0, 0.1f) < -18.0);
        CHECK (responseAt (out, 0, 16000.0, 0.1f) == Approx (0.0).margin (0.3));
    }
    SECTION ("the middle or the sides")
    {
        for (int part : { 1, 2 })
        {
            r.set (ParamIDs::focusPart, (float) part);
            r.run (silence (9600));
            const auto m = r.run (impulse (1 << 14, 0.1f, 0.1f));
            const auto s = r.run (impulse (1 << 14, 0.1f, -0.1f));
            CHECK (responseAt (m, 0, 1000.0, 0.1f) == Approx (part == 1 ? -24.0 : 0.0).margin (0.3));
            CHECK (responseAt (s, 1, 1000.0, 0.1f) == Approx (part == 2 ? -24.0 : 0.0).margin (0.3));
        }
    }
    SECTION ("the hits or the sustain")
    {
        // A click every half second over a steady tone: the click is the hit.
        auto in = sine (48000.0, 2.0, 220.0, 0.05f);
        for (int hit = 0; hit < 4; ++hit)
            for (int i = 0; i < 480; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    in.addSample (ch, 12000 + hit * 24000 + i, 0.7f * std::exp (-(float) i / 120.0f) * std::sin ((float) i * 0.1f));
        auto measure = [&in] (const juce::AudioBuffer<float>& o)
        {
            const float peak = o.getMagnitude (0, 36000 - 10, 500), tone = o.getMagnitude (0, 36000 - 2400, 2000);
            juce::ignoreUnused (in);
            return std::pair { juce::Decibels::gainToDecibels (peak), juce::Decibels::gainToDecibels (tone) };
        };
        const auto before = measure (in);
        r.set (ParamIDs::focusWhen, 1.0f);
        const auto onHits = measure (r.run (in));
        CHECK (onHits.first < before.first - 6.0f);
        CHECK (onHits.second == Approx (before.second).margin (0.5));
        r.set (ParamIDs::focusWhen, 2.0f);
        const auto onSustain = measure (r.run (in));
        CHECK (onSustain.first > before.first - 4.0f);
        CHECK (onSustain.second < before.second - 18.0f);
    }
    SECTION ("Listen plays exactly the effect's part")
    {
        r.set (ParamIDs::focusLow, 250.0f);
        r.set (ParamIDs::focusHigh, 4000.0f);
        r.set (ParamIDs::focusListen, 1.0f);
        r.run (silence (9600));
        const auto out = r.run (impulse (1 << 14, 0.1f, 0.1f));
        CHECK (responseAt (out, 0, 1000.0, 0.1f) == Approx (0.0).margin (0.6));
        CHECK (responseAt (out, 0, 60.0, 0.1f) < -40.0);
        CHECK (responseAt (out, 0, 15000.0, 0.1f) < -40.0);
    }
}

TEST_CASE ("Focus and Set Level leave Maisteri and Kuri-Kalle alone", "[v060][focus]")
{
    const auto in = noise (48000.0, 0.5, 0.2f, 8);
    for (auto id : { EffectId::masteri, EffectId::limitteri })
    {
        Rig a (id), b (id);
        b.set (ParamIDs::focus, 1.0f);
        b.set (ParamIDs::focusLow, 1000.0f);
        b.set (ParamIDs::trim, 12.0f);
        const auto x = a.run (in), y = b.run (in);
        float worst = 0.0f;
        for (int i = 0; i < in.getNumSamples(); ++i)
            worst = std::max (worst, std::abs (x.getSample (0, i) - y.getSample (0, i)));
        CHECK (worst < 1.0e-6f);
    }
}

TEST_CASE ("Set Level makes a compressor react the same to quiet and loud tracks", "[v060][setlevel]")
{
    float firstGr = 0.0f;
    for (float level : { -12.0f, -18.0f, -24.0f, -36.0f })
    {
        INFO (level << " dBFS RMS");
        Rig r (EffectId::presoori);
        r.set ("presoori.automakeup", 0.0f);
        r.set ("presoori.threshold", -24.0f);
        const auto in = noise (48000.0, 6.0, juce::Decibels::decibelsToGain (level) * std::sqrt (3.0f), 21);
        r.p.getSetLevel().start();
        r.run (in);
        r.p.serviceEffects();
        CHECK_FALSE (r.p.getSetLevel().isRunning());
        CHECK (r.get (ParamIDs::trim) == Approx (juce::jlimit (-24.0f, 24.0f, -18.0f - level)).margin (0.3));

        const auto out = r.run (in);
        const float gr = (float) (rmsDb (in, 48000) - rmsDb (out, 48000)); // the trim is taken back out
        if (firstGr <= 0.0f)
            firstGr = gr;
        CHECK (gr > 1.0f);
        CHECK (gr == Approx (firstGr).margin (1.0));
        CHECK (r.p.getUndo().canUndo() == (level < -20.0f || level > -16.0f));
    }

    // Silence never finishes, and never changes anything.
    Rig r (EffectId::presoori);
    r.p.getSetLevel().start();
    r.run (silence (48000 * 6));
    CHECK (r.p.getSetLevel().isRunning());
    CHECK (r.get (ParamIDs::trim) == Approx (0.0f).margin (0.01));
}

//==============================================================================
namespace
{
    std::vector<juce::String> namesOf (const std::vector<PresetManager::Entry>& all, const PresetFilter& f)
    {
        std::vector<juce::String> names;
        for (int i : f.apply (all))
            names.push_back (all[(size_t) i].name);
        return names;
    }
} // namespace

TEST_CASE ("Every factory preset has a purpose and a source, and Start Here comes first", "[v060][browser]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    for (const auto& info : getAllEffects())
    {
        const auto all = p.getPresets().getEntries (info.id);
        REQUIRE (all.front().kind == PresetManager::Entry::Kind::init);
        bool pastStart = false;
        for (size_t i = 1; i < all.size(); ++i)
        {
            const auto& e = all[i];
            if (e.kind != PresetManager::Entry::Kind::factory)
                continue;
            INFO (e.name);
            CHECK (e.purpose != PresetPurpose::none);
            CHECK (presetCategories().contains (e.source));
            CHECK (e.name.startsWith (e.source + ": "));
            CHECK_FALSE ((pastStart && e.isStartHere()));
            pastStart = pastStart || ! e.isStartHere();
        }
    }
}

TEST_CASE ("The preset browser finds presets by words, purpose, source and favourites", "[v060][browser]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    const auto dir = juce::File::createTempFile ("afaxbrowser");
    p.getPresets().setUserRoot (dir);
    auto entries = p.getPresets().getEntries (EffectId::riiverbi);

    PresetFilter f;
    CHECK (f.apply (entries).size() == entries.size());

    f.search = "hall  VOCAL"; // any order, any case
    const auto halls = namesOf (entries, f);
    REQUIRE_FALSE (halls.empty());
    for (const auto& n : halls)
        CHECK ((n.containsIgnoreCase ("hall") && n.containsIgnoreCase ("vocal")));

    f = {};
    f.source = "Drums";
    f.purpose = PresetPurpose::character;
    for (int i : f.apply (entries))
    {
        CHECK (entries[(size_t) i].source == "Drums");
        CHECK (entries[(size_t) i].purpose == PresetPurpose::character);
    }

    // Favourites live in one file, so another instance sees them.
    f = {};
    f.favouritesOnly = true;
    CHECK (f.apply (entries).empty());
    REQUIRE (p.getPresets().toggleFavourite (EffectId::riiverbi, entries[5]));
    AfaxProcessor other;
    other.getPresets().setUserRoot (dir);
    CHECK (namesOf (other.getPresets().getEntries (EffectId::riiverbi), f) == std::vector<juce::String> { entries[5].name });
    REQUIRE (other.getPresets().toggleFavourite (EffectId::riiverbi, entries[5]));
    CHECK (f.apply (p.getPresets().getEntries (EffectId::riiverbi)).empty());

    // Your own presets keep the tags you gave them, and still load without any.
    REQUIRE (p.getPresets().saveUser (EffectId::riiverbi, "My Cloud", PresetPurpose::transform, "Vocal"));
    REQUIRE (p.getPresets().saveUser (EffectId::riiverbi, "Untagged"));
    f = {};
    f.search = "cloud";
    f.purpose = PresetPurpose::transform;
    f.source = "Vocal";
    CHECK (namesOf (p.getPresets().getEntries (EffectId::riiverbi), f) == std::vector<juce::String> { "My Cloud" });
    f = {};
    f.search = "untagged";
    CHECK (namesOf (p.getPresets().getEntries (EffectId::riiverbi), f) == std::vector<juce::String> { "Untagged" });
    dir.deleteRecursively();
}

TEST_CASE ("Level Match runs while the preset browser is open, without touching its switch", "[v060][browser]")
{
    Rig r (EffectId::presoori);
    const auto in = noise (48000.0, 8.0, 0.1f, 3);
    r.set ("presoori.automakeup", 0.0f);
    r.set ("presoori.threshold", -40.0f);
    auto level = [&] { const auto out = r.run (in); return (float) (rmsDb (out, 48000 * 6) - rmsDb (in, 48000 * 6)); };
    const float plain = level();
    CHECK (plain < -3.0f);
    std::unique_ptr<juce::AudioProcessorEditor> editor (r.p.createEditor());
    auto* view = dynamic_cast<EditorView*> (editor->getChildComponent (0));
    REQUIRE (view != nullptr);
    view->showPresetBrowser (true);
    REQUIRE (view->getPresetBrowser() != nullptr);
    CHECK (view->getPresetBrowser()->getNumShown() > 30);
    CHECK (level() == Approx (0.0f).margin (0.5));
    CHECK (r.get (ParamIDs::gainMatch) < 0.5f);
    r.p.setNonRealtime (true); // a bounce with the list left open must not change level
    CHECK_FALSE (r.p.isLevelMatching());
    r.p.setNonRealtime (false);
    view->showPresetBrowser (false);
    CHECK_FALSE (r.p.isLevelMatching());
    CHECK (level() == Approx (plain).margin (0.3));
}
