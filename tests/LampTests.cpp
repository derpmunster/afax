// Piu-Pau's Lamp style and Vibrato (D150).
#include "TestRig.h"
#include "effects/Flainsari.h"
#include <complex>

using namespace afax;
using namespace afax::test;

namespace
{
    const juce::String k ("feisseri.");
    const Feisseri& phaserOf (Rig& r) { return static_cast<const Feisseri&> (r.p.getEffectHost().get ((int) EffectId::feisseri)); }

    /** Lamp on its own: no feedback, both sides together, no Auto Gain. */
    void useLamp (Rig& r, float depth, float hz)
    {
        for (const auto& [name, value] : { std::pair { "style", (float) Feisseri::lamp }, { "feedback", 0.0f }, { "stereo", 0.0f }, { "autogain", 0.0f }, { "depth", depth }, { "rate", hz } })
            r.set (k + name, value);
        r.run (silence (48000));
    }

    /** What a quiet click says about a few frequencies, in dB. */
    std::vector<double> heard (Rig& r, const std::vector<double>& frequencies)
    {
        auto click = silence (24000);
        for (int ch = 0; ch < 2; ++ch)
            click.setSample (ch, 0, 0.01f);
        const auto out = r.run (click);
        std::vector<double> db;
        for (double hz : frequencies)
        {
            std::complex<double> sum = 0.0;
            for (int i = 0; i < out.getNumSamples(); ++i)
                sum += (double) out.getSample (0, i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / 48000.0);
            db.push_back (20.0 * std::log10 (std::abs (sum) / 0.01 + 1.0e-9));
        }
        return db;
    }

    juce::AudioBuffer<float> sine (double seconds, double hz, float level)
    {
        auto b = silence ((int) (seconds * 48000));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, level * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0));
        return b;
    }

    /** How sharply the wave bends at its sharpest: a click is a corner. */
    float roughness (const juce::AudioBuffer<float>& b)
    {
        float most = 0.0f;
        for (int i = 2; i < b.getNumSamples(); ++i)
            most = std::max (most, std::abs (b.getSample (0, i) - 2.0f * b.getSample (0, i - 1) + b.getSample (0, i - 2)));
        return most;
    }
} // namespace

TEST_CASE ("Lamp: the stages are where the capacitors put them", "[lamp][phaser]")
{
    Rig r (EffectId::feisseri);
    useLamp (r, 0.0f, 1.0f);
    const std::vector<double> frequencies { 40, 90, 150, 220, 400, 700, 1100, 1500, 2500, 5000 };
    const auto chorus = heard (r, frequencies);
    r.set (k + "vibrato", 1.0f);
    r.run (silence (9600));
    const auto alone = heard (r, frequencies);

    // The circuit on paper, with the bulb at half strength.
    const double carriers = 0.45 * std::sqrt (0.45), ohms = 4700.0 + 12000.0 / carriers;
    const double farads[] { 15e-9, 220e-9, 470e-12, 4.7e-9 }, low[] { 1.01, 0.98, 0.97, 0.95 }, high[] { 1.11, 1.09, 1.10, 1.09 }, coupling = 1e-6;
    for (size_t f = 0; f < frequencies.size(); ++f)
    {
        const std::complex<double> jw (0.0, juce::MathConstants<double>::twoPi * frequencies[f]);
        std::complex<double> all = 1.0;
        for (int s = 0; s < 4; ++s)
        {
            const double both = coupling + farads[s], corner = both / (ohms * coupling * farads[s]);
            all *= low[s] * (coupling / both) * corner / (corner + jw) - high[s] * (farads[s] / both * corner + jw) / (corner + jw);
        }
        INFO (frequencies[f] << " Hz");
        CHECK (std::abs (alone[f] - 20.0 * std::log10 (std::abs (all))) < 0.3);
        if (const double mixed = 20.0 * std::log10 (0.5 * std::abs (1.0 + all)); mixed > -12.0)
            CHECK (std::abs (chorus[f] - mixed) < 0.5);
    }
}

TEST_CASE ("Lamp: the picture is what it does", "[lamp][look][phaser]")
{
    Rig r (EffectId::feisseri);
    useLamp (r, 40.0f, 0.02f);
    std::vector<double> frequencies;
    for (double hz = 60.0; hz < 8000.0; hz *= 1.15)
        frequencies.push_back (hz);
    for (float feedback : { 0.0f, 70.0f, -70.0f })
        for (float vibrato : { 0.0f, 1.0f })
        {
            r.set (k + "feedback", feedback);
            r.set (k + "vibrato", vibrato);
            r.run (silence (2 * 48000));
            std::vector<double> before;
            for (double hz : frequencies)
                before.push_back (phaserOf (r).responseNow ((float) hz));
            const auto sound = heard (r, frequencies);
            for (size_t f = 0; f < frequencies.size(); ++f)
            {
                const double after = phaserOf (r).responseNow ((float) frequencies[f]);
                INFO ("feedback " << feedback << ", vibrato " << vibrato << ", " << frequencies[f] << " Hz: " << before[f] << " / " << after << ", heard " << sound[f]);
                if (std::max (sound[f], std::max (before[f], after)) > -15.0)
                    CHECK (std::min (std::abs (before[f] - sound[f]), std::abs (after - sound[f])) < 1.5);
            }
        }
}

