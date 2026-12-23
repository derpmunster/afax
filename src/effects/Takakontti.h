#pragma once

#include "EffectBase.h"
#include "dsp/Space.h"

namespace afax
{

/** Takakontti: more bass with three knobs.

    Boost lifts the lows around Frequency. Presence adds overtones of the bass note, which small speakers
    can play and from which the ear puts the note back together. Even Out makes the notes that the song, the
    instrument or the room left weaker as loud as the others, by turning the lift itself up and down.

    The overtones come from polynomials (Chebyshev's) of the lows alone, divided by their own level first. So a
    quiet note gets the same colour as a loud one, and there is nothing above the fourth overtone that
    could fold back: no oversampling, and no latency. */
class Takakontti final : public EffectBase
{
public:
    Takakontti() : EffectBase (EffectId::takakontti) {}

    enum P { boost, presence, frequency, evenOut, level, original, monoBass, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (5); // v1.0.0
        setGroup ("Bass");
        addFloat (g, "boost", "Boost", 0.0f, 15.0f, 5.0f, Unit::dB, true);
        addFloat (g, "presence", "Presence", 0.0f, 100.0f, 25.0f, Unit::percent, true);
        addFloat (g, "frequency", "Frequency", 30.0f, 160.0f, 65.0f, Unit::Hz, true, 70.0f);
        addFloat (g, "even", "Even Out", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
        setGroup ("Clean up");
        addBool (g, "original", "Original Bass", true, false);
        addBool (g, "monobass", "Mono Bass", false, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        for (auto* glide : { &presenceNow, &cutNow, &monoNow })
            glide->prepare (sr, 20.0f);
        liftNow.prepare (sr, 15.0f);
        evenNow.prepare (sr, 15.0f);
        overtoneLevel.setup (sr, 0.0f, 80.0f);
        reset();
    }

    void reset() override
    {
        body.reset();
        source.reset();
        overtones.reset();
        ceiling.reset();
        cut.reset();
        sides.reset();
        overtoneLevel.reset();
        loud = {};
        outLevel.reset();
        hz = 0.0f; // the knobs' places are taken over without a glide
        strength = usualDb = heardFor = 0.0f;
        liftDb.store (0.0f);
        bassDb.store (-100.0f);
        overtonesDb.store (-100.0f);
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;
        float* data[2] { b.getWritePointer (0), b.getWritePointer (nch - 1) };
        const float lift = p (boost), wanted = p (frequency), even = p (evenOut) / 100.0f;
        const float overtoneGain = 1.5f * juce::square (p (presence) / 100.0f);
        const float cutTo = pb (original) ? 0.0f : 1.0f, monoTo = nch == 2 && pb (monoBass) ? 1.0f : 0.0f;

        if (hz <= 0.0f)
        {
            tune (wanted);
            liftNow.snap (dsp::dbToGain (lift));
            evenNow.snap (1.0f);
            presenceNow.snap (overtoneGain);
            cutNow.snap (cutTo);
            monoNow.snap (monoTo);
        }

        const float fall = dsp::msToCoeff (120.0f, sr), ring = dsp::msToCoeff (50.0f, sr);
        float highestBass = 0.0f, highestOvertones = 0.0f;
        for (int start = 0; start < n; start += piece)
        {
            const int end = std::min (n, start + piece);
            if (std::abs (wanted - hz) > 0.01f)
                tune (hz * std::pow (wanted / hz, 1.0f - std::exp (-(float) (end - start) / (0.02f * (float) sr))));
            const float evenTo = dsp::dbToGain (even * weakness (end - start));
            const float liftTo = dsp::dbToGain (lift);

            for (int i = start; i < end; ++i)
            {
                const float evened = evenNow.next (evenTo);
                const float added = liftNow.next (liftTo) * evened - 1.0f;
                const float colour = presenceNow.next (overtoneGain) * evened;
                const float cutBy = cutNow.next (cutTo), monoBy = monoNow.next (monoTo);

                if (nch == 2)
                {
                    // Always listening, so that switching it on has nothing to settle.
                    const float side = 0.5f * (data[0][i] - data[1][i]);
                    const float away = monoBy * (side - sides.process (side, 0));
                    data[0][i] -= away;
                    data[1][i] += away;
                }

                float strongest = 0.0f, bass = 0.0f, over = 0.0f;
                for (int ch = 0; ch < nch; ++ch)
                {
                    const float x = data[ch][i];
                    const float low = body.process (x, ch);
                    strongest = std::max (strongest, std::abs (low));

                    const float s = source.process (x, ch);
                    auto& peak = loud[(size_t) ch];
                    peak = std::max ({ std::abs (s), ring * peak, 1.0e-6f });
                    const float u = s / peak, u2 = u * u; // -1 to 1, however loud the note is
                    const float second = 2.0f * u2 - 1.0f, third = u * (4.0f * u2 - 3.0f), fourth = 8.0f * u2 * (u2 - 1.0f) + 1.0f;
                    const float extra = colour * ceiling.process (overtones.process (peak * (0.6f * second + 0.6f * third + 0.35f * fourth), ch), ch);

                    const float lifted = x + added * low;
                    data[ch][i] = lifted + cutBy * (cut.process (lifted, ch) - lifted) + extra;
                    bass = std::max (bass, std::abs (low * (1.0f + added)));
                    over = std::max (over, std::abs (extra));
                }
                strength = std::max (strongest, fall * strength);
                highestBass = std::max (highestBass, bass);
                highestOvertones = std::max (highestOvertones, overtoneLevel.process (over, 0));
            }
        }
        outLevel.apply (b, n, nch, p (level));

        // For the window: a reading that rises at once and falls like a meter.
        const float down = 60.0f * (float) n / (float) sr;
        bassDb.store (std::max (dsp::gainToDb (highestBass), bassDb.load() - down));
        overtonesDb.store (std::max (dsp::gainToDb (highestOvertones), overtonesDb.load() - down));
        liftDb.store (dsp::gainToDb (liftNow.now * evenNow.now));
    }

    double getTailSeconds() const override { return 0.3; }

    /** What Boost and Even Out do together right now at Frequency, in dB. Any thread. */
    float getLiftDb() const noexcept { return liftDb.load(); }
    /** The level of the lifted lows and of the added overtones, before Level, in dB below full scale. Any thread. */
    float getBassDb() const noexcept { return bassDb.load(); }
    float getOvertonesDb() const noexcept { return overtonesDb.load(); }

    /** The shape of a lift by `db` around `centre`, at another frequency. */
    static float liftAt (float freq, float centre, float db) noexcept
    {
        const float w = freq / centre;
        const std::complex<float> band = std::complex<float> (0.0f, w / width) / std::complex<float> (1.0f - w * w, w / width);
        return dsp::gainToDb (std::abs (1.0f + (dsp::dbToGain (db) - 1.0f) * band));
    }

    juce::String getStatusText() const override
    {
        const float lift = getLiftDb(), hzNow = p (frequency);
        juce::String text ((lift >= 0.05f ? "+" : "") + format (lift, Unit::dB) + " at " + fixed (hzNow, 0) + " Hz");
        if (p (presence) >= 0.5f)
            text << ", overtones up to " << fixed (4.0f * hzNow, 0) << " Hz";
        if (! pb (original))
            text << ", no original bass";
        return text;
    }

private:
    static constexpr int piece = 16;      // samples between two looks at the controls
    static constexpr float width = 0.75f; // Q of the lift: about two octaves

    void tune (float to) noexcept
    {
        hz = to;
        body.setup (dsp::Svf::Type::bandPass, sr, hz, width);
        source.setup (false, sr, 1.5f * hz, 4);
        overtones.setup (true, sr, 1.5f * hz, 4);
        ceiling.setup (dsp::Svf::Type::lowPass, sr, 9.0f * hz, 0.7071f);
        cut.setup (true, sr, 1.4f * hz, 4);
        sides.setup (dsp::Svf::Type::highPass, sr, 1.6f * hz, 0.7071f);
    }

    /** How far the lows are below their usual level right now, in dB. The usual level is an average over
        the last few seconds of playing; pauses and the ends of notes don't count. */
    float weakness (int samples) noexcept
    {
        const float now = dsp::gainToDb (strength);
        if (now < -60.0f)
            return 0.0f;
        const float seconds = (float) samples / (float) sr;
        if (heardFor <= 0.0f)
            usualDb = now;
        if (now > usualDb - 20.0f || heardFor < 0.3f)
        {
            heardFor += seconds;
            usualDb += (1.0f - std::exp (-seconds / juce::jlimit (0.02f, 2.5f, heardFor))) * (now - usualDb);
        }
        else
            usualDb -= 3.0f * seconds; // the song has got quieter for good
        return juce::jlimit (-9.0f, 9.0f, usualDb - now);
    }

    double sr = 48000.0;
    float hz = 0.0f;
    dsp::Svf body, ceiling, sides;
    dsp::CutFilter source, overtones, cut;
    dsp::EnvelopeFollower overtoneLevel;
    std::array<float, 2> loud {};
    dsp::Glide liftNow, evenNow, presenceNow, cutNow, monoNow;
    float strength = 0.0f, usualDb = 0.0f, heardFor = 0.0f;
    dsp::OutLevel outLevel;
    std::atomic<float> liftDb { 0.0f }, bassDb { -100.0f }, overtonesDb { -100.0f };
};

} // namespace afax
