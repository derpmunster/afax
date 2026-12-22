#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "effects/EffectBase.h"

namespace afax
{

namespace
{
    const juce::Identifier extrasType { "EXTRAS" }, oldSoundProp { "oldSound" };

    juce::String keyOf (EffectId id)
    {
        const auto key = getEffectInfo (id).key;
        return { key.data(), key.size() };
    }

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

    juce::StringArray effectChoiceNames()
    {
        juce::StringArray names;
        for (const auto& info : getAllEffects())
            names.add (utf8 (getFullDisplayName (info.id)));
        return names;
    }

    juce::String dbString (float v, int) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; } // no "-0.0 dB"
    juce::String percentString (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }

    /** A setting in dB as a gain. Input, Output and Set Level move in steps, and Apple's processors
        round their 0 dB to -0.0000005 dB. So anything within half a step of 0 counts as 0, and the
        sound passes untouched. */
    float gainOf (const juce::AudioParameterFloat& setting)
    {
        const float db = setting.get();
        return std::abs (db) < 0.5f * setting.range.interval ? 1.0f : juce::Decibels::decibelsToGain (db);
    }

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
    global->addChild (std::make_unique<GrownChoice> (ParameterID { ParamIDs::effect, 1 }, "Effect", effectChoiceNames(), 0,
                                                     16)); // how many there were up to v0.7.0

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

    // v0.6.0: shared tools, appended so every earlier parameter keeps its place.
    auto tools = std::make_unique<AudioProcessorParameterGroup> ("tools", "Focus and Set Level", "|");
    tools->addChild (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::trim, 2 }, "Set Level Trim", NormalisableRange<float> { -SetLevel::maxTrimDb, SetLevel::maxTrimDb, 0.1f }, 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbString)));
    tools->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::focus, 2 }, "Focus", false));
    NormalisableRange<float> hz { 20.0f, 20000.0f };
    hz.setSkewForCentre (700.0f);
    const auto hzText = AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return EffectBase::format (v, EffectBase::Unit::Hz); })
                            .withValueFromStringFunction ([] (const String& t) { return EffectBase::parse (t, EffectBase::Unit::Hz, 1000.0f); });
    tools->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::focusLow, 2 }, "Focus Low", hz, 20.0f, hzText));
    tools->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::focusHigh, 2 }, "Focus High", hz, 20000.0f, hzText));
    tools->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::focusPart, 2 }, "Focus Channels",
                                                             StringArray { "Stereo", "Mid", "Side" }, 0));
    tools->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::focusWhen, 2 }, "Focus On",
                                                             StringArray { "Everything", "Hits", "Sustain" }, 0));
    tools->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::focusListen, 2 }, "Focus Listen", false));
    layout.add (std::move (tools));

    Movement::addParameters (layout, fx); // v0.7.0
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
    trimParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::trim));
    focusParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::focus));
    focusLowParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::focusLow));
    focusHighParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::focusHigh));
    focusPartParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::focusPart));
    focusWhenParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::focusWhen));
    focusListenParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::focusListen));
    jassert (trimParam && focusParam && focusLowParam && focusHighParam && focusPartParam && focusWhenParam && focusListenParam);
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
    for (auto& f : dryTurn)
    {
        f.prepare (spec);
        f.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    }
    turnAmount.reset (sampleRate, 0.02);
    turnAmount.setCurrentAndTargetValue (0.0f);
    turnEffect = -1;
    turnCount = 0;

    restBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);
    restDelay.setMaxSamples ((int) std::ceil (sampleRate * 0.05) + 64, juce::jmax (1, mainChannels));
    focusSplit.prepare (sampleRate, samplesPerBlock);
    setLevel.prepare (sampleRate);
    movement.prepare (sampleRate);

    constexpr double smoothing = 0.02;
    const bool toolsOn = canFocus (getSelectedEffect());
    focusAmount.reset (sampleRate, smoothing);
    listenAmount.reset (sampleRate, smoothing);
    focusAmount.setCurrentAndTargetValue (toolsOn && focusParam->get() && ! bypassParam->get() ? 1.0f : 0.0f);
    listenAmount.setCurrentAndTargetValue (toolsOn && focusParam->get() && focusListenParam->get() && ! bypassParam->get() ? 1.0f : 0.0f);
    focusRunning = false;
    trimGain.reset (sampleRate, 0.05);
    trimGain.setCurrentAndTargetValue (toolsOn ? gainOf (*trimParam) : 1.0f);
    for (auto* s : { &mix, &wetAmount, &deltaAmount, &blendGain })
        s->reset (sampleRate, smoothing);
    inGain.reset (sampleRate, smoothing);
    outGain.reset (sampleRate, smoothing);
    inGain.setCurrentAndTargetValue (gainOf (*inGainParam));
    outGain.setCurrentAndTargetValue (gainOf (*outGainParam));
    mix.setCurrentAndTargetValue (mixParam->get() / 100.0f);
    wetAmount.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setCurrentAndTargetValue (deltaParam->get() ? 1.0f : 0.0f);
    blendGain.setCurrentAndTargetValue (1.0f);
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
    host.withPreparedActive ([this] (Effect& e) { e.messageThreadTick (state); });

    float trimDb = 0.0f;
    if (setLevel.finished (trimDb))
    {
        const UndoHistory::ScopedGroup group (undo, "Set Level");
        UndoHistory::setAsGesture (*trimParam, trimParam->convertTo0to1 (trimDb));
    }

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

    // Synced shapes follow the song while it plays, and run on at its tempo while it stands still.
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = *b;
            if (auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying())
                songBeats = *ppq;
        }
    const double beatsPerSample = bpm / (60.0 * juce::jmax (1.0, getSampleRate()));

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
            processChunk (mainChunk, &scChunk, bpm, songBeats + pos * beatsPerSample);
        }
        else
        {
            processChunk (mainChunk, nullptr, bpm, songBeats + pos * beatsPerSample);
        }
    }
    songBeats += numSamples * beatsPerSample;
}

