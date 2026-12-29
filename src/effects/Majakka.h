#pragma once

#include "EffectBase.h"
#include "dsp/Space.h"

namespace afax
{

/** Majakka: a tremolo. A beam goes round, and the sound comes and goes with it.

    Four ways of doing it, after four kinds of old gear:
    - Harmonic: the brown guitar amplifiers around 1960. Lows and highs take turns, so the sound never goes away, and
      the notch where the two cross moves up and down. That is why it is halfway to a phaser.
    - Optical: a small lamp shines on a resistor that turns the sound down. The lamp is on or off and the resistor
      takes its time, longer in the dark: a hard pulse that is open more than it is shut.
    - Tube: the tubes themselves are turned down. The closer to silence, the rougher they get, and loud notes push
      through. The formula is that of two tubes working against each other, with their bias moving.
    - Pan: the sound goes from side to side, as in the stage pianos of 1969. Nothing of a stereo sound gets lost: what
      was on the other side comes along.

    One Beam works out the gains for the sound and for the window. */
class Majakka final : public EffectBase
{
public:
    Majakka() : EffectBase (EffectId::majakka) {}

    enum Style { harmonic, optical, tube, pan };
    enum Flashes { everyTurn, threeOfFour, twoOfFour, threeThreeTwo };
    enum P { style, depth, shape, lean, flashes, rate, sync, note, start, touchSpeed, touchDepth, split, notch, drive, width, level, numParams };

