#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace afax
{

namespace
{
    juce::StringArray effectChoiceNames()
    {
        juce::StringArray names;
        for (const auto& info : getAllEffects())
        {
            const auto full = getFullDisplayName (info.id);
            names.add (juce::String::fromUTF8 (full.data(), (int) full.size()));
        }
        return names;
    }

    juce::String dbString (float v, int) { return juce::String (v, 1) + " dB"; }
    juce::String percentString (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout AfaxProcessor::createLayout (
    std::vector<std::unique_ptr<Effect>>& fx)
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::effect, 1 }, "Effect",
                                                        effectChoiceNames(), 0));

    const NormalisableRange<float> gainRange { -24.0f, 24.0f, 0.01f };
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::inGain, 1 }, "Input Gain", gainRange, 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbString)));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::outGain, 1 }, "Output Gain", gainRange, 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbString)));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix", NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percentString)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));

    for (auto& e : fx)
        e->addParameters (layout);

    return layout;
}

AfaxProcessor::AfaxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      effects (createAllEffects()),
      state (*this, nullptr, "AFAX", createLayout (effects))
{
    effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    inGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::inGain));
    outGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::outGain));
    mixParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::mix));
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::bypass));
    jassert (effectParam && inGainParam && outGainParam && mixParam && bypassParam);

    for (auto& e : effects)
        e->attach (state);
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
    return layouts.getMainInputChannelSet() == out;
}

void AfaxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto channels = (juce::uint32) juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, channels };

    for (auto& e : effects)
    {
        e->prepare (spec);
        e->reset();
    }

    dryBuffer.setSize ((int) channels, samplesPerBlock, false, false, true);
    fadeBuffer.setSize ((int) channels, samplesPerBlock, false, false, true);

    constexpr double smoothing = 0.02;
    inGain.reset (sampleRate, smoothing);
    outGain.reset (sampleRate, smoothing);
    mix.reset (sampleRate, smoothing);
    wetAmount.reset (sampleRate, smoothing);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inGainParam->get()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outGainParam->get()));
    mix.setCurrentAndTargetValue (mixParam->get() / 100.0f);
    wetAmount.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    activeIndex = (int) getSelectedEffect();
    fadingFromIndex = -1;
    fadeSamplesTotal = juce::jmax (1, juce::roundToInt (sampleRate * switchFadeSeconds));
    fadeSamplesDone = 0;

    // Phase 0: every effect reports zero latency. Once effects with latency land,
    // report the selected effect's latency and delay the dry path to match.
    setLatencySamples (effects[(size_t) activeIndex]->getLatencySamples());
}

double AfaxProcessor::getTailLengthSeconds() const
{
    return effects[(size_t) activeIndex]->getTailSeconds();
}

void AfaxProcessor::processWet (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int selected = (int) getSelectedEffect();

    if (selected != activeIndex && fadingFromIndex < 0)
    {
        fadingFromIndex = activeIndex;
        activeIndex = selected;
        fadeSamplesDone = 0;
        effects[(size_t) activeIndex]->reset();
    }

    if (fadingFromIndex < 0)
    {
        effects[(size_t) activeIndex]->process (buffer);
        return;
    }

    // Crossfade from the previous effect to the new one.
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        fadeBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    juce::AudioBuffer<float> fadeView (fadeBuffer.getArrayOfWritePointers(), buffer.getNumChannels(), numSamples);
    effects[(size_t) fadingFromIndex]->process (fadeView);
    effects[(size_t) activeIndex]->process (buffer);

    const int start = fadeSamplesDone;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* out = buffer.getWritePointer (ch);
        const auto* old = fadeView.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float t = juce::jmin (1.0f, (float) (start + i) / (float) fadeSamplesTotal);
            out[i] = old[i] + t * (out[i] - old[i]);
        }
    }

    fadeSamplesDone += numSamples;
    if (fadeSamplesDone >= fadeSamplesTotal)
    {
        effects[(size_t) fadingFromIndex]->reset();
        fadingFromIndex = -1;
    }
}

void AfaxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Hosts may send blocks larger than announced; process in chunks so
    // scratch buffers are never reallocated on the audio thread.
    const int maxChunk = dryBuffer.getNumSamples();
    if (numSamples > maxChunk)
    {
        juce::MidiBuffer dummy;
        for (int pos = 0; pos < numSamples; pos += maxChunk)
        {
            const int len = juce::jmin (maxChunk, numSamples - pos);
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), pos, len);
            processBlock (sub, dummy);
        }
        return;
    }

    inGain.setTargetValue (juce::Decibels::decibelsToGain (inGainParam->get()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outGainParam->get()));
    mix.setTargetValue (mixParam->get() / 100.0f);
    wetAmount.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // Input gain applies to the wet path only, so Mix = 0 is a true dry signal.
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

    processWet (buffer);

    for (int i = 0; i < numSamples; ++i)
    {
        const float wet = mix.getNextValue() * wetAmount.getNextValue();
        const float og = outGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const float dry = dryBuffer.getReadPointer (ch)[i];
            out[i] = dry + wet * (out[i] * og - dry);
        }
    }
}

void AfaxProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&)
{
    // Host bypass: audio passes through untouched. Latency compensation for
    // effects with lookahead will be handled here once they exist.
}

void AfaxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", stateVersion, nullptr);
    tree.setProperty ("pluginVersion", AFAX_VERSION_STRING, nullptr);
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
            // Future: migrate from older stateVersion values here.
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
