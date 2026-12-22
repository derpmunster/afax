#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Monistaja — chorus with up to eight voices, plus models of classic hardware.

    Depth is the detune in cents, not the sweep in milliseconds: the sweep is worked out
    from the rate, so a faster Rate moves faster without also going further out of tune.
    Voices sit at golden-ratio phases, which stay evenly spread for any voice count, so
    voices can fade in and out without the others jumping.

    The models (appended to Style, so older saved styles keep their meaning):
    - Poly 60 I, II and I+II: the bucket-brigade chorus of an early-80s six-voice poly.
      One delay per side, the right side swept by the inverted triangle; rate and sweep
      are fixed like the original's buttons (I 0.513 Hz, II 0.863 Hz, both 9.75 Hz shallow),
      so Rate, Depth and Voices are not used.
    - Poly 8: a lush two-voice ensemble with a slow sweep plus a fast shimmer, in the spirit
      of the big eight-voice polys of the era. Rate and Depth work as usual.
    - Blue Pedal: a single-voice bucket-brigade guitar pedal, mono, dark and warm.
    - Double (v0.7.0): not a chorus but the same part sung or played again. Every voice is a pair of
      takes, one on each side, that come in late by their own amount and wander in time and
      pitch on their own: Timing sets how loosely, Depth how far out of tune, Rate how
      restlessly. The original stays alone in the middle, so the centre is as solid as before. */
class Chorus final : public EffectBase
{
public:
    Chorus() : EffectBase (EffectId::chorus) {}

    static constexpr int maxVoices = 8;
    static constexpr float maxCents = 50.0f;
    enum Style { modern, ensemble, dimension, tape, poly60I, poly60II, poly60Both, poly8, bluePedal, doubler };
    enum P { rate, depth, voices, width, level, style,
             delay, feedback, tone, lowCut, drift, warmth, sync, note, killDry,
             timing, // v0.7.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "rate", "Rate", 0.02f, 10.0f, 0.6f, Unit::Hz, true, 0.8f);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 35.0f, Unit::percent, true);
        addChoice (g, "voices", "Voices", { "1", "2", "3", "4", "5", "6", "7", "8" }, 3, true);
        addFloat (g, "width", "Width", 0.0f, 150.0f, 100.0f, Unit::percent, true);
        addFloat (g, "level", "Chorus Level", 0.0f, 100.0f, 60.0f, Unit::percent, true);
        addChoice (g, "style", "Style", { "Modern", "Ensemble", "Dimension", "Tape",
                                           "Poly 60 I", "Poly 60 II", "Poly 60 I+II", "Poly 8", "Blue Pedal", "Double" }, 0, true, 9);
        addFloat (g, "delay", "Delay", 2.0f, 30.0f, 10.0f, Unit::ms, false, 10.0f);
        addFloat (g, "feedback", "Feedback", -80.0f, 80.0f, 0.0f, Unit::percent, false);
        addFloat (g, "tone", "Tone", 1000.0f, 20000.0f, 12000.0f, Unit::Hz, false, 5000.0f);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 1000.0f, 120.0f, Unit::Hz, false, 150.0f);
        addFloat (g, "drift", "Drift", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        addFloat (g, "warmth", "Warmth", 0.0f, 100.0f, 10.0f, Unit::percent, false);
        addBool (g, "sync", "Sync", false, false);
        addChoice (g, "note", "Note", noteDivisionNames(), 14, false); // 1 bar
        addBool (g, "killdry", "Kill Dry", false, false);
        // v0.7.0 (appended).
        setVersionHint (3);
        addFloat (g, "timing", "Timing", 0.0f, 100.0f, 40.0f, Unit::percent, true);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        line.setMaxSamples ((int) std::ceil (0.095 * sr), 2);
        const float controlRate = (float) sr / controlStep;
        paramGlide = 1.0f - std::exp (-1.0f / (0.05f * controlRate));
        delayGlide = 1.0f - std::exp (-1.0f / (0.005f * controlRate));
    }

