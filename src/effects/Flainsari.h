#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/LampPhaser.h"
#include <complex>

namespace afax
{

/** Väpättäjä — retro flanger: jet, tape, 70s studio (BBD) and through-zero styles, a rotary
    speaker and a pedal with a wide sweep.

    Sweep (v0.7.0) says where the comb goes:
    - Back and Forth: the classic LFO.
    - Endless Up / Down: three combs an even distance apart travel the same way and fade in and
      out at the ends, so the sound seems to rise or fall for ever.
    - One-Shot Up / Down: silent until Start is switched on; then one long sweep over Length, in
      the song's tempo, and back to the dry sound: a riser that ends on the drop, or a fall
      after it. Off and on again plays it once more.

    v1.0.0 adds two styles:
    - Rotary: a cabinet with a horn for the highs and a drum for the lows, turning in front of two
      microphones. What turns towards you comes sooner, louder and brighter, so every turn bends
      the note once and pulses once. It is heard without the dry sound, which would make a comb of
      it. Rotor is the switch every organ player knows; the rotors are heavy and take a moment to
      follow it.
    - Stompbox: the sweep of a flanger pedal, up to four and a half octaves wide. The older styles
      move by less than one, except Through-Zero. */
class Flainsari final : public EffectBase
{
public:
    Flainsari() : EffectBase (EffectId::flainsari) {}

