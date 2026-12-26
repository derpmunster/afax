#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "effects/EffectBase.h"
#include "effects/CabinetFile.h"
#include "effects/Masteri.h"

namespace afax
{

namespace
{
    const juce::Identifier extrasType { "EXTRAS" };
    // The effects that keep an older sound (Effect::Sound). Projects don't have the first from before v1.0.0, and not the second from v1.0.0.
    const juce::Identifier oldSoundProp { "oldSound" }, v1SoundProp { "v1Sound" }, windowScaleProp { "windowScale" };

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
    std::vector<std::unique_ptr<Effect>>& fx, bool forHost)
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
        if (e == nullptr)
            continue;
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
    if (forHost)
        Stack::addParameters (layout); // v1.0.0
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
    findParameters();
    stack = std::make_unique<Stack> (*this);
    startTimerHz (20);
}

AfaxProcessor::AfaxProcessor (EffectId id, AfaxProcessor& mainEffect)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parent (&mainEffect),
      only (id),
      host (createOneEffect (id)),
      state (*this, nullptr, "AFAX", createLayout (host.all(), false)),
      undo (*this, &mainEffect.undo)
{
    findParameters();
    effectParam->setValueNotifyingHost (effectParam->convertTo0to1 ((float) id));
}

void AfaxProcessor::findParameters()
{
    effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    inGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::inGain));
    outGainParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::outGain));
    mixParam = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter (ParamIDs::mix));
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::bypass));
    mainOnParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::mainOn));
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

    jassert (parent != nullptr || mainOnParam != nullptr);

    for (auto* id : { ParamIDs::effect, ParamIDs::inGain, ParamIDs::outGain, ParamIDs::mix, ParamIDs::bypass, ParamIDs::delta, ParamIDs::gainMatch, ParamIDs::mainOn,
                      ParamIDs::trim, ParamIDs::focus, ParamIDs::focusLow, ParamIDs::focusHigh, ParamIDs::focusPart, ParamIDs::focusWhen, ParamIDs::focusListen })
        sharedParams.push_back (state.getRawParameterValue (id));
    for (auto* id : ParamIDs::movement)
        sharedParams.push_back (state.getRawParameterValue (id));
    std::erase (sharedParams, nullptr); // an added effect has no switch for the main one

    for (auto& e : host.all())
        if (e != nullptr)
            e->attach (state);
}

AfaxProcessor::~AfaxProcessor()
{
    stopTimer();
    if (parent == nullptr)
        undo.clear(); // its steps hold on to effects of the chain
}

EffectId AfaxProcessor::getSelectedEffect() const noexcept
{
    if (parent != nullptr)
        return only;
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
    stack->prepare (sampleRate, samplesPerBlock, getMainBusNumOutputChannels());
    updateLatency();
}

void AfaxProcessor::prepareUnit (double sampleRate, int samplesPerBlock, int mainChannels)
{
    if (parent != nullptr)
        setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
    stopResting();
    alone = true;
    hasPlayed = stopped = false;
    offFor = warmUp = 0;
    unitReady = true;

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) mainChannels };

    host.prepareToPlay (spec, (int) getSelectedEffect());

    dryBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);
    dryDelay.setMaxSamples ((int) std::ceil (sampleRate * 0.05) + 64, juce::jmax (1, mainChannels));
    fadeBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);
    for (auto& f : dryTurn)
        f.reset();
    turnAmount.reset (sampleRate, 0.02);
    turnAmount.setCurrentAndTargetValue (0.0f);
    turnEffect = -1;
    turnCount = 0;

    restBuffer.setSize (mainChannels, samplesPerBlock, false, false, true);
    restDelay.setMaxSamples ((int) std::ceil (sampleRate * 0.05) + 64, juce::jmax (1, mainChannels));
    focusSplit.prepare (sampleRate);
    setLevel.prepare (sampleRate);
    movement.prepare (sampleRate);

    constexpr double smoothing = 0.02;
    const bool startsOn = isUnitOn() && ! bypassParam->get();
    const bool toolsOn = canFocus (getSelectedEffect());
    focusAmount.reset (sampleRate, smoothing);
    listenAmount.reset (sampleRate, smoothing);
    focusAmount.setCurrentAndTargetValue (toolsOn && focusParam->get() && startsOn ? 1.0f : 0.0f);
    listenAmount.setCurrentAndTargetValue (toolsOn && focusParam->get() && focusListenParam->get() && startsOn ? 1.0f : 0.0f);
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
    wetAmount.setCurrentAndTargetValue (startsOn ? 1.0f : 0.0f);
    deltaAmount.setCurrentAndTargetValue (deltaParam->get() ? 1.0f : 0.0f);
    blendGain.setCurrentAndTargetValue (1.0f);
    matchGain.reset (sampleRate, 0.2);
    matchGain.setCurrentAndTargetValue (1.0f);
    matchDryPow = matchFxPow = 0.0;
    levelMatchDb.store (0.0f);
}