TEST_CASE ("Lamp: the bulb lights up faster than it goes out, and can't keep up when it is fast", "[lamp][phaser]")
{
    auto sweep = [] (double hz)
    {
        dsp::Lamp bulbs;
        bulbs.settle();
        int up = 0, all = 0;
        double last = 0.0, least = 1.0e9, most = -1.0e9;
        for (int i = 0; i < 4 * 6000; ++i) // eight samples at a time, as in the effect
        {
            bulbs.step ((float) std::sin (juce::MathConstants<double>::twoPi * hz * i / 6000.0), 1.0f, (float) hz, 1.0f / 6000.0f);
            const double octave = std::log2 (bulbs.conductance().first());
            if (i >= 2 * 6000)
            {
                up += octave > last ? 1 : 0;
                ++all;
                least = std::min (least, octave);
                most = std::max (most, octave);
            }
            last = octave;
        }
        return std::pair { (double) up / all, most - least };
    };
    const auto slow = sweep (1.0), fast = sweep (8.0);
    INFO ("going up for " << slow.first << " of a turn at 1 Hz, " << fast.first << " at 8 Hz; reach " << slow.second << " and " << fast.second << " octaves");
    CHECK (slow.first < 0.45);
    CHECK (fast.first < 0.45);
    CHECK (slow.second > 3.0);
    CHECK (fast.second < 0.7 * slow.second);
}

TEST_CASE ("Vibrato leaves the pitch wobble and takes the notches away, in every style", "[lamp][phaser]")
{
    for (int style : { (int) Feisseri::vintage, (int) Feisseri::modern, (int) Feisseri::lamp })
    {
        auto range = [style] (float vibrato)
        {
            Rig r (EffectId::feisseri);
            useLamp (r, 80.0f, 1.0f);
            r.set (k + "style", (float) style);
            r.set (k + "vibrato", vibrato);
            r.run (silence (24000));
            const auto out = r.run (sine (3.0, 900.0, 0.05f));
            double least = 100.0, most = -100.0;
            for (int i = 24000; i + 480 <= out.getNumSamples(); i += 480)
            {
                const double db = juce::Decibels::gainToDecibels ((double) out.getRMSLevel (0, i, 480), -100.0);
                least = std::min (least, db);
                most = std::max (most, db);
            }
            return most - least;
        };
        const double with = range (1.0f), without = range (0.0f);
        INFO ("style " << style << ": " << with << " dB up and down, with the dry sound " << without << " dB");
        CHECK (with < 4.5);
        CHECK (without > 12.0);
    }
}

TEST_CASE ("Lamp stays in bounds with everything turned up", "[lamp][phaser]")
{
    juce::Random random (150);
    auto loud = silence (4 * 48000);
    for (int i = 0; i < loud.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            loud.setSample (ch, i, random.nextFloat() * 2.0f - 1.0f);
    for (float feedback : { 95.0f, -95.0f })
        for (float centre : { 100.0f, 5000.0f })
        {
            Rig r (EffectId::feisseri);
            useLamp (r, 100.0f, 10.0f);
            r.set (k + "feedback", feedback);
            r.set (k + "centre", centre);
            r.set (k + "follow", 100.0f);
            INFO ("feedback " << feedback << ", center " << centre);
            CHECK (r.run (loud).getMagnitude (0, loud.getNumSamples()) < 3.0f);
            r.run (silence (3 * 48000));
            CHECK (r.run (silence (9600)).getMagnitude (0, 9600) < 1.0e-4f); // and it doesn't sing by itself
        }
}

TEST_CASE ("Changing to Lamp and back, and Vibrato, don't click", "[lamp][phaser]")
{
    const auto tone = sine (0.5, 220.0, 0.3f);
    for (int other : { (int) Feisseri::vintage, (int) Feisseri::endless })
        for (float sharp : { 0.0f, 50.0f })
        {
            Rig r (EffectId::feisseri);
            useLamp (r, 40.0f, 0.3f);
            r.set (k + "style", (float) other);
            r.set (k + "sharp", sharp);
            r.run (tone);
            const float usual = roughness (r.run (tone));
            for (const auto& [name, value] : { std::pair { "style", (float) Feisseri::lamp }, { "vibrato", 1.0f }, { "style", (float) other }, { "vibrato", 0.0f }, { "style", (float) Feisseri::lamp }, { "style", (float) other } })
            {
                r.set (k + name, value);
                INFO ("from style " << other << ", sharp " << sharp << ": " << name << " to " << value);
                CHECK (roughness (r.run (tone)) < 3.0f * usual + 0.001f);
                r.run (tone);
            }
        }
}

TEST_CASE ("Lamp puts Stages and Sharp aside, and nothing else", "[lamp][phaser]")
{
    Rig r (EffectId::feisseri);
    for (int style : { (int) Feisseri::vintage, (int) Feisseri::modern, (int) Feisseri::endless, (int) Feisseri::lamp })
    {
        r.set (k + "style", (float) style);
        for (int i = 0; i < Feisseri::numParams; ++i)
            CHECK (phaserOf (r).usesControl (i) == (style != Feisseri::lamp || (i != Feisseri::stages && i != Feisseri::sharp)));
    }
}

TEST_CASE ("Automation of Piu-Pau's Style from before Lamp stays where it was", "[lamp][phaser]")
{
    Rig r (EffectId::feisseri);
    auto* style = r.p.getState().getParameter (k + "style");
    for (const auto& [position, choice] : { std::pair { 0.0f, 0 }, { 0.5f, 1 }, { 1.0f, 2 }, { 0.75f, 3 } })
    {
        CHECK (juce::roundToInt (style->convertFrom0to1 (position)) == choice);
        CHECK (style->convertTo0to1 ((float) choice) == position);
    }
}