void AfaxProcessor::processChunk (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* sidechain, double bpm, double beats)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        storeMax (meters.inPeak[ch], blockPeak (buffer, ch, numSamples));

    inGain.setTargetValue (gainOf (*inGainParam));
    outGain.setTargetValue (gainOf (*outGainParam));
    wetAmount.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setTargetValue (deltaParam->get() && ! bypassParam->get() ? 1.0f : 0.0f);

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // Focus: keep the part the effect shouldn't touch, and hand it only the rest.
    const bool toolsOn = canFocus (getSelectedEffect());
    const bool focusOn = toolsOn && focusParam->get() && ! bypassParam->get();
    focusAmount.setTargetValue (focusOn ? 1.0f : 0.0f);
    listenAmount.setTargetValue (focusOn && focusListenParam->get() ? 1.0f : 0.0f);
    const bool focusing = focusAmount.isSmoothing() || focusAmount.getTargetValue() > 0.0f;
    if (focusing)
        splitFocus (buffer, numSamples, numChannels);
    focusRunning = focusing;
    setLevel.add (buffer.getArrayOfReadPointers(), numChannels, numSamples);

    // Set Level: trim into the effect, the opposite after it, so only the effect notices.
    trimGain.setTargetValue (toolsOn ? gainOf (*trimParam) : 1.0f);
    const float trimStart = trimGain.getCurrentValue();
    const float trimEnd = trimGain.isSmoothing() ? trimGain.skip (numSamples) : trimGain.getTargetValue();
    const bool trimming = ! juce::exactlyEqual (trimStart, 1.0f) || ! juce::exactlyEqual (trimEnd, 1.0f);
    if (trimming)
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.applyGainRamp (ch, 0, numSamples, trimStart, trimEnd);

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

    processEffect ({ buffer, sidechain, bpm, isNonRealtime(), beats });
    mix.setTargetValue (mixParam->get() / 100.0f * movement.getMixScale());
    blendGain.setTargetValue (host.get (host.getActiveIndex()).getBlendGain (mix.getTargetValue() * wetAmount.getTargetValue()));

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

    if (trimming)
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.applyGainRamp (ch, 0, numSamples, 1.0f / trimStart, 1.0f / trimEnd);

    if (focusing) // the untouched part joins the processed part, equally late
        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* r = restBuffer.getWritePointer (ch);
                restDelay.push (ch, r[i]);
                if (latency > 0)
                    r[i] = restDelay.readInt (ch, latency);
                buffer.getWritePointer (ch)[i] += r[i];
            }
            restDelay.advance();
        }

    turnDry (focusing, numSamples, numChannels);
    updateLevelMatch (buffer, numSamples, numChannels);

    // In Bypass and at Mix 0 % the dry signal passes as it came; Bypass also leaves Output out.
    // blend = dry + wet·(fx·match − dry);  delta = blend − dry;  out = (delta mode ? delta : blend) · outGain.
    // Output gain applies after the blend, so it sets the level of the whole signal.
    for (int i = 0; i < numSamples; ++i)
    {
        const float on = wetAmount.getNextValue(), wet = mix.getNextValue() * on;
        const float d = deltaAmount.getNextValue();
        const float og = 1.0f + on * (outGain.getNextValue() * blendGain.getNextValue() - 1.0f);
        const float mg = matchGain.getNextValue();
        const float listen = listenAmount.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const float dry = dryBuffer.getReadPointer (ch)[i];
            const float diff = wet * (out[i] * mg - dry);
            out[i] = (dry * (1.0f - d) + diff) * og;
            if (focusing && listen > 0.0f) // Focus Listen: what goes into the effect, alone
                out[i] += listen * ((dry - restBuffer.getReadPointer (ch)[i]) * og - out[i]);
        }
    }

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        storeMax (meters.outPeak[ch], blockPeak (buffer, ch, numSamples));

    if (scope.wanted.load (std::memory_order_relaxed) && numChannels > 0)
    {
        const auto* l = buffer.getReadPointer (0);
        const auto* r = buffer.getReadPointer (numChannels > 1 ? 1 : 0);
        unsigned at = scope.written.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i, ++at)
            scope.samples[at % ScopeTap::size].store (0.5f * (l[i] + r[i]), std::memory_order_relaxed);
        scope.written.store (at, std::memory_order_release);
    }
}