void AfaxProcessor::releaseResources() { stack->release(); }

void AfaxProcessor::releaseUnit()
{
    host.releaseAll();
    unitReady = false;
}

void AfaxProcessor::updateLatency()
{
    if (const int latency = stack->getLatencySamples(); latency != getLatencySamples())
        setLatencySamples (latency);
}

void AfaxProcessor::serviceEffects()
{
    if (parent != nullptr) // everything about the chain goes through the main effect
        return parent->serviceEffects();
    stack->service();
    updateLatency();
}

void AfaxProcessor::serviceUnit()
{
    host.service ((int) getSelectedEffect());
    host.withPreparedActive ([this] (Effect& e) { e.messageThreadTick (state); });

    float trimDb = 0.0f;
    if (setLevel.finished (trimDb))
    {
        const UndoHistory::ScopedGroup group (undo, "Set Level");
        UndoHistory::setAsGesture (*trimParam, trimParam->convertTo0to1 (trimDb));
    }
}

double AfaxProcessor::getTailLengthSeconds() const
{
    return stack->getTailSeconds();
}

/** Samples that are not a number, or louder than anything can be, come from a fault in another plugin.
    One of them would stay in a filter or an echo for good and leave the track silent, so they become
    silence. Everything else passes through as it is. */
static void dropBrokenSamples (juce::AudioBuffer<float>& b) noexcept
{
    constexpr float limit = 1.0e6f; // +120 dBFS
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const auto* x = b.getReadPointer (ch);
        int broken = 0;
        for (int i = 0; i < b.getNumSamples(); ++i)
            broken |= std::abs (x[i]) <= limit ? 0 : 1; // false for NaN, too
        if (broken == 0)
            continue;
        auto* w = b.getWritePointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! (std::abs (w[i]) <= limit))
                w[i] = 0.0f;
    }
}

/** Hosts that say nothing about bars get four quarter notes from the start of the song on. */
static SongBars barsOf (const juce::AudioPlayHead::PositionInfo& pos) noexcept
{
    SongBars bars;
    bars.playing = pos.getIsPlaying();
    if (const auto sig = pos.getTimeSignature(); sig.hasValue() && sig->numerator > 0 && sig->denominator > 0)
        bars.length = 4.0 * sig->numerator / sig->denominator;
    if (const auto start = pos.getPpqPositionOfLastBarStart(); start.hasValue() && bars.playing)
        bars.offset = *start - bars.length * std::round (*start / bars.length); // not 0 after a bar of another length
    return bars;
}

void AfaxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    dropBrokenSamples (buffer);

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
            songBars = barsOf (*pos);
        }
    const double beatsPerSample = bpm / (60.0 * juce::jmax (1.0, getSampleRate()));

    // Hosts may send blocks larger than announced; the chain processes them in chunks so
    // scratch buffers are never reallocated on the audio thread.
    stack->process (main, sidechain, bpm, songBeats);
    songBeats += main.getNumSamples() * beatsPerSample;
}

bool AfaxProcessor::hearsKey() const noexcept
{
    return host.get (host.getActiveIndex()).usesSidechain() || movement.listensToKey();
}

/** Comes into a chain that is already playing: nothing of an earlier turn may ring on. */
void AfaxProcessor::enterChain() noexcept
{
    if (hasPlayed)
        flushUnit();
}

void AfaxProcessor::flushUnit() noexcept
{
    host.resetActive();
    dryDelay.clear();
    restDelay.clear();
    stopResting();
    hasPlayed = false;
}

/** Something was set to another value, or the tempo changed, since the last call. */
bool AfaxProcessor::settingsMoved (double bpm) noexcept
{
    const auto now = EffectBase::stateOf (sharedParams, host.get ((int) getSelectedEffect()).getControlsState() + (auditioning.load() ? 1 : 0));
    const bool moved = now != idle.settings || ! juce::exactlyEqual (bpm, idle.bpm);
    idle.settings = now;
    idle.bpm = bpm;
    return moved;
}

/** One block without any work: only what runs on a clock goes on. */
void AfaxProcessor::rest (juce::AudioBuffer<float>& buffer, double bpm, double beats) noexcept
{
    idle.restedFor += buffer.getNumSamples();
    if (! stopped)
        host.rest ({ buffer, nullptr, bpm, getMain().isNonRealtime(), beats, getMain().songBars });
}

