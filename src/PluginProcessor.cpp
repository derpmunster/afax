#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace afax
{

namespace
{
    const juce::Identifier extrasType { "EXTRAS" };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

    juce::StringArray effectChoiceNames()
    {
        juce::StringArray names;
        for (const auto& info : getAllEffects())
            names.add (utf8 (getFullDisplayName (info.id)));
        return names;
    }

    juce::String dbString (float v, int) { return juce::String (v, 1) + " dB"; }
    juce::String percentString (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }

    float blockPeak (const juce::AudioBuffer<float>& b, int ch, int n)
    {
        return ch < b.getNumChannels() ? b.getMagnitude (ch, 0, n) : 0.0f;
    }

    void storeMax (std::atomic<float>& a, float v)
    {
        // Editor reads and decays these; keep the highest peak since its last read.
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout AfaxProcessor::createLayout (
    std::vector<std::unique_ptr<Effect>>& fx)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto global = std::make_unique<AudioProcessorParameterGroup> ("global", "Global", "|");
    global->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::effect, 1 }, "Effect",
                                                              effectChoiceNames(), 0));

    const NormalisableRange<float> gainRange { -24.0f, 24.0f, 0.01f };
    global->addChild (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::inGain, 1 }, "Input Gain", gainRange, 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbString)));
    global->addChild (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::outGain, 1 }, "Output Gain", gainRange, 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbString)));
    global->addChild (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix", NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percentString)));
    global->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));
    global->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::delta, 1 }, "Delta", false));
    global->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::gainMatch, 1 }, "Level Match", false));
    layout.add (std::move (global));

    // One folder per effect in the host's parameter list.
    for (auto& e : fx)
    {
        const auto& info = e->getInfo();
        auto group = std::make_unique<AudioProcessorParameterGroup> (
            String (info.key.data(), info.key.size()), utf8 (getFullDisplayName (info.id)), "|");
        e->addParameters (*group);
        if (group->getParameters (false).size() > 0)
            layout.add (std::move (group));
    }

    return layout;
}

AfaxProcessor::AfaxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      host (createAllEffects()),
      state (*this, nullptr, "AFAX", createLayout (host.all()))
{
    effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    inGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::inGain));
    outGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::outGain));
    mixParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::mix));
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::bypass));
    deltaParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::delta));
    gainMatchParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::gainMatch));
    jassert (effectParam && inGainParam && outGainParam && mixParam && bypassParam && deltaParam && gainMatchParam);

    for (auto& e : host.all())
        e->attach (state);

    startTimerHz (20);
}

AfaxProcessor::~AfaxProcessor()
{
    stopTimer();
}

EffectId AfaxProcessor::getSelectedEffect() const noexcept
{
    return static_cast<EffectId> (juce::jlimit (0, numEffects - 1, effectParam->getIndex()));
}

bool AfaxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.inputBuses[1];
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void AfaxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto mainChannels = getMainBusNumOutputChannels();
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) mainChannels };

    host.prepareToPlay (spec, (int) getSelectedEffect());

    dryBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);
    dryDelay.setMaxSamples ((int) std::ceil (sampleRate * 0.05) + 64, juce::jmax (1, mainChannels));
    fadeBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);

    constexpr double smoothing = 0.02;
    for (auto* s : { &mix, &wetAmount, &deltaAmount })
        s->reset (sampleRate, smoothing);
    inGain.reset (sampleRate, smoothing);
    outGain.reset (sampleRate, smoothing);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inGainParam->get()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outGainParam->get()));
    mix.setCurrentAndTargetValue (mixParam->get() / 100.0f);
    wetAmount.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setCurrentAndTargetValue (deltaParam->get() ? 1.0f : 0.0f);
    matchGain.reset (sampleRate, 0.2);
    matchGain.setCurrentAndTargetValue (1.0f);
    matchDryPow = matchFxPow = 0.0;
    levelMatchDb.store (0.0f);

    setLatencySamples (host.get (host.getActiveIndex()).getLatencySamples());
}

void AfaxProcessor::releaseResources()
{
    host.releaseAll();
}

void AfaxProcessor::serviceEffects()
{
    host.service ((int) getSelectedEffect());
    const int active = host.getActiveIndex();
    if (host.isPrepared (active))
        host.get (active).messageThreadTick (state);

    const int latency = host.get (host.getActiveIndex()).getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

double AfaxProcessor::getTailLengthSeconds() const
{
    return host.get (host.getActiveIndex()).getTailSeconds();
}

void AfaxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto main = getBusBuffer (buffer, true, 0);
    juce::AudioBuffer<float> sidechainStorage;
    const juce::AudioBuffer<float>* sidechain = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled() && getBus (true, 1)->getNumberOfChannels() > 0)
    {
        sidechainStorage = getBusBuffer (buffer, true, 1);
        sidechain = &sidechainStorage;
    }

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;

    // Hosts may send blocks larger than announced; process in chunks so
    // scratch buffers are never reallocated on the audio thread.
    const int maxChunk = juce::jmax (1, dryBuffer.getNumSamples());
    const int numSamples = main.getNumSamples();
    for (int pos = 0; pos < numSamples; pos += maxChunk)
    {
        const int len = juce::jmin (maxChunk, numSamples - pos);
        juce::AudioBuffer<float> mainChunk (main.getArrayOfWritePointers(), main.getNumChannels(), pos, len);
        if (sidechain != nullptr)
        {
            juce::AudioBuffer<float> scChunk (sidechainStorage.getArrayOfWritePointers(), sidechainStorage.getNumChannels(), pos, len);
            processChunk (mainChunk, &scChunk, bpm);
        }
        else
        {
            processChunk (mainChunk, nullptr, bpm);
        }
    }
}