    static constexpr int turnsInPattern = 8; // after this many turns every pattern of Flashes starts again

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (8); // after v1.3.0
        setGroup ("Beam");
        addChoice (g, "style", "Style", { "Harmonic", "Optical", "Tube", "Pan" }, harmonic, true);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 60.0f, Unit::percent, true);
        addFloat (g, "shape", "Shape", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "lean", "Lean", -100.0f, 100.0f, 0.0f, Unit::percent, false);
        addChoice (g, "flashes", "Flashes", { "Every Turn", "3 of 4", "2 of 4", "3-3-2" }, everyTurn, false);
        setGroup ("Turning");
        addFloat (g, "rate", "Speed", 0.05f, 20.0f, 5.0f, Unit::Hz, true, 3.0f);
        addBool (g, "sync", "Sync", false, true);
        addChoice (g, "note", "Note", noteDivisionNames(), 6, true); // 1/8
        addFloat (g, "start", "Start", -180.0f, 180.0f, 0.0f, Unit::degrees, false);
        addFloat (g, "touchspeed", "Touch Speed", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "touchdepth", "Touch Depth", -100.0f, 100.0f, 0.0f, Unit::percent, false);
        setGroup ("Old gear");
        addFloat (g, "split", "Split", 150.0f, 3000.0f, 700.0f, Unit::Hz, false, 700.0f);
        addFloat (g, "notch", "Notch", 0.0f, 100.0f, 60.0f, Unit::percent, false);
        addFloat (g, "drive", "Drive", 0.0f, 100.0f, 25.0f, Unit::percent, false);
        setGroup ("Out");
        addFloat (g, "width", "Width", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, false);
    }

    //==============================================================================
    /** What the beam does to the sound at one moment. */
    struct Light
    {
        dsp::Four gains { 1.0f };                       // the lows on the left and right, then the highs; all the same outside Harmonic
        dsp::Four across { 0.0f };                      // Pan: how much of the right comes to the left, and of the left to the right
        float open = 1.0f;                              // the gain with the beam right at you: gains never go above it

        /** How much of the sound gets through, 0 to 1. In Pan, a sound in the middle is as far open on both sides as it is loud there. */
        dsp::Four through() const noexcept { return (gains + across) / open; }
    };

    /** The turning light: from a place in its turns to gains. The lamp of Optical remembers, so moments have to follow each other. */
    struct Beam
    {
        // Settings, 0 to 1, but Lean from -1 to 1 and Start in turns.
        int style = harmonic, flashes = everyTurn;
        float depth = 0.6f, shape = 0.0f, lean = 0.0f, start = 0.0f, width = 0.0f;
        std::array<float, 2> lit {}; // how far the light has opened the resistor of either side

        /** False while Flashes leaves this turn out. */
        bool isLit (double turns) const noexcept
        {
            constexpr std::uint8_t patterns[] { 0xff, 0x77, 0x33, 0x49 };
            const double turn = turnAt (turns);
            return ((patterns[flashes] >> (int) (turn - turnsInPattern * std::floor (turn / turnsInPattern))) & 1) != 0;
        }

        /** How the light comes and goes: 1 when it points at you, at every whole turn, and -1 when it points away. */
        float wave (double turns) const noexcept
        {
            if (! isLit (turns))
                return -1.0f;
            const float rise = getRise(), x = (float) (pointAt (turns) - turnAt (turns)); // -rise to 1 - rise
            const float v = std::cos (dsp::pi * (x < 0.0f ? x / rise : x / (1.0f - rise)));
            const float k = hardness();
            return v * std::sqrt ((1.0f + k * k) / (1.0f + k * k * v * v));
        }

        /** `turns` is where the beam is and `seconds` how long ago the last call was. */
        Light at (double turns, float seconds) noexcept
        {
            const float d = depth, half = 0.5f * d, v[2] { wave (turns), wave (turns + (style == pan ? 0.0f : 0.5f * width)) };
            const float k2 = juce::square (hardness()), power = k2 < 1.0e-3f ? 0.5f : (1.0f + k2) / k2 * (1.0f - 1.0f / std::sqrt (1.0f + k2)); // the mean of its square
            Light l;
            switch (style)
            {
                case harmonic: // always as loud as the sound itself
                    l.gains = { 1.0f + d * v[0], 1.0f + d * v[1], 1.0f - d * v[0], 1.0f - d * v[1] };
                    l.open = 1.0f / std::sqrt (1.0f + d * d * power);
                    l.gains *= l.open;
                    l.open *= 1.0f + d;
                    break;
                case optical:
                {
                    const float most = 30.0f * d * d / (31.0f - 30.0f * d), quick = 1.0f - 0.7f * shape;
                    float g[2];
                    for (size_t ch = 0; ch < 2; ++ch)
                    {
                        const float lamp = juce::jlimit (0.0f, 1.0f, 0.5f - (v[ch] + 0.3f) * 2.5f);
                        lit[ch] = lamp + std::exp (-seconds / (quick * (lamp > lit[ch] ? 0.004f : 0.016f))) * (lit[ch] - lamp);
                        g[ch] = 1.0f / (1.0f + most * lit[ch] * lit[ch]);
                    }
                    l.open = louder (0.55f + 0.45f * juce::square (1.0f - d));
                    l.gains = l.open * dsp::Four (g[0], g[1], g[0], g[1]);
                    break;
                }
                case tube:
                {
                    l.open = louder (juce::square (1.0f - half) + juce::square (half) * power);
                    const float g[2] { 1.0f - half + half * v[0], 1.0f - half + half * v[1] };
                    l.gains = l.open * dsp::Four (g[0], g[1], g[0], g[1]);
                    break;
                }
                default:
                {
                    // The side that the sound goes away from gets quieter and hands over what it has.
                    const float place = d * v[0], away = std::abs (place), left = std::cos (0.5f * dsp::pi * away), over = std::sin (0.5f * dsp::pi * away);
                    const float keep = std::sqrt (1.0f + over * over) / (1.0f + over);
                    const bool toLeft = place > 0.0f;
                    l.gains = toLeft ? dsp::Four (keep, left, keep, left) : dsp::Four (left, keep, left, keep);
                    l.open = 1.41421356f;
                    l.across = toLeft ? dsp::Four (keep * over, 0.0f) : dsp::Four (0.0f, keep * over);
                    break;
                }
            }
            return l;
        }

    private:
        /** The part of a turn in which it gets louder. */
        float getRise() const noexcept { return 0.5f - 0.45f * lean; }
        /** The harder the shape, the more it is an edge that has to come on the beat, and not the top of a hill. */
        double pointAt (double turns) const noexcept { return turns + start - 0.5 * getRise() * shape; }
        /** The turn whose light this is: from one dark moment to the next. */
        double turnAt (double turns) const noexcept { return std::floor (pointAt (turns) + getRise()); }
        float hardness() const noexcept { return 30.0f * shape * shape; }
        /** Half of the loudness (in dB) that the dark part takes away is given back. */
        static float louder (float meanSquare) noexcept { return 1.0f / std::sqrt (std::sqrt (meanSquare)); }
    };

    //==============================================================================
    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        step = 16 * juce::jlimit (1, 4, juce::roundToInt (sr / 48000.0));
        const double ticks = sr / step;
        glide = 1.0f - dsp::msToCoeff (15.0f, ticks);
        edge = 1.0f - dsp::msToCoeff (edgeMs, ticks);
        fall = dsp::msToCoeff (180.0f, ticks);
    }

    void reset() override
    {
        beam.lit = {};
        turns = 0.0;
        counter = melting = 0;
        snap = true;
        peak = heard = touch = usual = heardFor = 0.0f;
        l1 = l2 = 0.0f;
        outLevel.reset();
        shownTurns.store (0.0);
        for (auto& s : shown)
            s.store (1.0f);
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;
        const dsp::LeftRight sound (b, nch);

        for (int pos = 0, m = 0; pos < n; pos += m)
        {
            if (counter == 0)
                tick (c, pos);
            m = std::min (n - pos, step - counter);
            counter = (counter + m) % step;

            dsp::Four loudest = peak;
            const bool splitting = inBands > 0.0f || inBandsStep > 0.0f, rough = bias > 0.0f, crossing = panning;
            for (int i = pos; i < pos + m; ++i)
            {
                const dsp::Four x = sound[i];
                loudest = dsp::max (loudest, dsp::abs (x));
                gains += gainsStep;
                dsp::Four y;
                if (splitting)
                {
                    inBands += inBandsStep;
                    middle += middleStep;
                    if (freshBands)
                    {
                        freshBands = false;
                        l1 = x;
                        l2 = dsp::firstHalves (x, 0.0f);
                    }
                    // Two low-passes one after the other, two high-passes one after the other, and what neither has.
                    const dsp::Four first = dsp::OnePole::lowPass (x, l1, corner);
                    const dsp::Four both = dsp::firstHalves (first, x - first), second = dsp::OnePole::lowPass (both, l2, corner);
                    const dsp::Four low = second, high = dsp::lastHalves (both - second, 0.0f);
                    const dsp::Four mid = x - low - high;
                    const dsp::Four parts = dsp::firstHalves (x + inBands * (low - x), inBands * high);
                    y = turnedDown (parts, rough);
                    y = y + dsp::lastHalves (y, 0.0f) + middle * mid;
                }
                else
                    y = turnedDown (x, rough);
                if (crossing)
                {
                    across += acrossStep;
                    y = y + across * dsp::swapped (x);
                }
                sound.set (i, y);
            }
            peak = dsp::louder (loudest);
        }
        outLevel.apply (b, n, nch, p (level));
    }

    /** The light goes on turning, by the same steps. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        for (int pos = 0, m = 0; pos < n; pos += m)
        {
            if (counter == 0)
                tick (c, pos);
            m = std::min (n - pos, step - counter);
            counter = (counter + m) % step;
            const float by = (float) m;
            gains += by * gainsStep;
            across += by * acrossStep;
            inBands += by * inBandsStep;
            middle += by * middleStep;
        }
    }

    bool usesControl (int control) const noexcept override
    {
        const int s = pi (style);
        switch (control)
        {
            case rate:
            case touchSpeed: return ! pb (sync);
            case note:       return pb (sync);
            case split:
            case notch:      return s == harmonic;
            case drive:      return s == harmonic || s == tube;
            case width:      return s != pan;
            default:         return true;
        }
    }

    //==============================================================================
    /** Where the beam is, in turns. At a whole one it points at you. Any thread. */
    double getTurns() const noexcept { return shownTurns.load (std::memory_order_relaxed); }
    /** How much gets through right now, 0 to 1: the lows left and right, then the highs. Any thread. */
    float getOpening (int k) const noexcept { return shown[(size_t) k].load (std::memory_order_relaxed); }
    /** Turns per second, with what Touch Speed makes of it. Any thread. */
    float getHz() const noexcept { return shownHz.load (std::memory_order_relaxed); }
    /** The beam as the controls have it now, for a drawing of its whole way round. Message thread. */
    Beam getBeam() const
    {
        Beam now;
        now.style = pi (style);
        now.flashes = pi (flashes);
        now.depth = p (depth) / 100.0f;
        now.shape = p (shape) / 100.0f;
        now.lean = p (lean) / 100.0f;
        now.start = p (start) / 360.0f;
        now.width = p (width) / 100.0f;
        return now;
    }

    juce::String getStatusText() const override
    {
        const auto turning = getHz() < 1.0f ? juce::String (1.0f / std::max (0.01f, getHz()), 1) + " s a turn" : fixed (getHz(), 1) + " turns a second";
        if (pb (sync))
            return "In time, " + turning;
        const float t = p (touchSpeed);
        if (std::abs (t) < 0.5f)
            return turning;
        return turning + (t > 0.0f ? ", faster when you play harder" : ", slower when you play harder");
    }

