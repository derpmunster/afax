#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** Splits a signal into the part an effect should work on and the rest.

    target + rest is always the input through one all-pass, so an effect that changes nothing
    leaves nothing but a harmless phase shift, and there is no hole or bump at the split
    points. The frequency range uses Linkwitz-Riley 24 dB/oct crossovers with the low part
    phase-matched to the other two; Mid/Side and Hits/Sustain are exact splits. */
class FocusSplit
{
public:
    enum Part { stereo, mid, side };
    enum When { everything, hits, sustain };

    struct Settings
    {
        float low = 20.0f, high = 20000.0f;
        int part = stereo, when = everything;
    };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
        for (auto* f : { &split1, &split2, &match })
            f->prepare (spec);
        match.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        reset();
    }

    void reset() noexcept
    {
        for (auto* f : { &split1, &split2, &match })
            f->reset();
        fast = slow = 0.0f;
        hitAmount = 0.0f;
        lowNow = highNow = 0.0f;
        untilUpdate = 0;
    }

    /** One stereo sample (pass the same value twice for mono). */
    void process (const Settings& s, const float (&in)[2], float (&target)[2], float (&rest)[2]) noexcept
    {
        if (--untilUpdate <= 0)
        {
            untilUpdate = updateEvery;
            moveFilters (s);
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            float lo, above, hi;
            split1.processSample (ch, in[ch], lo, above);
            split2.processSample (ch, above, target[ch], hi);
            rest[ch] = match.processSample (ch, lo) + hi;
        }

        if (s.part != stereo)
        {
            const float m = 0.5f * (target[0] + target[1]), d = 0.5f * (target[0] - target[1]);
            const bool useMid = s.part == mid;
            target[0] = useMid ? m : d;
            target[1] = useMid ? m : -d;
            rest[0] += useMid ? d : m;
            rest[1] += useMid ? -d : m;
        }

        // A hit is where a quick envelope jumps above a slow one.
        const float level = std::max (std::abs (target[0]), std::abs (target[1]));
        fast = level > fast ? level : level + fastRel * (fast - level);
        slow = level + (level > slow ? slowAtt : slowRel) * (slow - level);
        if (s.when != everything)
        {
            const float want = juce::jlimit (0.0f, 1.0f, (gainToDb (fast + 1.0e-6f) - gainToDb (slow + 1.0e-6f) - 2.0f) / 6.0f);
            hitAmount = want + (want > hitAmount ? hitAtt : hitRel) * (hitAmount - want);
            const float g = s.when == hits ? hitAmount : 1.0f - hitAmount;
            for (int ch = 0; ch < 2; ++ch)
            {
                const float kept = target[ch] * g;
                rest[ch] += target[ch] - kept;
                target[ch] = kept;
            }
        }
    }

private:
    void moveFilters (const Settings& s) noexcept
    {
        const float top = (float) sr * 0.45f;
        const float low = juce::jlimit (20.0f, top * 0.5f, s.low);
        const float high = juce::jlimit (low * 1.2f, top, s.high);
        const float c = 1.0f - std::exp (-(float) updateEvery / (0.01f * (float) sr)); // 10 ms glide
        auto move = [c] (float& now, float to)
        {
            if (now <= 0.0f || std::abs (now / to - 1.0f) < 0.001f)
                now = to;
            else
                now *= std::pow (to / now, c);
        };
        const float l0 = lowNow, h0 = highNow;
        move (lowNow, low);
        move (highNow, high);
        if (! juce::exactlyEqual (l0, lowNow))
            split1.setCutoffFrequency (lowNow);
        if (! juce::exactlyEqual (h0, highNow))
        {
            split2.setCutoffFrequency (highNow);
            match.setCutoffFrequency (highNow);
        }
        if (l0 <= 0.0f)
        {
            fastRel = msToCoeff (30.0f, sr);
            slowAtt = msToCoeff (30.0f, sr);
            slowRel = msToCoeff (150.0f, sr);
            hitAtt = msToCoeff (0.1f, sr);
            hitRel = msToCoeff (40.0f, sr);
        }
    }

    static constexpr int updateEvery = 16;
    double sr = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> split1, split2, match;
    float lowNow = 0.0f, highNow = 0.0f;
    float fast = 0.0f, slow = 0.0f, hitAmount = 0.0f;
    float fastRel = 0, slowAtt = 0, slowRel = 0, hitAtt = 0, hitRel = 0;
    int untilUpdate = 0;
};

} // namespace afax::dsp
