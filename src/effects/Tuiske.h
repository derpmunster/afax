#pragma once

#include "EffectBase.h"
#include "dsp/Space.h"

namespace afax
{

/** Tuiske: lifts what is quiet in the highs and leaves what is loud alone.

    In the 1970s engineers ran voices through one half of a tape noise reduction system, the half that turns the
    quiet parts up, and never through the other one. Four bands listen for themselves here as they did there: the lows,
    the body of a voice, everything above 3 kHz and once more everything above 9 kHz, so the top is lifted twice.

    The sound itself is never turned up or down. A copy of each band is added to it, and the copy gets no louder
    any more once its band is louder than Reach. That is why a breath may come up by 15 dB while a shout next to it
    stays as it was, and why there is no pumping to speak of.

    S Guard: an S is bright and loud, a breath is bright and quiet. While there is an S, the copies step back.
    Hiss Floor: what is quieter than this is noise, and isn't lifted.
    Crush: the whole sound as one band, pressed from both sides towards its usual level. */
class Tuiske final : public EffectBase
{
public:
    Tuiske() : EffectBase (EffectId::tuiske) {}

    enum P { air, presence, body, crush, guard, level, reach, follow, floor, recovery, airFrom, presenceFrom, lows, numParams };
    enum Band { lowBand, bodyBand, presenceBand, airBand, numBands };

    static constexpr float mostAir = 15.0f, mostElsewhere = 12.0f; // dB, at 100 %

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (8); // after v1.3.0
        setGroup ("Lift");
        addFloat (g, "air", "Air", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "presence", "Presence", 0.0f, 100.0f, 20.0f, Unit::percent, true);
        addFloat (g, "body", "Body", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "crush", "Crush", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "guard", "S Guard", 0.0f, 100.0f, 60.0f, Unit::percent, true);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
        setGroup ("What is quiet");
        addFloat (g, "reach", "Reach", -60.0f, 0.0f, -32.0f, Unit::dB, false);
        addBool (g, "follow", "Follow Level", true, false);
        addFloat (g, "floor", "Hiss Floor", -100.0f, -40.0f, -66.0f, Unit::dB, false);
        addFloat (g, "recovery", "Recovery", 20.0f, 500.0f, 80.0f, Unit::ms, false, 100.0f);
        setGroup ("Bands");
        addFloat (g, "airfreq", "Air From", 5000.0f, 14000.0f, 9000.0f, Unit::Hz, false);
        addFloat (g, "presencefreq", "Presence From", 1500.0f, 5000.0f, 3000.0f, Unit::Hz, false);
        addFloat (g, "lows", "Lows", 0.0f, 100.0f, 0.0f, Unit::percent, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        window = juce::roundToInt (0.01 * sr);
        rise = perBand (sr, 8.0f, 4.0f, 2.0f, 1.5f);
        settle = 1.0f - dsp::msToCoeff (1.0f, sr);
        fastRise = dsp::msToCoeff (0.5f, sr);
        fastFall = dsp::msToCoeff (15.0f, sr);
        guardRise = dsp::msToCoeff (1.5f, sr);
        guardFall = dsp::msToCoeff (25.0f, sr);
        crushRise = dsp::msToCoeff (0.1f, sr);
        duck = 1.0f - dsp::msToCoeff (0.25f, sr);
        for (auto& lift : wanted)
            lift.prepare (sr, 15.0f);
        for (auto* glide : { &crushNow, &guardAmount, &shiftNow, &reachNow, &floorNow })
            glide->prepare (sr, 15.0f);
        const float lowEdge = dsp::OnePole::coefficient (sr, lowsBelow), voice = dsp::OnePole::coefficient (sr, 300.0f), top = dsp::OnePole::coefficient (sr, 2500.0f);
        lowsG = lowEdge;
        voiceG = { voice, top };
        reset();
    }