    enum P { rate, depth, feedback, manual, style, sync, note, stereo, shape, age, autoGain,
             sweep, length, startSweep, // v0.7.0
             rotor,                     // v1.0.0
             numParams };
    enum Style { jet, tape, studio70s, throughZero, rotary, stompbox };
    enum Sweep { backAndForth, endlessUp, endlessDown, shotUp, shotDown };
    enum RotorSpeed { slow, fast, brake, asRate };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "rate", "Rate", 0.02f, 10.0f, 0.25f, Unit::Hz, true, 0.5f);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 70.0f, Unit::percent, true);
        addFloat (g, "feedback", "Feedback", -95.0f, 95.0f, 50.0f, Unit::percent, true);
        addFloat (g, "manual", "Manual", 0.2f, 10.0f, 2.5f, Unit::ms, true, 2.0f);
        addChoice (g, "style", "Style", { "Jet", "Tape", "Studio 70s", "Through-Zero", "Rotary", "Stompbox" }, 0, true, 4); // four before v1.0.0
        addBool (g, "sync", "Sync", false, false);
        addChoice (g, "note", "Note", noteDivisionNames(), 14, false); // 1 bar
        addFloat (g, "stereo", "Stereo Phase", 0.0f, 180.0f, 45.0f, Unit::degrees, false); // 90 before v0.7.0: in mono, 45 keeps far more of the sweep
        addChoice (g, "shape", "LFO Shape", { "Sine", "Triangle", "Random" }, 1, false);
        addFloat (g, "age", "Age", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        // v0.6.0 (appended). Projects saved before 0.6.0 load with Auto Gain off (see legacyDefaults).
        setVersionHint (2);
        addBool (g, "autogain", "Auto Gain", true, false);
        // v0.7.0 (appended).
        setVersionHint (3);
        addChoice (g, "sweep", "Sweep", { "Back and Forth", "Endless Up", "Endless Down", "One-Shot Up", "One-Shot Down" }, 0, true);
        addChoice (g, "length", "Length", { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 2, true);
        addBool (g, "start", "Start", false, true);
        // v1.0.0 (appended).
        setVersionHint (5);
        addChoice (g, "rotor", "Rotor", { "Slow", "Fast", "Brake", "As Rate" }, 0, true);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        level.prepare (sr, (int) spec.maximumBlockSize, 1.5f);
        drumSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        hornSplit.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
        for (auto* f : { &drumSplit, &hornSplit })
        {
            f->prepare ({ sr, spec.maximumBlockSize, 2 });
            f->setCutoffFrequency (split);
        }
        line.setMaxSamples ((int) std::ceil (0.036 * sr), 2);
        dryLine.setMaxSamples ((int) std::ceil (0.012 * sr), 2);
        latency.store (pi (style) == 3 ? juce::roundToInt (std::max (1.0f, set (manual) * 0.001f * (float) sr)) : 0); // right before the first block
    }

    void release() override { line.release(); dryLine.release(); }

    void reset() override
    {
        line.clear(); dryLine.clear();
        lfo[0].reset (0.0f); lfo[1].reset (0.0f);
        loops.reset();
        drumSplit.reset(); hornSplit.reset();
        horn = drum = {};
        level.reset();
        travel = 0.0f;
        shotAt = 1.0;
        shotWet = 0.0f;
        wasStarted = false;
        fresh = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        level.before (b, n);

        const int st = pi (style), way = st == rotary ? (int) backAndForth : pi (sweep); // a rotor only goes round
        const float hz = sweepHz (c.bpm);
        const float phaseOff = p (stereo) / 360.0f;
        const auto shp = pi (shape) == 0 ? dsp::Lfo::Shape::sine : (pi (shape) == 1 ? dsp::Lfo::Shape::triangle : dsp::Lfo::Shape::random);
        const float ageAmt = p (age) / 100.0f;
        const bool tz = st == 3;
        const float darkHz = st == 2 ? 9000.0f - 6000.0f * ageAmt : (st == 1 ? 12000.0f - 5000.0f * ageAmt
                           : st == rotary ? 11000.0f - 7000.0f * ageAmt : (st == stompbox ? 14000.0f - 8000.0f * ageAmt : 18000.0f - 8000.0f * ageAmt));
        loops.setCount (turnsAt (sr));
        const double loopRate = sr / loops.getCount();
        for (auto& l : loops)
        {
            l.dark.setCutoff (loopRate, darkHz);
            l.beam.setCutoff (loopRate, beam);
        }
        shown.rate.store ((float) loopRate, std::memory_order_relaxed);
        // Whatever stood still until now starts empty (D102).
        if (tzOn.starts (tz))
            dryLine.clear();
        if (rotaryOn.starts (st == rotary))
        {
            drumSplit.reset();
            hornSplit.reset();
            for (auto& l : loops)
                l.beam.reset();
        }

        // Ramps from block to block, so nothing steps when these are automated.
        Ramp dep, fbAmt, centre;
        dep.set (lastDepth, p (depth) / 100.0f, n, fresh);
        fbAmt.set (lastFeedback, p (feedback) / 100.0f * (st == 1 ? 0.8f : 1.0f), n, fresh);
        centre.set (lastCentre, p (manual) * 0.001f * (float) sr, n, fresh);
        // Through-Zero delays the dry sound too, which is the plugin's latency: it stays where the
        // knob is, also while Motion moves the sweep.
        const float dryDelay = std::max (1.0f, set (manual) * 0.001f * (float) sr);
        if (fresh)
        {
            polarity = st == 0 && lastFeedback < 0.0f ? -1.0f : 1.0f;
            wasStarted = pb (startSweep); // a project saved with Start on doesn't open with a sweep
            horn.hz = hornSpeed (hz);
            drum.hz = drumGear * horn.hz;
        }
        fresh = false;
        shown.dry.store (tz ? dryDelay / (float) sr : 0.0f, std::memory_order_relaxed);
        shown.dark.store (darkHz, std::memory_order_relaxed);

        if (st == rotary)
        {
            turning (b, n, nch, hz, phaseOff, dep, fbAmt, centre);
        }
        else if (way != backAndForth)
        {
            travelling (c, n, nch, way, hz, phaseOff, ageAmt, st, tz ? dryDelay : 0.0f, dep, fbAmt, centre);
        }
        else
        {
            float at[2] {}; // each side's delay now
            const int apart = loops.getCount();
            const float least = (float) apart, extra = 0.2f * least, hiss = hissOf (st, ageAmt);
            for (int i = 0; i < n; ++i)
            {
                const float d0 = dep.at (i), f0 = fbAmt.at (i), c0 = centre.at (i);
                auto& loop = loops.now();
                turnOver (st == 0 && f0 < 0.0f);
                for (int ch = 0; ch < nch; ++ch)
                {
                    auto* x = b.getWritePointer (ch);
                    const float l = lfo[(size_t) ch].process (sr, hz, shp, ch == 1 ? phaseOff : 0.0f);
                    // Through-zero: wet sweeps 0..2×centre while the dry path sits at centre,
                    // so the two cross and the notches pass through zero delay.
                    const float d = tz ? c0 * (1.0f + d0 * l)
                                  : st == stompbox ? std::min (c0 * std::exp2 (wideOctaves * d0 * l), 0.022f * (float) sr)
                                                   : c0 * (1.0f + d0 * 0.95f * (0.5f * l + 0.5f)) * 0.5f + extra;
                    at[ch] = std::max (least, d);
                    float wet = loop.dark.lowPass (line.read (ch, at[ch], apart), ch);
                    if (hiss > 0.0f)
                        wet += hiss * noise.next();

                    float dry = x[i];
                    if (tz)
                    {
                        dryLine.push (ch, x[i]);
                        dry = dryLine.read (ch, dryDelay, apart);
                    }
                    line.push (ch, x[i] + std::tanh (f0 * loop.back[(size_t) ch]));
                    loop.back[(size_t) ch] = wet;
                    x[i] = 0.5f * (dry + polarity * wet);
                }
                line.advance();
                loops.next();
                if (tz)
                    dryLine.advance();
            }
            liveSweep.store (lfo[0].getPhase(), std::memory_order_relaxed);
            show ({ std::pair { at[0], 1.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f } }, 1.0f, lastFeedback);
        }
        level.after (b, n, nch, pb (autoGain));
        latency.store (tz ? juce::roundToInt (dryDelay) : 0);
    }

    /** The sweeps go on. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples(), way = pi (sweep);
        const float hz = sweepHz (c.bpm);
        if (pi (style) == rotary)
        {
            const Motor motor = motorFor (hz);
            for (int i = 0; i < n; ++i)
                turnRotors (motor);
        }
        else if (way == backAndForth)
        {
            for (auto& l : lfo)
                l.advance (sr, hz, n);
        }
        else if (isShot (way))
        {
            const double step = shotStep (c.bpm);
            for (int i = 0; i < n; ++i)
                shotOn (way == shotUp, step);
        }
        else
            for (int i = 0; i < n; ++i)
                travelOn (hz);
        loops.skip (n);
        level.rest (n, pb (autoGain));
    }

    bool changedSinceV1() const noexcept override { return true; } // D83

    /** Where the sweep is right now, for the propeller in the readout. */
    float getGaugePosition() const override { return liveSweep.load (std::memory_order_relaxed); }

    /** What the combs do to a frequency at this very moment, in dB: the left side, without Auto Gain. For the picture. */
    float responseNow (float hz) const
    {
        const float loopRate = shown.rate.load (std::memory_order_relaxed);
        const auto late = [hz] (float seconds) { return std::polar (1.0f, -dsp::twoPi * hz * seconds); };
        const auto bend = [loopRate] (float f) { return std::tan (dsp::pi * std::min (0.49f, f / loopRate)); }; // as digital filters do near the top
        const auto below = [&] (float corner) { return 1.0f / std::complex<float> (1.0f, bend (hz) / bend (corner)); };
        const float dark = shown.dark.load (std::memory_order_relaxed);
        if (shown.rotary.load (std::memory_order_relaxed))
        {
            Side s;
            for (size_t k = 0; k < s.size(); ++k)
                s[k] = shown.side[k].load (std::memory_order_relaxed);
            const std::complex<float> w (0.0f, bend (hz) / bend (split)), steep = 1.0f / (1.0f + w * (juce::MathConstants<float>::sqrt2 + w));
            const auto fromDrum = steep * steep * late (s[drumLate]), fromHorn = w * w * w * w * steep * steep * below (dark) * late (s[hornLate]), dull = below (beam) * fromHorn;
            const auto loop = shown.feedback.load (std::memory_order_relaxed) * late (1.0f / loopRate) * (fromDrum + fromHorn);
            return dsp::gainToDb (std::abs ((s[low] * fromDrum + s[mid] * dull + s[top] * (fromHorn - dull)) / (1.0f - loop)));
        }
        std::complex<float> wet = 0.0f;
        for (const auto& c : shown.combs)
            wet += c.gain.load (std::memory_order_relaxed) * late (c.seconds.load (std::memory_order_relaxed));
        wet *= below (dark);
        wet /= 1.0f - shown.feedback.load (std::memory_order_relaxed) * late (1.0f / loopRate) * wet; // the loop is a sample longer
        const auto dry = late (shown.dry.load (std::memory_order_relaxed));
        return dsp::gainToDb (std::abs (dry + 0.5f * shown.loud.load (std::memory_order_relaxed) * (shown.polarity.load (std::memory_order_relaxed) * wet - dry)));
    }

    /** How far apart the two copies of the sound are right now, in ms. */
    float delayNow() const { return 1000.0f * std::abs (shown.combs[0].seconds.load (std::memory_order_relaxed) - shown.dry.load (std::memory_order_relaxed)); }

    /** Rotary: how many times a second the horn goes round. */
    float turnsNow() const { return shown.turns.load (std::memory_order_relaxed); }

    /** One-shot sweeps are silent until Start. */
    bool isSweeping() const { return shown.loud.load (std::memory_order_relaxed) > 0.0f; }

    juce::String getStatusText() const override
    {
        if (! isShot (pi (sweep)) || pi (style) == rotary)
            return {};
        const float at = shotShown.load (std::memory_order_relaxed);
        if (at < 1.0f)
            return "Sweeping, " + juce::String (juce::roundToInt (100.0f * at)) + " %";
        return pb (startSweep) ? "Done. Switch Start off and on to play it again" : "Switch Start on to play the sweep";
    }

    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return 0.2; }

