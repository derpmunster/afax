#include "EffectHost.h"

namespace afax
{

EffectHost::EffectHost (std::vector<std::unique_ptr<Effect>> effectsIn) : effects (std::move (effectsIn))
{
    jassert ((int) effects.size() == numEffects && numEffects <= 32);
    for (int i = 0; i < (int) effects.size(); ++i) // an added effect has only one, which is always the active one
        if (effects[(size_t) i] != nullptr)
        {
            activeIndex.store (i);
            break;
        }
}

void EffectHost::prepareToPlay (const juce::dsp::ProcessSpec& newSpec, int selected)
{
    const juce::SpinLock::ScopedLockType lock (serviceLock);

    for (int i = 0; i < (int) effects.size(); ++i)
        if (i != selected && isPrepared (i))
            effects[(size_t) i]->release();

    spec = newSpec;
    specValid = true;

    effects[(size_t) selected]->prepare (spec);
    effects[(size_t) selected]->reset();

    prepared.store (bit (selected));
    claimed.store (bit (selected));
    activeIndex.store (selected);
    fadingFrom = -1;
    fadeTotal = juce::jmax (1, juce::roundToInt (spec.sampleRate * fadeSeconds));
    fadeDone = 0;
}

void EffectHost::releaseAll()
{
    const juce::SpinLock::ScopedLockType lock (serviceLock);
    for (int i = 0; i < (int) effects.size(); ++i)
        if (isPrepared (i))
            effects[(size_t) i]->release();
    prepared.store (0);
    claimed.store (0);
    specValid = false;
}

void EffectHost::service (int target)
{
    const juce::SpinLock::ScopedLockType lock (serviceLock);
    if (! specValid)
        return;

    target = juce::jlimit (0, (int) effects.size() - 1, target);

    if (! isPrepared (target))
    {
        effects[(size_t) target]->prepare (spec);
        effects[(size_t) target]->reset();
        prepared.fetch_or (bit (target));
    }

    for (int i = 0; i < (int) effects.size(); ++i)
    {
        if (i == target || ! isPrepared (i))
            continue;

        // Unprepare first, then check whether the audio thread holds a claim.
        prepared.fetch_and (~bit (i));
        if ((claimed.load() & bit (i)) != 0)
        {
            prepared.fetch_or (bit (i)); // still in use: keep it
            continue;
        }
        effects[(size_t) i]->release();
    }
}

void EffectHost::resetActive() noexcept
{
    if (const int active = activeIndex.load(); isPrepared (active))
        effects[(size_t) active]->reset();
}

bool EffectHost::canRest (int target) const noexcept
{
    return fadingFrom < 0 && target == activeIndex.load() && effects[(size_t) target]->canRest();
}

int EffectHost::getNumPrepared() const noexcept
{
    int n = 0;
    for (auto p = prepared.load(); p != 0; p &= p - 1)
        ++n;
    return n;
}

void EffectHost::process (const ProcessContext& context, int target, bool nonRealtime,
                          juce::AudioBuffer<float>& scratch) noexcept
{
    auto& buffer = context.main;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    int active = activeIndex.load();

    if (target != active && fadingFrom < 0)
    {
        if (nonRealtime)
            service (target); // offline render: switch immediately, blocking is fine

        // Claim first, then check that it is ready (see class comment).
        claimed.fetch_or (bit (target));
        if (isPrepared (target))
        {
            effects[(size_t) target]->reset();
            fadingFrom = active;
            active = target;
            activeIndex.store (active);
            fadeDone = 0;
        }
        else
        {
            claimed.fetch_and (~bit (target)); // not ready yet: keep the current effect
        }
    }

    if (fadingFrom < 0)
    {
        effects[(size_t) active]->process (context);
        return;
    }

    for (int ch = 0; ch < numChannels; ++ch)
        scratch.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    juce::AudioBuffer<float> oldView (scratch.getArrayOfWritePointers(), numChannels, numSamples);
    effects[(size_t) fadingFrom]->process (context.with (oldView));
    effects[(size_t) active]->process (context);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* out = buffer.getWritePointer (ch);
        const auto* old = oldView.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float t = juce::jmin (1.0f, (float) (fadeDone + i) / (float) fadeTotal);
            out[i] = old[i] + t * (out[i] - old[i]);
        }
    }

    fadeDone += numSamples;
    if (fadeDone >= fadeTotal)
    {
        claimed.fetch_and (~bit (fadingFrom)); // the service thread may now release it
        fadingFrom = -1;
    }
}

} // namespace afax