    void release() override { line.release(); }

    void reset() override
    {
        line.clear();
        hp.reset(); lp.reset(); sat.reset();
        phase = shimmerPhase = 0.0f;
        wander = {};
        for (int v = 0; v < maxVoices; ++v)
            wander[(size_t) v].reset ((float) v / maxVoices); // each voice wanders on its own
        takeClock = 0.0;
        fb = {};
        counter = 0;
        snap = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const int st = pi (style);

        hz = isPoly60 (st) ? poly60Rate (st)
           : pb (sync) ? (float) (c.bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate);
        const float styleTone = styleRollOff (st); // bucket-brigade and tape roll-off
        hp.setup (true, sr, p (lowCut), 2);
        lp.setup (false, sr, std::min (p (tone), styleTone), 2);
        const float drive = 1.0f + 3.0f * p (warmth) / 100.0f + (isBucketBrigade (st) ? 0.4f : 0.0f)
                          + (st == bluePedal ? 0.6f : 0.0f);
        const float fbAmt = p (feedback) / 100.0f;

        for (int i = 0; i < n; ++i)
        {
            if (counter == 0)
                updateVoices (st);
            counter = (counter + 1) % controlStep;

            const float in[2] { b.getReadPointer (0)[i], b.getReadPointer (nch - 1)[i] };
            float wet[2] {};
            for (auto& v : voice)
            {
                v.gain += v.gainStep;
                for (int ch = 0; ch < 2; ++ch)
                {
                    v.delay[ch] += v.delayStep[ch];
                    if (v.gain > 1.0e-4f)
                        wet[ch] += v.gain * line.read (ch, v.delay[ch]);
                }
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = hp.process (in[ch], ch) + std::tanh (fbAmt * fb[(size_t) ch]);
                line.push (ch, sat.process (x * drive, ch) / drive);
                fb[(size_t) ch] = wet[ch] * averageGain; // the average, so voices in step can't run away
                wet[ch] = lp.process (wet[ch] * powerGain, ch);
            }
            line.advance();

            if (st == dimension) // each side also gets the other one inverted: wide without obvious movement
            {
                const float l = (wet[0] - 0.5f * wet[1]) * 0.894f, r = (wet[1] - 0.5f * wet[0]) * 0.894f;
                wet[0] = l;
                wet[1] = r;
            }
            const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * widthNow;
            b.getWritePointer (0)[i] = in[0] * dryNow + (mid + side) * wetNow;
            if (nch > 1)
                b.getWritePointer (1)[i] = in[1] * dryNow + (mid - side) * wetNow;
        }
    }

    double getTailSeconds() const override { return 1.0; }

    juce::String getStatusText() const override
    {
        const int st = pi (style);
        if (isPoly60 (st))
            return juce::String (st == poly60I ? "Mode I" : (st == poly60II ? "Mode II" : "Mode I+II"))
                 + ", " + juce::String (poly60Rate (st), 2) + " Hz, fixed like the original";
        const int count = activeVoices (st);
        if (st == doubler)
            return juce::String (count) + (count == 1 ? " double" : " doubles") + " on each side, up to "
                 + juce::String (juce::roundToInt (p (delay) + takeSpreadMs * p (timing) / 100.0f)) + " ms late, within "
                 + juce::String (juce::roundToInt (maxCents * p (depth) / 100.0f)) + " cents";
        return juce::String (count) + (count == 1 ? " voice, " : " voices, ")
             + juce::String (juce::roundToInt (maxCents * p (depth) / 100.0f)) + " cents";
    }

    /** Voices in use, out of eight: the copies coming out of the machine. */
    float getGaugePosition() const override { return (float) activeVoices (pi (style)) / (float) maxVoices; }

private:
    static constexpr int controlStep = 16;
    static constexpr float maxSweepMs = 12.0f, takeSpreadMs = 28.0f;