void AfaxProcessor::wakeUp() noexcept
{
    if (idle.restedFor > 0)
    {
        const double keep = std::exp (-(double) idle.restedFor / (matchSeconds * getSampleRate())); // Level Match would have heard silence
        matchDryPow *= keep;
        matchFxPow *= keep;
        blendGain.setCurrentAndTargetValue (host.get (host.getActiveIndex()).getBlendGain (mix.getTargetValue() * wetAmount.getTargetValue()));
    }
    stopResting();
}

void AfaxProcessor::stopResting() noexcept
{
    idle.quietFor = 0;
    idle.restedFor = 0;
    idle.resting.store (false);
}

/** The effect's own switch. Returns false while it isn't to be heard. */
bool AfaxProcessor::updateSwitch (int numSamples) noexcept
{
    if (! isUnitOn())
    {
        warmUp = 0;
        offFor = juce::jmin (offFor + numSamples, 1 << 30);
        stopped = stopped || (offFor > 0.1 * getSampleRate() && ! wetAmount.isSmoothing());
        return false;
    }
    offFor = 0;
    if (stopped)
    {
        stopped = false;
        host.resetActive();
        warmUp = getUnitLatency() + juce::roundToInt (0.01 * getSampleRate());
    }
    warmUp = juce::jmax (0, warmUp - numSamples);
    return warmUp == 0;
}