void AfaxProcessor::processChunk (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* sidechain, double bpm)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        storeMax (meters.inPeak[ch], blockPeak (buffer, ch, numSamples));

    inGain.setTargetValue (juce::Decibels::decibelsToGain (inGainParam->get()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outGainParam->get()));
    mix.setTargetValue (mixParam->get() / 100.0f);
    wetAmount.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setTargetValue (deltaParam->get() && ! bypassParam->get() ? 1.0f : 0.0f);

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // Input gain drives the effect only, so Mix 0 % is the untouched dry signal.
    if (inGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = inGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else
    {
        buffer.applyGain (inGain.getTargetValue());
    }

    host.process ({ buffer, sidechain, bpm }, (int) getSelectedEffect(), isNonRealtime(), fadeBuffer);

    // Delay the dry copy by the active effect's latency so Mix, Delta and Bypass stay phase-aligned.
    const int latency = juce::jlimit (0, dryDelay.capacity() - 4, host.get (host.getActiveIndex()).getLatencySamples());
    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* d = dryBuffer.getWritePointer (ch);
            dryDelay.push (ch, d[i]);
            if (latency > 0)
                d[i] = dryDelay.readInt (ch, latency);
        }
        dryDelay.advance();
    }

    updateLevelMatch (buffer, numSamples, numChannels);

    // blend = dry + wet·(fx·match − dry);  delta = blend − dry;  out = (delta mode ? delta : blend) · outGain.
    // Output gain applies after the blend, so it sets the level of the whole signal.
    for (int i = 0; i < numSamples; ++i)
    {
        const float wet = mix.getNextValue() * wetAmount.getNextValue();
        const float d = deltaAmount.getNextValue();
        const float og = outGain.getNextValue();
        const float mg = matchGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const float dry = dryBuffer.getReadPointer (ch)[i];
            const float diff = wet * (out[i] * mg - dry);
            out[i] = (dry * (1.0f - d) + diff) * og;
        }
    }

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        storeMax (meters.outPeak[ch], blockPeak (buffer, ch, numSamples));
}

void AfaxProcessor::updateLevelMatch (const juce::AudioBuffer<float>& fx, int numSamples, int numChannels)
{
    // Level Match keeps the processed signal as loud as the input (slow RMS, ±24 dB),
    // so Bypass and A/B comparisons judge the sound rather than the volume.
    double dryPow = 0.0, fxPow = 0.0;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* dr = dryBuffer.getReadPointer (ch);
        const auto* fr = fx.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            dryPow += (double) dr[i] * dr[i];
            fxPow += (double) fr[i] * fr[i];
        }
    }
    const double count = (double) juce::jmax (1, numSamples * numChannels);
    const double a = 1.0 - std::exp (-(double) numSamples / (1.5 * getSampleRate()));
    matchDryPow += a * (dryPow / count - matchDryPow);
    matchFxPow += a * (fxPow / count - matchFxPow);

    if (! gainMatchParam->get())
        matchGain.setTargetValue (1.0f);
    else if (matchDryPow > 1.0e-8 && matchFxPow > 1.0e-10) // hold the last value through silence
        matchGain.setTargetValue ((float) juce::jlimit (1.0 / 16.0, 16.0, std::sqrt (matchDryPow / matchFxPow)));
    levelMatchDb.store (juce::Decibels::gainToDecibels (matchGain.getTargetValue()), std::memory_order_relaxed);
}

void AfaxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", stateVersion, nullptr);
    tree.setProperty ("pluginVersion", AFAX_VERSION_STRING, nullptr);

    // Editor-side settings that are not parameters.
    juce::ValueTree extras (extrasType);
    extras.setProperty ("uiAdvanced", uiAdvanced.load(), nullptr);
    extras.setProperty ("preset", presets.getCurrentName(), nullptr);
    extras.appendChild (lines.toValueTree(), nullptr);
    tree.appendChild (extras, nullptr);

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void AfaxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (state.state.getType()))
        {
            // Parameters added after a project was saved take their default, except
            // these, which keep the old sound: projects from before v0.5.0 had no Auto
            // Gain on MultiKompro or Suodatin, so it stays off for them.
            struct LegacyDefault { const char* id; float value; };
            static constexpr LegacyDefault legacyDefaults[] { { "moltibandi.autogain", 0.0f }, { "suodatin.autogain", 0.0f } };
            for (const auto& ld : legacyDefaults)
                if (! tree.getChildWithProperty ("id", ld.id).isValid())
                {
                    juce::ValueTree param ("PARAM");
                    param.setProperty ("id", ld.id, nullptr);
                    param.setProperty ("value", ld.value, nullptr);
                    tree.appendChild (param, nullptr);
                }
            auto extras = tree.getChildWithName (extrasType);
            if (extras.isValid())
                tree.removeChild (extras, nullptr);
            uiAdvanced.store ((bool) extras.getProperty ("uiAdvanced", tree.getProperty ("uiAdvanced", false)));
            tree.removeProperty ("uiAdvanced", nullptr);
            presets.setCurrentName (extras.getProperty ("preset", PresetManager::defaultName).toString());
            lines.fromValueTree (extras.getChildWithName ("LINES"));
            state.replaceState (tree);
        }
    }
}

juce::AudioProcessorEditor* AfaxProcessor::createEditor()
{
    return new AfaxEditor (*this);
}

} // namespace afax

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new afax::AfaxProcessor();
}