private:
    static bool isShot (int way) noexcept { return way == shotUp || way == shotDown; }
    float sweepHz (double bpm) const noexcept { return pb (sync) ? (float) (bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate); }

    /** A control's way through one block. */
    struct Ramp
    {
        void set (float& last, float to, int n, bool snap) noexcept
        {
            from = snap ? to : last;
            step = (to - from) / (float) std::max (1, n);
            last = to;
        }
        float at (int i) const noexcept { return from + step * (float) (i + 1); }
        float from = 0.0f, step = 0.0f;
    };

    /** Studio 70s hisses. At higher sample rates more of it lies above what people hear. */
    float hissOf (int st, float ageAmt) const noexcept { return st == studio70s ? 0.0003f * ageAmt * std::sqrt ((float) loops.getCount()) : 0.0f; }

    /** Jet turns the wet sound over when Feedback is below zero: in 10 ms, so crossing zero doesn't click. */
    void turnOver (bool negative) noexcept
    {
        const float step = 1.0f / (0.005f * (float) sr);
        polarity += juce::jlimit (-step, step, (negative ? -1.0f : 1.0f) - polarity);
    }

    /** One of the three combs of an endless sweep: where it is (0 the longest delay, 1 the shortest) and how loud. */
    static std::pair<float, float> endlessComb (float travelled, int which, bool up) noexcept
    {
        float ph = travelled + (float) which / 3.0f;
        ph -= std::floor (ph);
        const float w = std::sin (dsp::pi * ph);
        return { up ? ph : 1.0f - ph, 0.8f * w * w };
    }

    /** Leaves the left side's combs (delay in samples, gain) for the picture. */
    void show (const std::array<std::pair<float, float>, 3>& combs, float loud, float loopGain) noexcept
    {
        for (size_t k = 0; k < combs.size(); ++k)
        {
            shown.combs[k].seconds.store (combs[k].first / (float) sr, std::memory_order_relaxed);
            shown.combs[k].gain.store (combs[k].second, std::memory_order_relaxed);
        }
        shown.rotary.store (false, std::memory_order_relaxed);
        shown.loud.store (loud, std::memory_order_relaxed);
        shown.feedback.store (loopGain, std::memory_order_relaxed);
        shown.polarity.store (polarity, std::memory_order_relaxed);
    }

    /** What one microphone gets from the cabinet at one moment: how late, and how loud. */
    enum { hornLate, drumLate, low, mid, top };
    using Side = std::array<float, 5>;

    /** One of the cabinet's two rotors: where it points (in turns, 0 at the left microphone) and how fast it turns. */
    struct Rotor
    {
        float at = 0.0f, hz = 0.0f;

        /** `follow`: how much of the way to a new speed one sample takes, on the way up and on the way down. */
        void turn (float to, bool stop, std::pair<float, float> follow, float seconds) noexcept
        {
            if (stop && hz <= 0.0f)
                return;
            const float aim = stop ? crawl : to; // the brake lets it roll on until it points at the microphone
            hz += (aim - hz) * (aim > hz ? follow.first : follow.second);
            at += hz * seconds;
            if (at < 1.0f)
                return;
            at -= std::floor (at);
            if (stop && hz < 1.2f * crawl)
                at = hz = 0.0f;
        }
        static constexpr float crawl = 0.2f;
    };

    float hornSpeed (float rateHz) const noexcept
    {
        switch (pi (rotor))
        {
            case slow:  return 0.8f; // turns a second, as in the cabinets of the sixties
            case fast:  return 6.7f;
            case brake: return 0.0f;
            default:    return rateHz;
        }
    }

    /** What drives the rotors during one block. */
    struct Motor
    {
        float hornHz = 0.0f, seconds = 0.0f; // the speed they are meant to have, and how long a sample is
        bool stop = false;
        std::pair<float, float> light, heavy; // how soon the horn and the drum get there: see Rotor::turn
    };
    Motor motorFor (float hz) const noexcept
    {
        const float seconds = 1.0f / (float) sr;
        const auto weight = [seconds] (float up, float down) { return std::pair { 1.0f - std::exp (-seconds / up), 1.0f - std::exp (-seconds / down) }; };
        return { hornSpeed (hz), seconds, pi (rotor) == brake, weight (0.4f, 0.6f), weight (1.7f, 2.0f) };
    }
    void turnRotors (const Motor& m) noexcept
    {
        horn.turn (m.hornHz, m.stop, m.light, m.seconds);
        drum.turn (drumGear * m.hornHz, m.stop, m.heavy, m.seconds);
    }

    /** Rotary: a horn for the highs and a drum for the lows, turning the opposite way and a little slower. */
    void turning (juce::AudioBuffer<float>& b, int n, int nch, float hz, float phaseOff, const Ramp& dep, const Ramp& fbAmt, const Ramp& centre) noexcept
    {
        const Motor motor = motorFor (hz);
        const float seconds = motor.seconds;
        Side now {};
        const int apart = loops.getCount();
        for (int i = 0; i < n; ++i)
        {
            auto& loop = loops.now();
            const float turn = dep.at (i), ring = 0.5f * fbAmt.at (i), c0 = centre.at (i);
            turnRotors (motor);
            // The way to the microphone gets longer and shorter by the size of the rotor.
            const float hornReach = std::min (0.0008f * turn * (float) sr, 0.9f * c0), drumReach = std::min (0.0005f * turn * (float) sr, 0.9f * c0);
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                const float side = ch == 1 ? phaseOff : 0.0f;
                const float facing = std::cos (dsp::twoPi * (horn.at - side)), below = std::cos (dsp::twoPi * (drum.at + side)); // 1: at this microphone, -1: away from it
                const float away = 0.5f - 0.5f * facing;
                Side s;
                s[hornLate] = std::max ((float) apart, c0 - hornReach * facing);
                s[drumLate] = std::max ((float) apart, c0 - drumReach * below);
                s[low] = 1.0f - 0.5f * turn * (0.5f - 0.5f * below);
                s[mid] = 1.0f - 0.5f * turn * away;
                s[top] = 1.0f - std::min (0.95f, 1.25f * turn) * away; // a horn beams its top end

                const float fromDrum = drumSplit.processSample (ch, line.read (ch, s[drumLate], apart));
                const float fromHorn = hornSplit.processSample (ch, loop.dark.lowPass (line.read (ch, s[hornLate], apart), ch));
                const float dull = loop.beam.lowPass (fromHorn, ch);
                line.push (ch, x[i] + std::tanh (ring * loop.back[(size_t) ch]));
                loop.back[(size_t) ch] = fromDrum + fromHorn;
                x[i] = s[low] * fromDrum + s[mid] * dull + s[top] * (fromHorn - dull);
                if (ch == 0)
                    now = s;
            }
            line.advance();
            loops.next();
        }
        liveSweep.store (horn.at, std::memory_order_relaxed);
        now[hornLate] *= seconds;
        now[drumLate] *= seconds;
        for (size_t k = 0; k < now.size(); ++k)
            shown.side[k].store (now[k], std::memory_order_relaxed);
        shown.feedback.store (0.5f * lastFeedback, std::memory_order_relaxed);
        shown.turns.store (horn.hz, std::memory_order_relaxed);
        shown.rotary.store (true, std::memory_order_relaxed);
    }

    /** How much of a one-shot sweep one sample is. */
    double shotStep (double bpm) const noexcept
    {
        static constexpr double bars[] { 1.0, 2.0, 4.0, 8.0, 16.0 };
        return bpm / 60.0 / sr / (4.0 * bars[(size_t) juce::jlimit (0, 4, pi (length))]);
    }
    /** One sample of a one-shot sweep. Returns its strength: up starts hidden and ends at full strength, down the other way round. */
    float shotOn (bool up, double step) noexcept
    {
        const float x01 = (float) std::min (1.0, shotAt), edge = 1.0f / (0.01f * (float) sr); // it begins and ends within 10 ms
        const float strength = std::sqrt (up ? x01 : 1.0f - x01);
        shotWet += juce::jlimit (-edge, edge, (shotAt < 1.0 ? strength : 0.0f) - shotWet);
        shotAt = std::min (1.0, shotAt + step);
        return strength;
    }
    void travelOn (float hz) noexcept
    {
        travel += hz / (float) sr;
        travel -= std::floor (travel);
    }

    /** Endless and one-shot sweeps: combs that only ever go one way. */
    void travelling (const ProcessContext& c, int n, int nch, int way, float hz, float phaseOff, float ageAmt, int st, float dryDelay,
                     const Ramp& dep, const Ramp& fbAmt, const Ramp& centre) noexcept
    {
        auto& b = c.main;
        const bool shot = isShot (way), up = way == endlessUp || way == shotUp;
        const bool started = pb (startSweep);
        if (shot && started && ! wasStarted)
            shotAt = 0.0;
        if (! shot || ! started)
            shotAt = 1.0;
        wasStarted = shot && started;
        const double step = shotStep (c.bpm);
        const float shortest = 0.0001f * (float) sr, longest = 0.022f * (float) sr;
        const int apart = loops.getCount();
        const float hiss = hissOf (st, ageAmt);

        float ratio = 0.0f, dMax = 0.0f, dMin = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if (i % 16 == 0)
            {
                // How far it goes: with Depth at 100 %, five octaves around Manual.
                const float reach = std::exp2 (0.5f + 2.0f * dep.at (i));
                dMax = std::min (longest, centre.at (i) * reach);
                dMin = std::max (shortest, centre.at (i) / reach);
                ratio = std::log2 (dMin / dMax);
            }
            const float amount = fbAmt.at (i);
            auto& loop = loops.now();
            turnOver (st == 0 && amount < 0.0f);
            float loud = 1.0f, grow = 1.0f;
            const float x01 = (float) std::min (1.0, shotAt);
            if (shot)
            {
                grow = 0.4f + 0.6f * shotOn (up, step);
                loud = shotWet;
            }
            else
                travelOn (hz);

            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                float wet = 0.0f;
                auto comb = [&] (float at) // 0 is the longest delay (low), 1 the shortest
                {
                    return line.read (ch, std::max ((float) apart, dryDelay + dMax * std::exp2 (ratio * at)), apart);
                };
                if (shot)
                {
                    const float at = juce::jlimit (0.0f, 1.0f, (up ? x01 : 1.0f - x01) + (ch == 1 ? 0.12f * phaseOff : 0.0f));
                    wet = comb (at);
                }
                else
                    for (int v = 0; v < 3; ++v)
                    {
                        const auto [at, gain] = endlessComb (travel + (ch == 1 ? phaseOff / 3.0f : 0.0f), v, up);
                        wet += gain * comb (at);
                    }
                wet = loop.dark.lowPass (wet, ch);
                if (hiss > 0.0f)
                    wet += hiss * noise.next();

                float dry = x[i];
                if (dryDelay > 0.0f)
                {
                    dryLine.push (ch, x[i]);
                    dry = dryLine.read (ch, dryDelay, apart);
                }
                line.push (ch, x[i] + std::tanh (amount * grow * loop.back[(size_t) ch]));
                loop.back[(size_t) ch] = shot ? wet : wet / 1.2f; // the three combs add up to 1.2 where they agree
                x[i] = dry + loud * 0.5f * (polarity * wet - dry);
            }
            line.advance();
            loops.next();
            if (dryDelay > 0.0f)
                dryLine.advance();
        }
        shotShown.store (shot ? (float) shotAt : 1.0f, std::memory_order_relaxed);
        liveSweep.store (shot ? (float) std::min (1.0, shotAt) : travel, std::memory_order_relaxed);

        std::array<std::pair<float, float>, 3> combs {};
        for (int v = 0; v < 3; ++v)
        {
            const float x01 = (float) std::min (1.0, shotAt);
            const auto [at, gain] = shot ? std::pair { up ? x01 : 1.0f - x01, v == 0 ? 1.0f : 0.0f } : endlessComb (travel, v, up);
            combs[(size_t) v] = { std::max ((float) apart, dryDelay + dMax * std::exp2 (ratio * at)), gain };
        }
        show (combs, shot ? shotWet : 1.0f, lastFeedback * (shot ? 0.4f + 0.6f * shotWet : 1.0f / 1.2f));
    }

    static constexpr float wideOctaves = 2.25f; // Stompbox: this far to each side of Manual with Depth at 100 %
    static constexpr float drumGear = 0.85f;    // Rotary: the drum's speed against the horn's
    static constexpr float split = 800.0f, beam = 3500.0f; // Hz: the horn takes over at the first, and points like a torch above the second

    double sr = 44100.0;
    dsp::LevelKeeper level;
    dsp::DelayLine line, dryLine;
    std::array<dsp::Lfo, 2> lfo;
    dsp::Noise noise;
    struct Loop // what goes round from one sample to the next
    {
        dsp::OnePole dark, beam;     // what the delay loses, and what a horn that points away does (Rotary)
        std::array<float, 2> back {}; // the wet sound on its way back in
    };
    dsp::InTurns<Loop> loops;
    std::atomic<int> latency { 0 };
    std::atomic<float> liveSweep { 0.0f };
    // v0.7.0
    float lastDepth = 0.0f, lastFeedback = 0.0f, lastCentre = 0.0f, travel = 0.0f, shotWet = 0.0f, polarity = 1.0f;
    double shotAt = 1.0; // how much of the one-shot has been played
    bool wasStarted = false, fresh = true;
    std::atomic<float> shotShown { 1.0f };
    struct Shown // the left side after the last block; times in seconds
    {
        struct Comb { std::atomic<float> seconds { 0.001f }, gain { 0.0f }; };
        std::array<Comb, 3> combs;
        std::atomic<float> dry { 0.0f }, dark { 18000.0f }, loud { 0.0f }, feedback { 0.0f }, polarity { 1.0f };
        std::atomic<float> rate { 44100.0f }; // of one loop
        std::atomic<bool> rotary { false }; // then these count instead of the combs
        std::array<std::atomic<float>, 5> side {};
        std::atomic<float> turns { 0.0f };
    } shown;
    // v1.0.0
    Rotor horn, drum;
    juce::dsp::LinkwitzRileyFilter<float> drumSplit, hornSplit;
    dsp::Switch tzOn, rotaryOn;
};