/** One effect with all that is around it. Alone in its instance, it takes care of Bypass, Delta and Level Match too. */
void AfaxProcessor::processUnit (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* sidechain, double bpm, double beats, bool isAlone) noexcept
{
    alone = isAlone;
    hasPlayed = true;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
        storeMax (meters.inPeak[ch], blockPeak (buffer, ch, numSamples));

    inGain.setTargetValue (gainOf (*inGainParam));
    outGain.setTargetValue (gainOf (*outGainParam));
    const bool off = ! updateSwitch (numSamples) || (alone && bypassParam->get());
    wetAmount.setTargetValue (off ? 0.0f : 1.0f);
    deltaAmount.setTargetValue (alone && deltaParam->get() && ! off ? 1.0f : 0.0f);

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // Focus: keep the part the effect shouldn't touch, and hand it only the rest.
    const bool toolsOn = canFocus (getSelectedEffect());
    const bool focusOn = toolsOn && focusParam->get() && ! off;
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

    if (! stopped)
    {
        processEffect ({ buffer, sidechain, bpm, getMain().isNonRealtime(), beats, getMain().songBars });
        idle.quiet = idle.quiet && buffer.getMagnitude (0, numSamples) <= Stack::silence; // also behind Bypass or Mix 0 %
    }
    mix.setTargetValue (mixParam->get() / 100.0f * movement.getMixScale());
    blendGain.setTargetValue (host.get (host.getActiveIndex()).getBlendGain (mix.getTargetValue() * wetAmount.getTargetValue()));

    // Delay the dry copy by the active effect's latency so Mix, Delta and Bypass stay phase-aligned.
    const int latency = juce::jlimit (0, dryDelay.capacity() - dsp::longestRun, host.get (host.getActiveIndex()).getLatencySamples());
    dryDelay.delay (dryBuffer.getArrayOfWritePointers(), numChannels, numSamples, latency);

    if (trimming)
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.applyGainRamp (ch, 0, numSamples, 1.0f / trimStart, 1.0f / trimEnd);

    if (focusing) // the untouched part joins the processed part, equally late
    {
        restDelay.delay (restBuffer.getArrayOfWritePointers(), numChannels, numSamples, latency);
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.addFrom (ch, 0, restBuffer, ch, 0, numSamples);
    }

    turnDry (focusing, numSamples, numChannels);
    updateLevelMatch (buffer, numSamples, numChannels);

    // In Bypass and at Mix 0 % the dry signal passes as it came; Bypass also leaves Output out.
    // blend = dry + wet·(fx·match − dry);  delta = blend − dry;  out = (delta mode ? delta : blend) · outGain.
    // Output gain applies after the blend, so it sets the level of the whole signal.
    if (wetAmount.isSmoothing() || mix.isSmoothing() || deltaAmount.isSmoothing() || outGain.isSmoothing() || blendGain.isSmoothing()
        || matchGain.isSmoothing() || listenAmount.isSmoothing() || (focusing && listenAmount.getTargetValue() > 0.0f))
    {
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
    }
    else // the same with everything standing still, which is most of the time
    {
        const float on = wetAmount.getTargetValue(), wet = mix.getTargetValue() * on, keep = 1.0f - deltaAmount.getTargetValue();
        const float og = 1.0f + on * (outGain.getTargetValue() * blendGain.getTargetValue() - 1.0f), mg = matchGain.getTargetValue();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const auto* dry = dryBuffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
                out[i] = (dry[i] * keep + wet * (out[i] * mg - dry[i])) * og;
        }
    }

    for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
    {
        const float peak = blockPeak (buffer, ch, numSamples);
        storeMax (meters.outPeak[ch], peak);
        storeMax (meters.chainPeak, peak);
    }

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
    turnAmount.setTargetValue (mine && wetAmount.getTargetValue() > 0.0f && mix.getTargetValue() > 0.0f ? 1.0f : 0.0f);
    if (turnCount == 0)
        return;

    if (mine)
        for (int k = 0; k < turnCount; ++k)
            dryTurn[(size_t) k].setCutoff (getSampleRate(), juce::jlimit (10.0f, 0.49f * (float) getSampleRate(), hz[k]));

    // With Focus on, only the part that went into the effect turns.
    const dsp::LeftRight dry (dryBuffer, numChannels), rest (restBuffer, numChannels);
    for (int i = 0; i < numSamples; ++i)
    {
        const dsp::Four all = dry[i], x = focusing ? all - rest[i] : all;
        dsp::Four y = x;
        for (int k = 0; k < turnCount; ++k)
            y = dryTurn[(size_t) k].allPass (y);
        dry.set (i, all + turnAmount.getNextValue() * (y - x));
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
        ProcessContext step { main, nullptr, block.bpm, block.nonRealtime, block.beats + pos * beatsPerSample, block.bars };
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
        dryPow += dsp::energy (dryBuffer.getReadPointer (ch), numSamples);
        fxPow += dsp::energy (fx.getReadPointer (ch), numSamples);
    }
    const double count = (double) juce::jmax (1, numSamples * numChannels);
    const double a = 1.0 - std::exp (-(double) numSamples / (matchSeconds * getSampleRate()));
    matchDryPow += a * (dryPow / count - matchDryPow);
    matchFxPow += a * (fxPow / count - matchFxPow);

    if (! ((alone && gainMatchParam->get()) || (auditioning.load() && ! getMain().isNonRealtime())))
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

    juce::StringArray old, v1;
    for (const auto& e : host.all())
        if (e->isFromV1())
            (e->isFromBeforeV1() ? old : v1).add (keyOf (e->getId()));
    tree.setProperty (oldSoundProp, old.joinIntoString (" "), nullptr);
    tree.setProperty (v1SoundProp, v1.joinIntoString (" "), nullptr);

    // Editor-side settings that are not parameters.
    juce::ValueTree extras (extrasType);
    extras.setProperty ("uiAdvanced", uiAdvanced.load(), nullptr);
    if (windowScale.load() > 0.0f)
        extras.setProperty (windowScaleProp, windowScale.load(), nullptr);
    extras.setProperty ("preset", presets.getCurrentName(), nullptr);
    extras.appendChild (lines.toValueTree(), nullptr);
    if (! stack->isOnlyMain())
        extras.appendChild (stack->toValueTree(), nullptr);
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
            const auto isIn = [&tree] (const juce::Identifier& list, const Effect& e)
            {
                return ! tree.hasProperty (list) || juce::StringArray::fromTokens (tree[list].toString(), false).contains (keyOf (e.getId()));
            };
            for (auto& e : host.all())
                e->setSound (isIn (oldSoundProp, *e) ? Effect::Sound::beforeV1 : isIn (v1SoundProp, *e) ? Effect::Sound::v1 : Effect::Sound::latest);
            tree.removeProperty (oldSoundProp, nullptr);
            tree.removeProperty (v1SoundProp, nullptr);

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
            if (getActiveEditor() == nullptr) // an open window stays as it is
                windowScale.store ((float) extras.getProperty (windowScaleProp, 0.0f));
            presets.setCurrentName (extras.getProperty ("preset", PresetManager::defaultName).toString());
            lines.fromValueTree (extras.getChildWithName ("LINES"));
            state.replaceState (tree);
            stack->fromValueTree (extras.getChildWithName (Stack::treeType));
        }
    }
}

//==============================================================================
namespace
{
    const juce::Identifier valueType { "P" }, idProp { "id" }, valueProp { "v" }, effectProp { "effect" }, presetProp { "preset" };