private:
    static constexpr float edgeMs = 1.0f; // twice: nothing gets louder or quieter faster than this

    /** Goes to where the controls and the beam will be one step from now. */
    void tick (const ProcessContext& c, int pos) noexcept
    {
        const float seconds = (float) (step / sr), g = snap ? 1.0f : glide;
        auto follow = [g] (float& v, float to) { v = std::abs (to - v) < 1.0e-5f ? to : v + g * (to - v); };

        listen (seconds);
        const float touched = p (touchDepth) / 100.0f * touch;
        follow (beam.depth, juce::jlimit (0.0f, 1.0f, p (depth) / 100.0f * (1.0f + touched)));
        follow (beam.shape, p (shape) / 100.0f);
        follow (beam.lean, p (lean) / 100.0f);
        follow (beam.start, p (start) / 360.0f);
        follow (beam.width, p (width) / 100.0f);
        if (beam.style != pi (style)) // one kind of light melts into the other
            melting = juce::roundToInt (0.03 / seconds);
        beam.style = pi (style);
        beam.flashes = pi (flashes);

        double hz;
        if (pb (sync))
        {
            const double length = noteDivisionBeats (pi (note)), perSecond = c.bpm / 60.0;
            hz = perSecond / length;
            turns = (c.beats + pos / sr * perSecond) / length;
        }
        else
        {
            hz = p (rate) * std::exp2 (1.5f * p (touchSpeed) / 100.0f * touch);
            turns += hz * seconds;
        }
        turns -= turnsInPattern * std::floor (turns / turnsInPattern);

        // The edges are rounded below, which takes time. The beam is ahead by as much.
        const auto light = beam.at (turns + hz * (0.002 * edgeMs + seconds), seconds);
        const bool bands = beam.style == harmonic;
        const float k = snap ? 1.0f : melting > 0 ? 0.25f * edge : edge;
        melting = std::max (0, melting - 1);
        auto round = [k] (dsp::Four& a, dsp::Four& b2, dsp::Four to) { a += k * (to - a); b2 += k * (a - b2); };
        round (gainsTo1, gainsTo, light.gains);
        round (acrossTo1, acrossTo, light.across);
        open1 += k * (light.open - open1);
        openNow += k * (open1 - openNow);

        const float bandsWere = inBandsTo, amount = beam.style == harmonic || beam.style == tube ? p (drive) / 100.0f : 0.0f;
        follow (inBandsTo, bands ? 1.0f : 0.0f);
        follow (driveNow, amount);
        follow (cornerHz, p (split));
        const float hollow = p (notch) / 100.0f * beam.depth;
        follow (middleTo, bands ? 1.0f - hollow : 0.0f);
        follow (share, bands ? 1.0f / (1.0f + beam.depth) : 1.0f); // of the highest gain, which both halves have on average
        if (bandsWere <= 0.0f && inBandsTo > 0.0f)
            freshBands = true;
        if (inBandsTo > 0.0f && ! juce::exactlyEqual (cornerHz, cornerWas))
            corner = dsp::OnePole::coefficient (sr, cornerWas = cornerHz);
        bias = 0.5f + 11.5f * driveNow;
        roughness = std::min (1.0f, 20.0f * driveNow);
        if (driveNow <= 0.0f)
            bias = 0.0f;

        const float per = 1.0f / (float) step, midTo = middleTo * share * openNow;
        auto ramp = [&] (auto& now, auto& by, auto to)
        {
            if (snap)
                now = to;
            by = per * (to - now);
        };
        ramp (gains, gainsStep, gainsTo);
        ramp (across, acrossStep, acrossTo);
        ramp (inBands, inBandsStep, inBandsTo);
        ramp (middle, middleStep, midTo);
        if (inBandsTo <= 0.0f && inBands < 1.0e-5f)
            inBands = inBandsStep = 0.0f;
        panning = dsp::largest (dsp::max (dsp::abs (across), dsp::abs (acrossTo))) > 0.0f;
        snap = false;

        shownTurns.store (turns, std::memory_order_relaxed);
        shownHz.store ((float) hz, std::memory_order_relaxed);
        float now[4];
        ((gainsTo + acrossTo) / openNow).store (now);
        for (size_t i = 0; i < 4; ++i)
            shown[i].store (juce::jlimit (0.0f, 1.0f, now[i]), std::memory_order_relaxed);
    }

    /** How hard it is played, against how hard it usually is: -1 to 1 for 9 dB either way. */
    void listen (float seconds) noexcept
    {
        constexpr float quietest = 1.0e-3f;
        heard = std::max (peak, fall * heard);
        peak = 0.0f;
        const float power = heard * heard;
        if (heard > quietest)
        {
            if (power > 0.01f * usual)
            {
                heardFor = std::min (3.0f, heardFor + seconds);
                usual += seconds / heardFor * (power - usual);
            }
            else
                usual *= 1.0f - 0.7f * seconds; // 3 dB a second: the song has got quieter for good
        }
        const float to = usual > 0.0f ? juce::jlimit (-1.0f, 1.0f, (dsp::gainToDb (std::max (heard, quietest)) - 0.5f * dsp::gainToDb (usual)) / 9.0f) : 0.0f;
        touch += glide * (to - touch);
    }

    /** Applies `gains`: as numbers, or with the bias of two tubes that work against each other. Each tube is off below
        its bias and straight above it, with a round bend between, so a sound that is turned down loses its small waves
        first. With the gain at its highest, it is the sound itself. */
    dsp::Four turnedDown (dsp::Four x, bool rough) const noexcept
    {
        const dsp::Four plain = gains * x;
        if (! rough)
            return plain;
        const dsp::Four open = dsp::max (1.0e-4f, dsp::min (1.0f, gains / openNow)), q = (1.0f - open) / open;
        const dsp::Four u = bias * x, bent = dsp::min (40.0f, dsp::max (-40.0f, u)), up = dsp::expOf (bent);
        const dsp::Four y = (openNow / bias) * (0.5f * dsp::logOf ((q + up) / (q + 1.0f / up)) + (u - bent));
        return plain + roughness * (y - plain);
    }

    double sr = 48000.0, turns = 0.0;
    int step = 16, counter = 0, melting = 0;
    bool snap = true, panning = false, freshBands = false;
    Beam beam;
    float glide = 1.0f, edge = 1.0f, fall = 0.0f;

    dsp::Four gains { 1.0f }, gainsStep, gainsTo1 { 1.0f }, gainsTo { 1.0f }, across, acrossStep, acrossTo1, acrossTo;
    float open1 = 1.0f, openNow = 1.0f;
    float inBands = 0.0f, inBandsStep = 0.0f, inBandsTo = 0.0f, middle = 0.0f, middleStep = 0.0f, middleTo = 0.0f, share = 1.0f;
    float driveNow = 0.0f, bias = 0.0f, roughness = 0.0f, cornerHz = 700.0f, cornerWas = 0.0f;
    dsp::Four corner { 0.05f }, l1, l2;

    float peak = 0.0f, heard = 0.0f, touch = 0.0f, usual = 0.0f, heardFor = 0.0f;

    dsp::OutLevel outLevel;
    std::atomic<double> shownTurns { 0.0 };
    std::atomic<float> shownHz { 5.0f };
    std::array<std::atomic<float>, 4> shown {};
};

} // namespace afax