    void reset() override
    {
        s1 = s2 = lowState = bodyState = levels = lifts = 0.0f;
        voiceLow = voiceTop = hiss1 = hiss2 = 0.0f;
        bright = dark = guarding = crushLevel = 0.0f;
        crushGain = 1.0f;
        collected = 0.0;
        collecting = 0;
        usual = heardFor = 0.0f;
        presenceHz = airHz = 0.0f; // the knobs' places are taken over without a glide
        outLevel.reset();
        for (auto& l : liftNow)
            l.store (0.0f);
        guardNow.store (0.0f);
        crushDb.store (0.0f);
        travelled.store (0.0f);
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;
        const dsp::LeftRight sound (b, nch);

        const float lift[numBands] { mostLift (lowBand), mostLift (bodyBand), mostLift (presenceBand), mostLift (airBand) };
        const float crushTo = p (crush) / 100.0f, guardTo = p (guard) / 100.0f;
        if (airHz <= 0.0f)
        {
            tune (p (presenceFrom), p (airFrom));
            for (size_t k = 0; k < numBands; ++k)
                wanted[k].snap (lift[k]);
            crushNow.snap (crushTo);
            guardAmount.snap (guardTo);
            shiftNow.snap (shift());
            reachNow.snap (dsp::dbToGain (p (reach)));
            floorNow.snap (dsp::dbToGain (p (floor)));
        }

        const float recoveryMs = p (recovery);
        const dsp::Four fall = perBand (sr, 3.0f * recoveryMs, 1.5f * recoveryMs, recoveryMs, recoveryMs);
        const float crushFall = dsp::msToCoeff (recoveryMs, sr);
        const float reachTo = dsp::dbToGain (p (reach)), floorTo = dsp::dbToGain (p (floor));
        float shiftTo = shift(), mostGuard = 0.0f;
        dsp::Four mostLifted = 0.0f;
        bool crushing = false;

        for (int i = 0; i < n; ++i)
        {
            if (i % piece == 0)
                glideTo (p (presenceFrom), p (airFrom), std::min (piece, n - i));

            const dsp::Four x = sound[i];
            float left, right;
            x.store (left, right);
            if (listen (0.5f * (left * left + right * right)))
                shiftTo = shift();
            const float shifted = shiftNow.next (shiftTo), quiet = shifted * reachNow.next (reachTo), noise = shifted * floorNow.next (floorTo);

            // The bands. Added to the sound itself, none of them takes anything away anywhere, however much is added.
            const dsp::Four low = dsp::OnePole::lowPass (x, lowState, lowsG);
            const dsp::Four middle = dsp::OnePole::lowPass (x - low, bodyState, bodyG);
            const dsp::Four both = dsp::firstHalves (x, x), v3 = both - s2; // Presence left and right, Air left and right
            const dsp::Four v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            const dsp::Four high = both - (root2 - slope) * v1 - v2;

            // How loud each one is, on the louder side.
            const dsp::Four now = dsp::pairPeaks (dsp::firstHalves (dsp::abs (low), dsp::abs (middle)), dsp::abs (high));
            levels = now + dsp::choose (now > levels, rise, fall) * (levels - now);

            // S or breath?
            const dsp::Four mono = 0.5f * (left + right);
            const float voiced = (dsp::OnePole::lowPass (mono, voiceTop, voiceG.top) - dsp::OnePole::lowPass (mono, voiceLow, voiceG.low)).first();
            const dsp::Four above1 = mono - dsp::OnePole::lowPass (mono, hiss1, hissG), above2 = above1 - dsp::OnePole::lowPass (above1, hiss2, hissG);
            bright = followed (bright, std::abs (above2.first()), fastRise, fastFall);
            dark = followed (dark, std::abs (voiced), fastRise, fastFall);
            const float share = juce::jlimit (0.0f, 1.0f, (bright / (bright + dark + 1.0e-9f) - 0.4f) * 4.0f);
            const float loud = juce::square (bright * bright), line = 0.2f * juce::square (quiet * quiet);
            const float isS = share * share * (3.0f - 2.0f * share) * loud / (loud + line + 1.0e-20f);
            guarding = followed (guarding, isS, guardRise, guardFall);
            const float held = guardAmount.next (guardTo) * guarding;

            const dsp::Four most (wanted[0].next (lift[0]), wanted[1].next (lift[1]), wanted[2].next (lift[2]), wanted[3].next (lift[3]));
            const dsp::Four power = levels * levels;
            const dsp::Four hold (1.0f, 1.0f, 1.0f - held, 1.0f - held);
            const dsp::Four to = hold * most * quiet / (quiet + levels) * power / (power + noise * noise);
            lifts += settle * (to - lifts);
            mostLifted = dsp::max (mostLifted, lifts);
            mostGuard = std::max (mostGuard, held);

            float by[4];
            lifts.store (by);
            dsp::Four y = x + by[lowBand] * low + by[bodyBand] * middle + by[presenceBand] * high + by[airBand] * dsp::lastHalves (high, high);

            // One band, from both sides.
            const float pressed = crushNow.next (crushTo);
            if (pressed > 0.0f || std::abs (crushGain - 1.0f) > 1.0e-6f)
            {
                crushing = true;
                float l, r;
                y.store (l, r);
                crushLevel = followed (crushLevel, std::max (std::abs (l), std::abs (r)), crushRise, crushFall);
                const float middleLevel = usualPeak * shifted;
                const float from = std::max (crushLevel, 0.05f * middleLevel), e2 = crushLevel * crushLevel;
                const float hiss = 16.0f * noise * noise; // there is more of it in the whole sound than in one band
                float more = (dsp::expOf (-0.85f * pressed * dsp::logOf (from / middleLevel)).first() - 1.0f) * e2 / (e2 + hiss);
                if (more > 0.0f)
                    more *= 1.0f - held; // nor does it bring up an S
                const float target = 1.0f + more;
                crushGain += (target < crushGain ? duck : settle) * (target - crushGain);
                // The first wave of a hit after a pause mustn't get through at the gain of the pause.
                const float peak = std::max (std::abs (l), std::abs (r)), ceiling = std::max (peak, 2.5f * middleLevel);
                if (crushGain * peak > ceiling)
                    crushGain = ceiling / peak;
                y = crushGain * y;
            }
            else
            {
                crushGain = 1.0f;
                crushLevel = 0.0f;
            }
            sound.set (i, y);
        }
        outLevel.apply (b, n, nch, p (level));

        // For the window: readings that rise at once and fall like a meter.
        const float down = std::exp (-(float) n / (0.12f * (float) sr));
        float most[4];
        mostLifted.store (most);
        for (size_t k = 0; k < numBands; ++k)
            liftNow[k].store (std::max (most[k], down * liftNow[k].load()));
        guardNow.store (std::max (mostGuard, down * guardNow.load()));
        crushDb.store (crushing ? dsp::gainToDb (crushGain) : 0.0f);
        travelled.store (std::fmod (travelled.load() + getWind() * (float) n / (float) sr, 1000.0f));
    }