    /** What belongs to one effect besides its own controls. */
    bool belongsToEveryEffect (const juce::String& id)
    {
        for (auto* own : { ParamIDs::inGain, ParamIDs::outGain, ParamIDs::mix, ParamIDs::trim, ParamIDs::focus, ParamIDs::focusLow, ParamIDs::focusHigh,
                           ParamIDs::focusPart, ParamIDs::focusWhen, ParamIDs::focusListen })
            if (id == own)
                return true;
        for (auto* own : ParamIDs::movement)
            if (id == own)
                return true;
        return false;
    }
} // namespace

EffectId AfaxProcessor::effectOfSound (const juce::ValueTree& sound)
{
    if (sound.hasType (soundType))
        for (const auto& info : getAllEffects())
            if (keyOf (info.id) == sound[effectProp].toString())
                return info.id;
    return EffectId::count;
}

juce::ValueTree AfaxProcessor::toSound() const
{
    const auto id = getSelectedEffect();
    const auto prefix = keyOf (id) + ".";
    juce::ValueTree sound (soundType);
    sound.setProperty (effectProp, keyOf (id), nullptr);
    sound.setProperty (presetProp, presets.getCurrentName(), nullptr);
    sound.setProperty (oldSoundProp, host.get ((int) id).isFromBeforeV1(), nullptr);
    sound.setProperty (v1SoundProp, host.get ((int) id).isFromV1(), nullptr);
    for (auto* path : { CabinetFile::pathProperty, Masteri::referenceProperty })
        if (const auto file = state.state.getProperty (path).toString(); file.isNotEmpty())
            sound.setProperty (path, file, nullptr);
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID().startsWith (prefix) || belongsToEveryEffect (ranged->getParameterID()))
            {
                juce::ValueTree v (valueType);
                v.setProperty (idProp, ranged->getParameterID(), nullptr);
                v.setProperty (valueProp, ranged->convertFrom0to1 (ranged->getValue()), nullptr);
                sound.appendChild (v, nullptr);
            }
    return sound;
}

bool AfaxProcessor::fromSound (const juce::ValueTree& sound, bool undoable)
{
    const auto id = effectOfSound (sound);
    if (id == EffectId::count || (parent != nullptr && id != only))
        return false;
    auto set = [undoable] (juce::RangedAudioParameter& p, float normalised)
    {
        if (std::abs (p.getValue() - normalised) <= 1.0e-7f)
            return;
        if (undoable)
            UndoHistory::setAsGesture (p, normalised);
        else
            p.setValueNotifyingHost (normalised);
    };
    set (*effectParam, effectParam->convertTo0to1 ((float) id));

    auto& effect = host.get ((int) id);
    const auto whose = sound.getProperty (oldSoundProp, false) ? Effect::Sound::beforeV1 : sound.getProperty (v1SoundProp, true) ? Effect::Sound::v1 : Effect::Sound::latest;
    if (undoable)
        UndoHistory::changeSound (undo, effect, whose);
    else
        effect.setSound (whose);
    for (auto* path : { CabinetFile::pathProperty, Masteri::referenceProperty })
        if (sound.hasProperty (path) || state.state.hasProperty (path))
            state.state.setProperty (path, sound.getProperty (path, juce::String()), nullptr);

    const auto prefix = keyOf (id) + ".";
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (const auto pid = ranged->getParameterID(); pid.startsWith (prefix) || belongsToEveryEffect (pid))
            {
                const auto v = sound.getChildWithProperty (idProp, pid);
                const float plain = v.isValid() ? (float) v[valueProp] : 0.0f;
                set (*ranged, v.isValid() && std::isfinite (plain) ? ranged->convertTo0to1 (ranged->getNormalisableRange().getRange().clipValue (plain))
                                                                   : ranged->getDefaultValue());
            }
    presets.setCurrentName (sound.getProperty (presetProp, PresetManager::defaultName).toString());
    return true;
}

juce::ValueTree AfaxProcessor::toEditorTree() const
{
    juce::ValueTree extras (extrasType);
    extras.setProperty ("uiAdvanced", uiAdvanced.load(), nullptr);
    extras.appendChild (lines.toValueTree(), nullptr);
    return extras;
}

void AfaxProcessor::fromEditorTree (const juce::ValueTree& parentOfIt)
{
    const auto extras = parentOfIt.getChildWithName (extrasType);
    uiAdvanced.store (extras.getProperty ("uiAdvanced", false));
    lines.fromValueTree (extras.getChildWithName ("LINES"));
}

juce::AudioProcessorEditor* AfaxProcessor::createEditor()
{
    return new AfaxEditor (*this);
}

} // namespace afax

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    auto* processor = new afax::AfaxProcessor();
    processor->getLastWindowSize().setFile (afax::LastWindowSize::sharedFile());
    return processor;
}