/** Feisseri — phaser with 2–24 virtual-analog allpass stages, OTA-style feedback
    and an endless (barber-pole) mode.

    v0.7.0: Follow lets the playing move the centre: harder notes push it up (or down, below
    zero). Sharp turns pairs of stages into resonant all-passes set apart from each other. At
    0 % a pair is exactly two of the plain stages; higher up the notches get narrow and the
    peaks between them stand like the formants of a voice.

    The last style, Lamp (D150), is another machine: four stages that sit far apart, moved by a light bulb. Center moves
    all four together, 800 Hz is where they were built, and Stages and Sharp have nothing to do there. Vibrato leaves
    the dry sound out, in every style: what remains is a wobble in the pitch. */
class Feisseri final : public EffectBase
{
public:
    Feisseri() : EffectBase (EffectId::feisseri) {}

    enum P { rate, depth, feedback, stages, centre, style, sync, note, stereo, autoGain,
             follow, sharp, followFall, // v0.7.0
             vibrato,                   // after v1.3.0
             numParams };
    enum Style { vintage, modern, endless, lamp };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "rate", "Rate", 0.02f, 10.0f, 0.4f, Unit::Hz, true, 0.5f);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 70.0f, Unit::percent, true);
        addFloat (g, "feedback", "Feedback", -95.0f, 95.0f, 40.0f, Unit::percent, true);
        addChoice (g, "stages", "Stages", { "2", "4", "6", "8", "12", "16", "24" }, 1, true);
        addFloat (g, "centre", "Center", 100.0f, 5000.0f, 800.0f, Unit::Hz, true, 800.0f);
        addChoice (g, "style", "Style", { "Vintage", "Modern", "Endless", "Lamp" }, 0, true, 3); // three up to v1.3.0
        addBool (g, "sync", "Sync", false, false);
        addChoice (g, "note", "Note", noteDivisionNames(), 14, false);
        addFloat (g, "stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, Unit::degrees, false);
        // v0.6.0 (appended). Projects saved before 0.6.0 load with Auto Gain off (see legacyDefaults).
        setVersionHint (2);
        addBool (g, "autogain", "Auto Gain", true, false);
        // v0.7.0 (appended).
        setVersionHint (3);
        addFloat (g, "follow", "Follow", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "sharp", "Sharp", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "followfall", "Follow Fall", 20.0f, 2000.0f, 200.0f, Unit::ms, false, 200.0f);
        // After v1.3.0 (appended).
        setVersionHint (8);
        addBool (g, "vibrato", "Vibrato", false, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        level.prepare (sr, (int) spec.maximumBlockSize, 1.5f);
    }

    void reset() override
    {
        chains.reset();
        phase[0] = phase[1] = travel = 0.0f;
        sharpIn = lampIn = wetOnly = swing = 0.0f;
        bulbs.settle();
        playing.reset();
        fresh = true;
        level.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        level.before (b, n);
        chains.setCount (turnsAt (sr));
        chainRate.store ((float) sr / (float) chains.getCount(), std::memory_order_relaxed);

        const bool isLamp = pi (style) == lamp;
        if (! isLamp)
            otherStyle.store (pi (style), std::memory_order_relaxed);
        Settings now = settings();
        const float step = phaseStep (c.bpm, now.endless);
        const float vibratoTo = pb (vibrato) ? 1.0f : 0.0f, lampTo = isLamp ? 1.0f : 0.0f;
        const float fbTo = p (feedback) / 100.0f, followAmt = p (follow) / 100.0f, fall = p (followFall);
        if (fresh)
        {
            lastFb = fbTo;
            sharpIn = now.sharp > 0.0f ? 1.0f : 0.0f;
            lampIn = lampTo;
            wetOnly = vibratoTo;
        }
        const float fbStep = (fbTo - lastFb) / (float) std::max (1, n);
        float fbNow = lastFb;
        lastFb = fbTo;

        // Sharp's own stages fade in when it leaves zero, and cost nothing while it is there.
        const float sharpTo = now.sharp > 0.0f ? 1.0f : 0.0f, fadeStep = 1.0f / (0.02f * (float) sr);
        // The lamp and the other styles fade into each other, and only the one that is heard works.
        const bool lamping = lampIn > 0.0f || isLamp, others = lampIn < 1.0f || ! isLamp;
        if (! others)
            sharpIn = sharpTo;
        // Stages that stood still until now start empty (D102).
        if (othersOn.starts (others))
        {
            clearPlain (0);
            clearSharp (0);
        }
        const float lampRate = chainRate.load (std::memory_order_relaxed);
        if (lampOn.starts (lamping) || fresh)
        {
            for (auto& chain : chains)
                chain.lamp = {};
            lampAt = dsp::lampStages::places (bulbs.conductance() * (now.centre / builtAt), lampRate);
        }
        if (sharpTo > 0.0f && sharpIn <= 0.0f)
            clearSharp (0);
        if (plainOn.starts (sharpIn < 1.0f || sharpTo < 1.0f))
            clearPlain (0);
        if (const int had = std::exchange (stagesHeard, now.stages); had < now.stages)
        {
            clearSharp (had / 2);
            clearPlain (had);
        }

        const auto* left = b.getReadPointer (0);
        const auto* right = b.getReadPointer (nch - 1);
        const dsp::LeftRight sound (b, nch);
        Four from, to, weightFrom, weightTo, hzNow;
        std::array<Section, maxSections> coeff;
        if (followAmt != 0.0f)
            now.centre *= std::exp2 (4.0f * followAmt * playing.now());
        if (others)
        {
            frequencies (now, from, weightFrom);
            from = plainCoefficients (from);
        }
        if (others && std::max (sharpIn, sharpTo) > 0.0f)
            sharpCoefficients (now, coeff);

        for (int start = 0; start < n; start += chunk)
        {
            // Everything that moves is worked out every eight samples, with straight lines between.
            const int len = std::min (chunk, n - start);
            const float share = 1.0f / (float) len;
            for (int k = 0; k < len; ++k)
                advancePhase (now.endless, step);
            if (followAmt != 0.0f)
            {
                float peak = 0.0f;
                for (int i = start; i < start + len; ++i)
                    peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
                now.centre = p (centre) * std::exp2 (4.0f * followAmt * playing.update (peak, len, fall, sr));
            }
            if (others)
            {
                frequencies (now, to, weightTo);
                hzNow = to;
                to = plainCoefficients (to);
            }
            dsp::lampStages::Places lampStep, lampEnd;
            if (lamping)
            {
                moveLamp (len, step, now);
                lampEnd = dsp::lampStages::places (bulbs.conductance() * (now.centre / builtAt), lampRate);
                for (size_t k = 0; k < lampStep.size(); ++k)
                    lampStep[k] = share * (lampEnd[k] - lampAt[k]);
            }
            const bool sharpening = others && (sharpIn > 0.0f || sharpTo > 0.0f), plain = others && (sharpIn < 1.0f || sharpTo < 1.0f);
            if (sharpening)
                sharpTargets (now, hzNow, coeff, share);

            for (int k = 0; k < len; ++k)
            {
                const float t = (float) (now.endless ? k + 1 : k) * share;
                fbNow += fbStep;
                const Four in = sound[start + k], x = dsp::firstHalves (in, in);
                auto& chain = chains.now();
                chains.next();
                Four y;
                if (plain)
                    y = runPlain (chain, x, from + t * (to - from), fbNow, now);
                if (sharpening)
                {
                    const Four s = runSharp (chain, x, coeff, fbNow, now);
                    sharpIn += juce::jlimit (-fadeStep, fadeStep, sharpTo - sharpIn);
                    y = plain ? y + sharpIn * (s - y) : s;
                }
                if (now.endless)
                {
                    y *= weightFrom + t * (weightTo - weightFrom);
                    y += dsp::lastHalves (y, y);
                }
                if (lamping)
                {
                    for (size_t j = 0; j < lampStep.size(); ++j)
                        lampAt[j] += lampStep[j];
                    const Four l = dsp::lampStages::run (chain.lamp, x, lampAt, fbNow);
                    lampIn += juce::jlimit (-fadeStep, fadeStep, lampTo - lampIn);
                    y = others ? y + lampIn * (l - y) : l;
                }
                if (wetOnly != vibratoTo)
                    wetOnly += juce::jlimit (-fadeStep, fadeStep, vibratoTo - wetOnly);
                sound.set (start + k, wetOnly > 0.0f ? 0.5f * ((1.0f - wetOnly) * in + (1.0f + wetOnly) * y) : 0.5f * (in + y));
            }
            from = to;
            weightFrom = weightTo;
            if (lamping)
                lampAt = lampEnd;
        }
        fresh = false;
        level.after (b, n, nch, pb (autoGain));
        liveSweep.store (isLamp ? swing : now.endless ? travel : phase[0], std::memory_order_relaxed);
        shown.wetOnly.store (wetOnly, std::memory_order_relaxed);
        shown.lamp.store (isLamp, std::memory_order_relaxed);
        if (isLamp)
        {
            for (size_t k = 0; k < lampAt.size(); ++k)
                shown.lampAt[k].store (lampAt[k].first(), std::memory_order_relaxed);
            shown.bright.store (bulbs.brightness(), std::memory_order_relaxed);
            return;
        }
        float hzLast[4], gains[4];
        hzNow.store (hzLast);
        weightTo.store (gains);
        for (int k = 0; k < 2; ++k)
        {
            shown.hz[k].store (hzLast[2 * k], std::memory_order_relaxed);
            shown.gain[k].store (now.endless ? gains[2 * k] : (k == 0 ? 1.0f : 0.0f), std::memory_order_relaxed);
        }
        shown.sharp.store (sharpIn, std::memory_order_relaxed);
    }

    /** The sweep goes on. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        const auto now = settings();
        const bool isEndless = now.endless, isLamp = pi (style) == lamp;
        const float step = phaseStep (c.bpm, isEndless);
        for (int i = 0; i < n; ++i)
            advancePhase (isEndless, step);
        if (isLamp)
            for (int left = n; left > 0; left -= chunk)
                moveLamp (std::min (chunk, left), step, now);
        if (p (follow) != 0.0f)
            for (int left = n; left > 0; left -= chunk) // in the same steps as process(), or the rounding differs
                playing.update (0.0f, std::min (chunk, left), p (followFall), sr);
        if (isLamp) // the stages are where they would be, or the first note starts with a jump
            lampAt = dsp::lampStages::places (bulbs.conductance() * (now.centre * std::exp2 (4.0f * p (follow) / 100.0f * playing.now()) / builtAt), chainRate.load (std::memory_order_relaxed));
        chains.skip (n);
        level.rest (n, pb (autoGain));
    }

    bool changedSinceV1() const noexcept override { return true; } // D83

    /** Where the sweep is right now, for the rings in the readout. */
    float getGaugePosition() const override { return liveSweep.load (std::memory_order_relaxed); }

    /** What the stages do to a frequency at this very moment, in dB: the left side, without Auto Gain. For the picture. */
    float responseNow (float hz) const
    {
        using C = std::complex<float>;
        const auto s = settings();
        const float at = warped (hz), damp = dampingOf (s), sharpening = shown.sharp.load (std::memory_order_relaxed);
        const C loop = p (feedback) / 100.0f * std::polar (1.0f, -dsp::twoPi * hz / chainRate.load (std::memory_order_relaxed));
        const float only = shown.wetOnly.load (std::memory_order_relaxed);
        C out = 1.0f - only;
        if (isLampOn())
        {
            std::array<float, dsp::lampStages::count> places;
            for (size_t k = 0; k < places.size(); ++k)
                places[k] = shown.lampAt[k].load (std::memory_order_relaxed);
            return dsp::gainToDb (0.5f * std::abs (out + (1.0f + only) * dsp::lampStages::response (places, at, loop)));
        }
        for (int k = 0; k < 2; ++k)
        {
            const float gain = shown.gain[k].load (std::memory_order_relaxed), tuned = shown.hz[k].load (std::memory_order_relaxed);
            if (gain <= 0.0f)
                continue;
            const C plain = std::polar (1.0f, -2.0f * (float) s.stages * std::atan (at / warped (tuned)));
            C sharpened = 1.0f;
            for (int j = 0; j < s.stages / 2 && sharpening > 0.0f; ++j)
            {
                const C jw (0.0f, at / warped (tuned * sectionRatio (s, j)));
                sharpened *= (jw * jw - damp * jw + 1.0f) / (jw * jw + damp * jw + 1.0f);
            }
            const C a = plain / (1.0f - loop * plain), b = sharpened / (1.0f - loop * sharpened);
            out += (1.0f + only) * gain * (a + sharpening * (b - a));
        }
        return dsp::gainToDb (0.5f * std::abs (out));
    }

    /** Where the stages are tuned right now, in Hz. */
    float centreNow() const { return shown.hz[0].load (std::memory_order_relaxed); }
    int numStages() const { return settings().stages; }

    /** The lamp has its own four stages. */
    bool usesControl (int control) const noexcept override { return pi (style) != lamp || (control != stages && control != sharp); }

    /** The Lamp style: is it on, and how bright is the left side's bulb right now, 0 to 1? */
    bool isLampOn() const noexcept { return shown.lamp.load (std::memory_order_relaxed); }
    float lampNow() const noexcept { return shown.bright.load (std::memory_order_relaxed); }

private:
    using Four = dsp::Four; // left and right, twice for the two sweeps of Endless
    struct Settings
    {
        int stages = 4;
        bool endless = false, vintage = true;
        float depth = 0.0f, centre = 0.0f, offset = 0.0f, sharp = 0.0f;
    };
    struct Section { Four g, gStep; float damp = 2.0f, dampStep = 0.0f; };
    static constexpr int chunk = 8, maxSections = 12;
    struct Chain { std::array<Four, 24> z {}; std::array<Four, maxSections> band {}, low {}; Four fb, sharpFb; dsp::lampStages::State lamp; };

    Settings settings() const noexcept
    {
        static constexpr int stageCounts[] { 2, 4, 6, 8, 12, 16, 24 };
        Settings s;
        s.stages = stageCounts[juce::jlimit (0, 6, pi (stages))];
        const int kind = pi (style) == lamp ? otherStyle.load (std::memory_order_relaxed) : pi (style); // what the lamp fades from
        s.endless = kind == endless;
        s.vintage = kind == vintage;
        s.depth = p (depth) / 100.0f;
        s.centre = p (centre);
        s.offset = p (stereo) / 360.0f;
        s.sharp = p (sharp) / 100.0f;
        return s;
    }

    /** How much of a sweep one sample is. */
    float phaseStep (double bpm, bool isEndless) const noexcept
    {
        const float hz = pb (sync) ? (float) (bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate);
        return isEndless ? hz / (float) sr : (float) (hz / sr);
    }

    /** The lamp's sweep goes on by a few samples, `step` of a turn each. */
    void moveLamp (int samples, float step, const Settings& s) noexcept
    {
        swing += (float) samples * step;
        swing -= std::floor (swing);
        bulbs.step (dsp::sineOfTurns ({ swing, swing + s.offset, swing, swing + s.offset }), s.depth, step * (float) sr, (float) samples / (float) sr);
    }

    void advancePhase (bool isEndless, float step) noexcept
    {
        if (isEndless)
        {
            travel += step;
            travel -= std::floor (travel);
            return;
        }
        for (auto& ph : phase)
        {
            ph += step;
            if (ph >= 1.0f)
                ph -= std::floor (ph);
        }
    }

    /** Where the stages are tuned for each lane, in Hz, and how loud each lane is (Endless). */
    void frequencies (const Settings& s, Four& hz, Four& weight) const noexcept
    {
        float f[4], w[4] {};
        for (int v = 0; v < 4; ++v)
        {
            const float side = (v & 1) != 0 ? s.offset : 0.0f;
            if (s.endless)
            {
                // Two phasers swept upward on a saw, half a cycle apart, crossfaded.
                float ph = travel + (v > 1 ? 0.5f : 0.0f) + side;
                ph -= std::floor (ph);
                f[v] = s.centre * std::pow (2.0f, (ph - 0.5f) * 6.0f * std::max (0.2f, s.depth));
                const float loud = std::sin (dsp::pi * ph); // fades in and out at the ends of the sweep
                w[v] = loud * loud;
            }
            else
            {
                float ph = phase[v & 1] + side;
                ph -= std::floor (ph);
                f[v] = v < 2 ? s.centre * std::pow (2.0f, std::sin (dsp::twoPi * ph) * 2.5f * s.depth) : f[v & 1];
            }
        }
        hz = Four::load (f);
        weight = Four::load (w);
    }

    float warped (float hz) const noexcept
    {
        const float fs = chainRate.load (std::memory_order_relaxed);
        return std::tan (dsp::pi * juce::jlimit (20.0f, fs * 0.45f, hz) / fs);
    }
    Four warped (Four hz) const noexcept { return dsp::oneByOne (hz, [this] (float f) { return warped (f); }); }

    Four plainCoefficients (Four hz) const noexcept
    {
        const Four g = warped (hz);
        return g / (1.0f + g);
    }

    static Four runPlain (Chain& chain, Four in, Four g, float fbAmt, const Settings& s) noexcept
    {
        const Four twice = 2.0f * g;
        Four x = in + fbAmt * (s.vintage ? dsp::softClip (chain.fb, 1.5f) : chain.fb);
        for (int k = 0; k < s.stages; ++k)
        {
            // First-order TPT allpass: 2·lp − x, with lp = state + (x − state)·g.
            auto& state = chain.z[(size_t) k];
            const Four apart = x - state, step = apart * twice;
            x = step + (state - apart);
            state += step;
            if (s.vintage) // gentle OTA non-linearity
                x = dsp::softClip (x, 0.9f);
        }
        return chain.fb = x;
    }

    //==============================================================================
    // Sharp: resonant all-passes, one for each pair of stages.
    float dampingOf (const Settings& s) const noexcept { return 2.0f * std::exp2 (-4.0f * s.sharp); } // 1/Q; Q 0.5 to 8

    /** Where section `k` is tuned: apart from the others, more so the sharper they are. */
    static float sectionRatio (const Settings& s, int k) noexcept { return std::exp2 (0.9f * s.sharp * ((float) k - 0.5f * (float) (s.stages / 2 - 1))); }

    void sharpCoefficients (const Settings& s, std::array<Section, maxSections>& c) const noexcept
    {
        Four hz, weight;
        frequencies (s, hz, weight);
        for (int k = 0; k < s.stages / 2; ++k)
        {
            c[(size_t) k].g = warped (hz * sectionRatio (s, k));
            c[(size_t) k].damp = dampingOf (s);
        }
    }

    void sharpTargets (const Settings& s, Four hz, std::array<Section, maxSections>& c, float share) const noexcept
    {
        for (int k = 0; k < s.stages / 2; ++k)
        {
            auto& q = c[(size_t) k];
            q.gStep = (warped (hz * sectionRatio (s, k)) - q.g) * share;
            q.dampStep = (dampingOf (s) - q.damp) * share;
        }
    }

    static Four runSharp (Chain& chain, Four in, std::array<Section, maxSections>& c, float fbAmt, const Settings& s) noexcept
    {
        Four x = in + fbAmt * dsp::softClip (chain.sharpFb, 1.5f);
        for (int k = 0; k < s.stages / 2; ++k)
        {
            auto& q = c[(size_t) k];
            auto& one = chain.band[(size_t) k];
            auto& two = chain.low[(size_t) k];
            const Four damp = q.damp += q.dampStep, g = q.g += q.gStep;
            // The gain must match the tuning on every sample, or fast sweeps blow up.
            const Four bp = (one + g * (x - two)) / (1.0f + g * (g + damp)), lp = two + g * bp;
            one = 2.0f * bp - one;
            two = 2.0f * lp - two;
            x -= 2.0f * damp * bp;
            if (s.vintage)
                x = dsp::softClip (x, 0.9f);
        }
        return chain.sharpFb = x;
    }

    /** Empties the stages from `first` on, and with all of them what goes round. */
    void clearPlain (int first) noexcept
    {
        for (auto& c : chains)
        {
            std::fill (c.z.begin() + first, c.z.end(), Four());
            if (first == 0)
                c.fb = {};
        }
    }
    void clearSharp (int first) noexcept
    {
        for (auto& c : chains)
        {
            std::fill (c.band.begin() + first, c.band.end(), Four());
            std::fill (c.low.begin() + first, c.low.end(), Four());
            if (first == 0)
                c.sharpFb = {};
        }
    }

    double sr = 44100.0;
    dsp::LevelKeeper level;
    dsp::InTurns<Chain> chains;
    std::atomic<float> chainRate { 44100.0f };
    float phase[2] {}, travel = 0.0f;
    float lastFb = 0.0f, sharpIn = 0.0f;
    dsp::Switch plainOn, lampOn, othersOn;
    int stagesHeard = 0;
    dsp::PlayingLevel playing;
    bool fresh = true;
    // Lamp and Vibrato (D150)
    static constexpr float builtAt = 800.0f; // Hz of Center that leaves the lamp's stages where they are
    dsp::Lamp bulbs;
    dsp::lampStages::Places lampAt;
    float swing = 0.0f, lampIn = 0.0f, wetOnly = 0.0f;
    std::atomic<int> otherStyle { vintage };
    std::atomic<float> liveSweep { 0.0f };
    struct { std::atomic<float> hz[2] { 800.0f, 800.0f }, gain[2] { 1.0f, 0.0f }, sharp { 0.0f }, wetOnly { 0.0f }, bright { 0.0f }, lampAt[dsp::lampStages::count] {}; std::atomic<bool> lamp { false }; } shown; // the left side after the last block
};

} // namespace afax