    double getTailSeconds() const override { return 0.2; }
    bool canRest() const noexcept override { return std::max (dsp::largest (levels), dsp::largest (lifts)) + crushLevel + guarding < 1.0e-6f && std::abs (crushGain - 1.0f) < 1.0e-6f; }
    void rest (const ProcessContext& c) noexcept override
    {
        for (int i = 0; i < c.main.getNumSamples(); ++i)
            listen (0.0f);
        const float down = std::exp (-(float) c.main.getNumSamples() / (0.12f * (float) sr));
        for (auto& l : liftNow)
            l.store (down * l.load());
        guardNow.store (down * guardNow.load());
    }

    //==============================================================================
    /** What is added at a frequency, in dB: right now, or at most, for the quietest sounds. Any thread. */
    float liftAt (float hz, bool atMost) const noexcept
    {
        using C = std::complex<float>;
        auto above = [hz] (float corner)
        {
            const C s (0.0f, hz / corner);
            return (s * s + slope * s) / (s * s + root2 * s + 1.0f);
        };
        auto pole = [hz] (float corner) { return 1.0f / C (1.0f, hz / corner); };
        const C low = pole (lowsBelow), bands[numBands] { low, (1.0f - low) * pole (p (presenceFrom)), above (p (presenceFrom)), above (p (airFrom)) };
        C sum = 1.0f;
        for (size_t k = 0; k < numBands; ++k)
            sum += bands[k] * (atMost ? mostLift ((Band) k) : liftNow[k].load());
        return dsp::gainToDb (std::abs (sum));
    }

    /** How hard it blows: what is added at the very top right now, 0 to 1. Any thread. */
    float getWind() const noexcept { return juce::jlimit (0.0f, 1.0f, dsp::gainToDb (1.0f + liftNow[presenceBand].load() + liftNow[airBand].load()) / 18.0f); }
    /** How far the snow has flown so far. It stands still when nothing is lifted. */
    float getTravelled() const noexcept { return travelled.load(); }
    /** 0 to 1: how much of the lift S Guard holds back right now. */
    float getGuard() const noexcept { return guardNow.load(); }
    /** What Crush does to the whole sound right now, in dB. */
    float getCrushDb() const noexcept { return crushDb.load(); }

    juce::String getStatusText() const override
    {
        const float top = liftAt (14000.0f, false);
        juce::String text ("+" + fixed (std::max (0.0f, top), 1) + " dB of air");
        if (getGuard() > 0.25f)
            text << ", holding back an S";
        else if (p (crush) >= 0.5f)
            text << ", crush " << (getCrushDb() >= 0.05f ? "+" : "") << fixed (getCrushDb(), 1) << " dB";
        return text;
    }

private:
    static constexpr int piece = 16;            // samples between two looks at the frequencies
    static constexpr float lowsBelow = 100.0f;  // Hz
    static constexpr float root2 = 1.41421356f;
    static constexpr float slope = 0.7f;        // between a plain high-pass and a shelf: steep, and still without a dip below it
    static constexpr float usualRms = 0.1f;     // -20 dB: the sound that Reach and Hiss Floor are meant for
    static constexpr float usualPeak = 0.25f;   // and how high its waves are