    struct Voice
    {
        float gain = 0.0f, gainStep = 0.0f;
        float delay[2] {}, delayStep[2] {}; // samples
    };

    static bool isPoly60 (int st) noexcept { return st == poly60I || st == poly60II || st == poly60Both; }
    static bool isBucketBrigade (int st) noexcept { return st == ensemble || st == tape || isPoly60 (st) || st == poly8; }
    static float poly60Rate (int st) noexcept { return st == poly60I ? 0.513f : (st == poly60II ? 0.863f : 9.75f); }

    static float styleRollOff (int st) noexcept
    {
        switch (st)
        {
            case ensemble:   return 7500.0f;
            case tape:       return 9500.0f;
            case poly60I:
            case poly60II:
            case poly60Both: return 8000.0f;
            case poly8:      return 10000.0f;
            case bluePedal:  return 6500.0f;
            default:         return 20000.0f;
        }
    }

    int activeVoices (int st) const noexcept
    {
        if (isPoly60 (st) || st == bluePedal) return 1;
        if (st == poly8) return 2;
        return pi (voices) + 1;
    }

    static float triangle (float ph) noexcept
    {
        ph -= std::floor (ph);
        return 1.0f - 4.0f * std::abs (ph - 0.5f);
    }

    /** Every 16 samples: where each voice should be next; process() ramps there. */
    void updateVoices (int st) noexcept
    {
        const float glide = snap ? 1.0f : paramGlide;
        auto follow = [glide] (float& v, float target) { v += glide * (target - v); };
        const float lvl = p (level) / 100.0f;
        const bool noDry = pb (killDry);
        follow (wetNow, noDry ? lvl : lvl / std::sqrt (1.0f + lvl * lvl)); // same loudness at any level
        follow (dryNow, noDry ? 0.0f : 1.0f / std::sqrt (1.0f + lvl * lvl));
        follow (widthNow, p (width) / 100.0f);
        follow (baseMs, p (delay));
        follow (centsNow, maxCents * p (depth) / 100.0f);

        // A sine sweep of A seconds at f Hz shifts the pitch by up to 2·pi·f·A, a triangle by 4·f·A.
        const float shift = std::exp2 (centsNow / 1200.0f) - 1.0f;
        const float f = std::max (0.01f, hz);
        const float sineMs = std::min (maxSweepMs, 1000.0f * shift / (dsp::twoPi * f));
        const float triMs = std::min (maxSweepMs, 1000.0f * shift / (4.0f * f));
        const float shimmerHz = std::min (7.0f, f * 6.0f);
        const float shimmerMs = std::min (maxSweepMs, 1000.0f * shift / (dsp::twoPi * shimmerHz));

        phase += f * (float) controlStep / (float) sr;
        phase -= std::floor (phase);
        shimmerPhase += shimmerHz * (float) controlStep / (float) sr;
        shimmerPhase -= std::floor (shimmerPhase);
        takeClock += (double) f * controlStep / sr;
        follow (looseNow, p (timing) / 100.0f);
        // A random walk that covers A ms between steps shifts the pitch by at most 1.5·2A·f.
        const float takeMs = std::min (maxSweepMs, 1000.0f * shift / (3.0f * f));

        const float driftMs = p (drift) / 100.0f * (st == tape ? 2.5f : 1.2f);
        const float controlRate = (float) sr / controlStep;
        const int active = activeVoices (st);
        float sum = 0.0f, power = 0.0f;

        for (int k = 0; k < maxVoices; ++k)
        {
            auto& v = voice[(size_t) k];
            const float targetGain = v.gain + glide * ((k < active ? 1.0f : 0.0f) - v.gain);
            v.gainStep = (targetGain - v.gain) / controlStep;
            sum += targetGain;
            power += targetGain * targetGain;

            const float spread = 0.6180340f * (float) k;
            const float random = wander[(size_t) k].process (controlRate, (st == tape ? 0.9f : 0.3f) + 0.05f * (float) k, dsp::Lfo::Shape::random);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float sideOffset = st == bluePedal ? 0.0f                                  // a mono pedal
                                       : (st == dimension || isPoly60 (st)) ? 0.5f : 0.25f;      // inverted or quadrature
                const float ph = phase + spread + (ch == 1 ? sideOffset : 0.0f);
                float sweep = 0.0f, reach = sineMs;
                float centre = 0.0f;
                switch (st)
                {
                    case ensemble:
                        sweep = 0.75f * sineMs * std::sin (dsp::twoPi * ph)
                                + 0.25f * shimmerMs * std::sin (dsp::twoPi * (shimmerPhase + spread + 0.33f * (float) ch));
                        break;
                    case poly8:
                        sweep = 0.85f * sineMs * std::sin (dsp::twoPi * ph)
                                + 0.15f * shimmerMs * std::sin (dsp::twoPi * (shimmerPhase + spread + 0.25f * (float) ch));
                        break;
                    case dimension:
                    case bluePedal: sweep = triMs * triangle (ph); reach = triMs; break;
                    case poly60I:
                    case poly60II:   // the original sweeps its delay between 1.66 and 5.35 ms
                        sweep = 1.845f * triangle (ph); reach = 1.845f; centre = 3.505f; break;
                    case poly60Both: // both buttons: a fast, shallow wobble between 3.3 and 3.7 ms
                        sweep = 0.2f * std::sin (dsp::twoPi * ph); reach = 0.2f; centre = 3.5f; break;
                    case doubler:
                    {
                        // Each take has its own lateness, and two walks: a quick one for pitch, a slow one for timing.
                        const int take = 2 * k + ch;
                        const double own = 977.0 * take;
                        const float late = 0.61803399f * (float) take + 0.2f;
                        sweep = takeMs * dsp::driftAt (own + takeClock) + 2.0f * looseNow * dsp::driftAt (own + 500.0 + 0.23 * takeClock)
                                + looseNow * (2.0f + (takeSpreadMs - 2.0f) * (late - std::floor (late)));
                        reach = takeMs + 2.0f * looseNow;
                        break;
                    }
                    default:        sweep = sineMs * std::sin (dsp::twoPi * ph); break;
                }
                if (centre <= 0.0f)
                    centre = std::max (baseMs * (1.0f + 0.07f * (float) k), reach + driftMs + 1.0f);
                else
                    centre = std::max (centre, reach + driftMs + 0.25f);
                const float target = 0.001f * (float) sr * (centre + sweep + driftMs * random);
                auto& s = smoothed[(size_t) k][(size_t) ch];
                s += (snap ? 1.0f : delayGlide) * (target - s);
                if (snap)
                    v.delay[ch] = s;
                v.delayStep[ch] = (s - v.delay[ch]) / controlStep;
            }
            if (snap)
            {
                v.gain = targetGain;
                v.gainStep = 0.0f;
            }
        }
        averageGain = 1.0f / std::max (1.0f, sum);
        powerGain = 1.0f / std::sqrt (std::max (1.0f, power));
        snap = false;
    }

    double sr = 44100.0;
    dsp::DelayLine line;
    dsp::CutFilter hp, lp;
    dsp::Adaa<dsp::shapers::Tanh> sat;
    std::array<Voice, maxVoices> voice;
    std::array<std::array<float, 2>, maxVoices> smoothed {};
    std::array<dsp::Lfo, maxVoices> wander;
    std::array<float, 2> fb {};
    float phase = 0.0f, shimmerPhase = 0.0f, hz = 0.6f;
    float wetNow = 0.0f, dryNow = 1.0f, widthNow = 1.0f, baseMs = 10.0f, centsNow = 0.0f;
    double takeClock = 0.0;
    float looseNow = 0.0f;
    float averageGain = 1.0f, powerGain = 1.0f, paramGlide = 1.0f, delayGlide = 1.0f;
    int counter = 0;
    bool snap = true;
};

} // namespace afax