/** Gives the dry signal the same phase as the sound that went through the effect's crossovers.
    Without that, the two cancel around the crossover frequencies when Mix blends them. */
void AfaxProcessor::turnDry (bool focusing, int numSamples, int numChannels) noexcept
{
    float hz[Effect::maxCrossovers] {};
    const int effect = host.getActiveIndex(), count = host.get (effect).getCrossovers (hz);
    const bool same = effect == turnEffect && count == turnCount;
    if (! same && turnAmount.getCurrentValue() <= 0.0f)
    {
        turnEffect = effect;
        turnCount = count;
        for (auto& f : dryTurn)
            f.reset();
    }
    const bool mine = effect == turnEffect && count == turnCount && count > 0;
    turnAmount.setTargetValue (mine && ! bypassParam->get() && mix.getTargetValue() > 0.0f ? 1.0f : 0.0f);
    if (turnCount == 0)
        return;

    if (mine)
        for (int k = 0; k < turnCount; ++k)
            dryTurn[(size_t) k].setCutoffFrequency (juce::jlimit (10.0f, 0.49f * (float) getSampleRate(), hz[k]));

    // With Focus on, only the part that went into the effect turns.
    for (int i = 0; i < numSamples; ++i)
    {
        const float amount = turnAmount.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float rest = focusing ? restBuffer.getReadPointer (ch)[i] : 0.0f;
            const float dry = dryBuffer.getReadPointer (ch)[i], x = dry - rest;
            float y = x;
            for (int k = 0; k < turnCount; ++k)
                y = dryTurn[(size_t) k].processSample (ch, y);
            dryBuffer.getWritePointer (ch)[i] = dry + amount * (y - x);
        }
    }
}

/** Runs the effect; in short steps while Amount or Motion moves its controls. */
void AfaxProcessor::processEffect (const ProcessContext& block) noexcept
{
    const int effect = (int) getSelectedEffect(), numSamples = block.main.getNumSamples();
    if (! movement.isMoving())
    {
        movement.advance (effect, block);
        host.process (block, effect, block.nonRealtime, fadeBuffer);
        return;
    }
    const double beatsPerSample = block.bpm / (60.0 * getSampleRate());
    for (int pos = 0; pos < numSamples; pos += Movement::stepSamples)
    {
        const int n = juce::jmin (Movement::stepSamples, numSamples - pos);
        juce::AudioBuffer<float> main (block.main.getArrayOfWritePointers(), block.main.getNumChannels(), pos, n);
        ProcessContext step { main, nullptr, block.bpm, block.nonRealtime, block.beats + pos * beatsPerSample };
        juce::AudioBuffer<float> key;
        if (block.sidechain != nullptr)
        {
            // Only read from: the view just needs pointers it could write through.
            key.setDataToReferTo (const_cast<float* const*> (block.sidechain->getArrayOfReadPointers()), block.sidechain->getNumChannels(), pos, n);
            step.sidechain = &key;
        }
        movement.advance (effect, step);
        host.process (step, effect, block.nonRealtime, fadeBuffer);
    }
}

void AfaxProcessor::splitFocus (juce::AudioBuffer<float>& buffer, int numSamples, int numChannels) noexcept
{
    if (! focusRunning)
    {
        focusSplit.reset();
        restDelay.clear();
    }
    const dsp::FocusSplit::Settings s { focusLowParam->get(), focusHighParam->get(), focusPartParam->getIndex(), focusWhenParam->getIndex() };
    const bool stereo = numChannels > 1;
    auto* l = buffer.getWritePointer (0);
    auto* r = stereo ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < numSamples; ++i)
    {
        const float in[2] { l[i], stereo ? r[i] : l[i] };
        float target[2], rest[2];
        focusSplit.process (s, in, target, rest);
        const float f = focusAmount.getNextValue(); // fades between the whole sound and its split
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float t = in[ch] + f * (target[ch] - in[ch]), k = f * rest[ch];
            buffer.getWritePointer (ch)[i] = t;
            restBuffer.getWritePointer (ch)[i] = k;
            dryBuffer.getWritePointer (ch)[i] = t + k; // the dry signal takes the same path, so Mix and Delta stay in phase
        }
    }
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

    if (! isLevelMatching())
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

    // Effects that keep their sound from before v1.0.0. Older projects don't have this property.
    juce::StringArray old;
    for (const auto& e : host.all())
        if (e->isOldSound())
            old.add (keyOf (e->getId()));
    tree.setProperty (oldSoundProp, old.joinIntoString (" "), nullptr);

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
            const auto old = juce::StringArray::fromTokens (tree.getProperty (oldSoundProp).toString(), false);
            for (auto& e : host.all())
                e->setOldSound (! tree.hasProperty (oldSoundProp) || old.contains (keyOf (e->getId())));
            tree.removeProperty (oldSoundProp, nullptr);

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
