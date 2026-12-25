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
    static constexpr float maxCents = 50.0f, maxSweepMs = 12.0f, takeSpreadMs = 28.0f;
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

    /** How the voices' delays move: how far and how fast from the controls, and where they are now.
        The sound and its picture both come from here. Drift is on top, for the sound only. */
    struct Sweep
    {
        int style = modern;
        float hz = 0.6f, shimmerHz = 3.6f;
        float sineMs = 0.0f, triMs = 0.0f, shimmerMs = 0.0f, takeMs = 0.0f, loose = 0.0f;
        float phase = 0.0f, shimmerPhase = 0.0f;
        double takeClock = 0.0;

        void setReach (float cents) noexcept
        {
            // A sine sweep of A seconds at f Hz shifts the pitch by up to 2·pi·f·A, a triangle by 4·f·A.
            const float shift = std::exp2 (cents / 1200.0f) - 1.0f;
            sineMs = std::min (maxSweepMs, 1000.0f * shift / (dsp::twoPi * hz));
            triMs = std::min (maxSweepMs, 1000.0f * shift / (4.0f * hz));
            shimmerHz = std::min (7.0f, hz * 6.0f);
            shimmerMs = std::min (maxSweepMs, 1000.0f * shift / (dsp::twoPi * shimmerHz));
            // A random walk that covers A ms between steps shifts the pitch by at most 1.5·2A·f.
            takeMs = std::min (maxSweepMs, 1000.0f * shift / (3.0f * hz));
        }

        void advance (double seconds) noexcept
        {
            phase += (float) (hz * seconds);
            shimmerPhase += (float) (shimmerHz * seconds);
            takeClock += hz * seconds;
        }

        /** How far voice `k` is from its own middle on side `ch`, in ms. Later is flatter. */
        float at (int k, int ch) const noexcept
        {
            const float spread = 0.6180340f * (float) k;
            const float sideOffset = style == bluePedal ? 0.0f                                      // a mono pedal
                                   : (style == dimension || isPoly60 (style)) ? 0.5f : 0.25f;       // inverted or quadrature
            const float ph = phase + spread + (ch == 1 ? sideOffset : 0.0f);
            switch (style)
            {
                case ensemble:
                    return 0.75f * sineMs * std::sin (dsp::twoPi * ph)
                           + 0.25f * shimmerMs * std::sin (dsp::twoPi * (shimmerPhase + spread + 0.33f * (float) ch));
                case poly8:
                    return 0.85f * sineMs * std::sin (dsp::twoPi * ph)
                           + 0.15f * shimmerMs * std::sin (dsp::twoPi * (shimmerPhase + spread + 0.25f * (float) ch));
                case dimension:
                case bluePedal:  return triMs * triangle (ph);
                case poly60I:
                case poly60II:   return poly60Ms * triangle (ph);
                case poly60Both: return poly60BothMs * std::sin (dsp::twoPi * ph);
                case doubler:
                {
                    // Each take has its own lateness, and two walks: a quick one for pitch, a slow one for timing.
                    // They turn at different times, or all takes would be in tune at the same moments.
                    const int take = 2 * k + ch;
                    const float late = 0.61803399f * (float) take + 0.2f;
                    const double own = 977.0 * take + late;
                    return takeMs * dsp::driftAt (own + takeClock) + 2.0f * loose * dsp::driftAt (own + 500.0 + 0.23 * takeClock)
                           + loose * (2.0f + (takeSpreadMs - 2.0f) * (late - std::floor (late)));
                }
                default:         return sineMs * std::sin (dsp::twoPi * ph);
            }
        }

        /** The furthest `at` goes to the early side. */
        float reachMs() const noexcept
        {
            switch (style)
            {
                case dimension:
                case bluePedal:  return triMs;
                case poly60I:
                case poly60II:   return poly60Ms;
                case poly60Both: return poly60BothMs;
                case doubler:    return takeMs + 2.0f * loose;
                default:         return sineMs;
            }
        }

        /** The most a voice gets out of tune, in cents. */
        float mostCents() const noexcept
        {
            const float sine = dsp::twoPi * hz, shimmer = dsp::twoPi * shimmerHz, triangular = 4.0f * hz, walk = 3.0f * hz;
            float msPerSecond = sine * sineMs;
            switch (style)
            {
                case ensemble:   msPerSecond = 0.75f * sine * sineMs + 0.25f * shimmer * shimmerMs; break;
                case poly8:      msPerSecond = 0.85f * sine * sineMs + 0.15f * shimmer * shimmerMs; break;
                case dimension:
                case bluePedal:  msPerSecond = triangular * triMs; break;
                case poly60I:
                case poly60II:   msPerSecond = triangular * poly60Ms; break;
                case poly60Both: msPerSecond = sine * poly60BothMs; break;
                case doubler:    msPerSecond = walk * (takeMs + 0.23f * 2.0f * loose); break;
                default:         break;
            }
            return 1200.0f * std::log2 (1.0f + 0.001f * msPerSecond);
        }

        // The originals sweep between 1.66 and 5.35 ms; with both buttons in, a fast, shallow wobble between 3.3 and 3.7 ms.
        static constexpr float poly60Ms = 1.845f, poly60BothMs = 0.2f;
    };

    /** The sweep at this moment, for the picture. */
    Sweep getSweep() const
    {
        Sweep s;
        s.style = pi (style);
        s.hz = isPoly60 (s.style) ? poly60Rate (s.style) : shownHz.load (std::memory_order_relaxed);
        s.setReach (maxCents * p (depth) / 100.0f);
        s.loose = p (timing) / 100.0f;
        s.phase = shownPhase.load (std::memory_order_relaxed);
        s.shimmerPhase = shownShimmer.load (std::memory_order_relaxed);
        s.takeClock = shownClock.load (std::memory_order_relaxed);
        return s;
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
        sweep.phase = sweep.shimmerPhase = 0.0f;
        wander = {};
        for (int v = 0; v < maxVoices; ++v)
            wander[(size_t) v].reset ((float) v / maxVoices); // each voice wanders on its own
        sweep.takeClock = 0.0;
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

        sweep.style = st;
        sweep.hz = isPoly60 (st) ? poly60Rate (st)
                 : std::max (0.01f, pb (sync) ? (float) (c.bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate));
        const float styleTone = styleRollOff (st); // bucket-brigade and tape roll-off
        hp.setup (true, sr, p (lowCut), 2);
        lp.setup (false, sr, std::min (p (tone), styleTone), 2);
        const float drive = 1.0f + 3.0f * p (warmth) / 100.0f + (isBucketBrigade (st) ? 0.4f : 0.0f)
                          + (st == bluePedal ? 0.6f : 0.0f);
        const float fbAmt = p (feedback) / 100.0f; // below 0 it goes round upside down
        const bool ringing = std::abs (fbAmt) > 0.0f;

        const float *left = b.getReadPointer (0), *right = b.getReadPointer (nch - 1);
        const dsp::LeftRight out (b, nch);
        dsp::CutFilter::Both high (hp), low (lp);
        Four back (fb[0], fb[1]);
        for (int start = 0, m = 0; start < n; start += m)
        {
            if (counter == 0)
                updateVoices (st);
            m = std::min (n - start, controlStep - counter);
            counter = (counter + m) % controlStep;

            for (int i = start; i < start + m; ++i)
            {
                Four wet;
                for (auto& v : choir)
                {
                    v.goOn();
                    if (! v.heard)
                        continue;
                    const Four gain = choose (v.gain > 1.0e-4f, v.gain, 0.0f);
                    Four one = gain * line.readFour (0, v.delay[0]), two = gain * line.readFour (1, v.delay[1]), three, four;
                    transpose (one, two, three, four); // from four voices on each side to one voice each, left and right
                    wet = wet + one + two + three + four;
                }

                const Four in (left[i], right[i]);
                const Four x = high.process (in) + (ringing ? tanhOf (fbAmt * back) : Four (0.0f));
                float l, r;
                (sat.process (x * drive) / drive).store (l, r);
                line.push (0, l);
                line.push (1, r);
                line.advance();
                back = wet * averageGain; // the average, so voices in step can't run away
                wet = low.process (wet * powerGain);

                if (st == dimension) // each side also gets the other one inverted: wide without obvious movement
                    wet = (wet - 0.5f * swapped (wet)) * 0.894f;
                wet.store (l, r);
                const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * widthNow;
                out.set (i, in * dryNow + Four (mid + side, mid - side) * wetNow);
            }
        }
        back.store (fb[0], fb[1]);
        shownHz.store (sweep.hz, std::memory_order_relaxed);
        shownPhase.store (sweep.phase, std::memory_order_relaxed);
        shownShimmer.store (sweep.shimmerPhase, std::memory_order_relaxed);
        shownClock.store (sweep.takeClock, std::memory_order_relaxed);
    }

    /** The voices go on moving. */
    void rest (const ProcessContext& c) noexcept override
    {
        for (int i = 0; i < c.main.getNumSamples(); ++i)
        {
            if (counter == 0)
                updateVoices (sweep.style);
            counter = (counter + 1) % controlStep;
            for (auto& v : choir)
                v.goOn();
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
        const auto cents = juce::String (juce::roundToInt (getSweep().mostCents())) + " cents"; // a slow sweep gets less far than Depth asks
        if (st == doubler)
            return juce::String (count) + (count == 1 ? " double" : " doubles") + " on each side, up to "
                 + juce::String (juce::roundToInt (p (delay) + takeSpreadMs * p (timing) / 100.0f)) + " ms late, within " + cents;
        return juce::String (count) + (count == 1 ? " voice, " : " voices, ") + cents;
    }

    /** Voices in use, out of eight: the copies coming out of the machine. */
    float getGaugePosition() const override { return (float) activeVoices (pi (style)) / (float) maxVoices; }

private:
    static constexpr int controlStep = 16;

    using Four = dsp::Four;

    /** Four voices, which are played together. */
    struct Voices
    {
        void goOn() noexcept
        {
            gain += gainStep;
            delay[0] += delayStep[0];
            delay[1] += delayStep[1];
        }
        Four gain, gainStep;
        Four delay[2], delayStep[2]; // samples, left and right
        bool heard = false;
    };

    static bool isPoly60 (int st) noexcept { return st == poly60I || st == poly60II || st == poly60Both; }
    static bool isBucketBrigade (int st) noexcept { return st == ensemble || st == tape || isPoly60 (st) || st == poly8; }
    static float poly60Rate (int st) noexcept { return st == poly60I ? 0.513f : (st == poly60II ? 0.863f : 9.75f); }

    static float styleRollOff (int st) noexcept
    {
        switch (st)
        {
            case ensemble:   return 6550.0f;
            case tape:       return 8150.0f;
            case poly60I:
            case poly60II:
            case poly60Both: return 6950.0f;
            case poly8:      return 8500.0f;
            case bluePedal:  return 5750.0f;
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

        sweep.setReach (centsNow);
        sweep.phase += sweep.hz * (float) controlStep / (float) sr;
        sweep.phase -= std::floor (sweep.phase);
        sweep.shimmerPhase += sweep.shimmerHz * (float) controlStep / (float) sr;
        sweep.shimmerPhase -= std::floor (sweep.shimmerPhase);
        sweep.takeClock += (double) sweep.hz * controlStep / sr;
        follow (sweep.loose, p (timing) / 100.0f);

        const float driftMs = p (drift) / 100.0f * (st == tape ? 2.5f : 1.2f);
        const float controlRate = (float) sr / controlStep;
        const int active = activeVoices (st);
        float sum = 0.0f, power = 0.0f;

        for (int first = 0; first < maxVoices; first += 4)
        {
            auto& v = choir[(size_t) (first / 4)];
            float gain[4], target[4], place[2][4];
            v.gain.store (gain);
            v.heard = false;
            for (int j = 0; j < 4; ++j)
            {
                const int k = first + j;
                target[j] = gain[j] + glide * ((k < active ? 1.0f : 0.0f) - gain[j]);
                v.heard = v.heard || std::max (gain[j], target[j]) > 0.5e-4f;
                sum += target[j];
                power += target[j] * target[j];

                const float random = wander[(size_t) k].process (controlRate, (st == tape ? 0.9f : 0.3f) + 0.05f * (float) k, dsp::Lfo::Shape::random);
                for (int ch = 0; ch < 2; ++ch)
                {
                    float centre = std::max (baseMs * (1.0f + 0.07f * (float) k), sweep.reachMs() + driftMs + 1.0f);
                    if (isPoly60 (st)) // where the original's delay sits
                        centre = std::max (st == poly60Both ? 3.5f : 3.505f, sweep.reachMs() + driftMs + 0.25f);
                    const float to = 0.001f * (float) sr * (centre + sweep.at (k, ch) + driftMs * random);
                    auto& s = smoothed[(size_t) k][(size_t) ch];
                    s += (snap ? 1.0f : delayGlide) * (to - s);
                    place[ch][j] = s;
                }
            }
            const Four gainTo = Four::load (target);
            v.gainStep = snap ? Four (0.0f) : (gainTo - v.gain) / (float) controlStep;
            if (snap)
                v.gain = gainTo;
            for (int ch = 0; ch < 2; ++ch)
            {
                const Four to = Four::load (place[ch]);
                if (snap)
                    v.delay[ch] = to;
                v.delayStep[ch] = (to - v.delay[ch]) / (float) controlStep;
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
    static_assert (maxVoices % 4 == 0);
    std::array<Voices, maxVoices / 4> choir;
    std::array<std::array<float, 2>, maxVoices> smoothed {};
    std::array<dsp::Lfo, maxVoices> wander;
    std::array<float, 2> fb {};
    Sweep sweep;
    std::atomic<float> shownHz { 0.6f }, shownPhase { 0.0f }, shownShimmer { 0.0f };
    std::atomic<double> shownClock { 0.0 };
    float wetNow = 0.0f, dryNow = 1.0f, widthNow = 1.0f, baseMs = 10.0f, centsNow = 0.0f;
    float averageGain = 1.0f, powerGain = 1.0f, paramGlide = 1.0f, delayGlide = 1.0f;
    int counter = 0;
    bool snap = true;
};

} // namespace afax