    static dsp::Four perBand (double rate, float a, float b, float c, float d) noexcept
    {
        return { dsp::msToCoeff (a, rate), dsp::msToCoeff (b, rate), dsp::msToCoeff (c, rate), dsp::msToCoeff (d, rate) };
    }
    static float followed (float was, float now, float up, float down) noexcept { return now + (now > was ? up : down) * (was - now); }

    /** How much of a band's copy is added to a quiet sound, as a gain. */
    float mostLift (Band k) const noexcept
    {
        constexpr P knobs[] { lows, body, presence, air };
        return dsp::dbToGain ((k == airBand ? mostAir : mostElsewhere) * p (knobs[k]) / 100.0f) - 1.0f;
    }

    /** Follow Level: a voice recorded 10 dB lower is judged 10 dB lower. */
    float shift() const noexcept { return pb (follow) && usual > 0.0f ? juce::jlimit (0.03f, 4.0f, std::sqrt (usual) / usualRms) : 1.0f; }

    /** Finds out how loud the sound usually is: an average over the last seconds of playing, without the pauses. True
        once every hundredth of a second, when there is something new. */
    bool listen (float power) noexcept
    {
        collected += power;
        if (++collecting < window)
            return false;
        const float now = (float) (collected / window);
        collected = 0.0;
        collecting = 0;
        if (now < 1.0e-6f) // -60 dB
            return true;
        if (now > 0.01f * usual)
        {
            heardFor = std::min (3.0f, heardFor + 0.01f);
            usual += 0.01f / heardFor * (now - usual);
        }
        else
            usual *= 0.993f; // 3 dB a second: the song has got quieter for good
        return true;
    }

    void glideTo (float presenceTo, float airTo, int samples) noexcept
    {
        if (std::abs (presenceTo - presenceHz) + std::abs (airTo - airHz) < 0.01f)
            return;
        const float k = 1.0f - std::exp (-(float) samples / (0.02f * (float) sr));
        tune (presenceHz * std::pow (presenceTo / presenceHz, k), airHz * std::pow (airTo / airHz, k));
    }

    void tune (float presenceTo, float airTo) noexcept
    {
        presenceHz = presenceTo;
        airHz = airTo;
        auto g = [this] (float hz) { return std::tan (dsp::pi * std::min (hz, 0.45f * (float) sr) / (float) sr); };
        const dsp::Four corner (g (presenceHz), g (presenceHz), g (airHz), g (airHz));
        a1 = 1.0f / (1.0f + corner * (corner + root2));
        a2 = corner * a1;
        a3 = corner * a2;
        bodyG = dsp::OnePole::coefficient (sr, presenceHz);
        hissG = dsp::OnePole::coefficient (sr, 5000.0f);
    }

    double sr = 48000.0;
    float presenceHz = 0.0f, airHz = 0.0f;

    // The bands: Presence and Air in one filter, left and right.
    dsp::Four a1, a2, a3, s1, s2;
    dsp::Four lowsG, bodyG, lowState, bodyState;
    dsp::Four rise, levels, lifts; // Lows, Body, Presence, Air
    std::array<dsp::Glide, numBands> wanted;
    dsp::Glide shiftNow, reachNow, floorNow, crushNow, guardAmount;
    float settle = 1.0f;

    // S Guard.
    struct { dsp::Four low, top; } voiceG;
    dsp::Four hissG, voiceLow, voiceTop, hiss1, hiss2;
    float bright = 0.0f, dark = 0.0f, guarding = 0.0f, fastRise = 0.0f, fastFall = 0.0f, guardRise = 0.0f, guardFall = 0.0f;

    // Crush.
    float crushLevel = 0.0f, crushGain = 1.0f, crushRise = 0.0f, duck = 1.0f;

    // Follow Level.
    double collected = 0.0;
    int window = 480, collecting = 0;
    float usual = 0.0f, heardFor = 0.0f; // as a power; seconds

    dsp::OutLevel outLevel;
    std::array<std::atomic<float>, numBands> liftNow {};
    std::atomic<float> guardNow { 0.0f }, crushDb { 0.0f }, travelled { 0.0f };
};

} // namespace afax
