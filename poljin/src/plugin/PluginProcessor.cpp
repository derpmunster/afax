#include "PluginProcessor.h"
#include "StateText.h"
#include "ui/RailoWords.h"
#include "ui/Window.h"
#include <cmath>
#include <memory>

namespace poljin {

static juce::String text (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

/** The version hint of an Audio Unit is permanent for each parameter. Those that come after the first release get 2. */
static constexpr int since = 1;

/** Always kMenuPlaces places, so that a later one doesn't move the others in a host's automation. */
static std::unique_ptr<juce::RangedAudioParameter> menu (std::string_view id, const juce::String& name, int def, int count, std::function<juce::String (int)> nameOf)
{
    // What a host lets people type: a name or its beginning, or the number of a place
    const auto placeOf = [nameOf, def, count] (const juce::String& typed)
    {
        const auto t = typed.trim();
        for (int i = 0; i < count; ++i) if (nameOf (i).equalsIgnoreCase (t)) return i;
        if (t.isNotEmpty() && t.containsOnly ("0123456789")) return juce::jlimit (0, kMenuPlaces - 1, t.getIntValue());
        for (int i = 0; i < count && t.isNotEmpty(); ++i) if (nameOf (i).startsWithIgnoreCase (t)) return i;
        return def;
    };
    return std::make_unique<juce::AudioParameterInt> (juce::ParameterID { text (id), since }, name, 0, kMenuPlaces - 1, def,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([nameOf] (int v, int) { return nameOf (v); }).withValueFromStringFunction (placeOf));
}

static std::unique_ptr<juce::RangedAudioParameter> create (const ParamInfo& p)
{
    const juce::ParameterID id { text (p.id), since };
    switch (p.kind)
    {
        case ParamInfo::Kind::Switch: return std::make_unique<juce::AudioParameterBool> (id, text (p.name), p.def >= 0.5f);
        case ParamInfo::Kind::Menu:   return menu (p.id, text (p.name), static_cast<int> (p.def), menuCount (p.param), [which = p.param] (int v) { return text (menuName (which, v)); });
        case ParamInfo::Kind::Decibels:
        case ParamInfo::Kind::Knob:   break;
    }
    const bool db = p.kind == ParamInfo::Kind::Decibels;
    return std::make_unique<juce::AudioParameterFloat> (id, text (p.name), juce::NormalisableRange<float> (p.min, p.max), p.def,
        juce::AudioParameterFloatAttributes().withLabel (db ? "dB" : "").withStringFromValueFunction ([db] (float v, int) { return juce::String (v, db ? 1 : 2); }));
}

/** Where the knobs of one Railo find its mode, which is made after them. Any thread. */
using ModeOf = std::shared_ptr<std::atomic<const juce::AudioParameterInt*>>;

static std::unique_ptr<juce::RangedAudioParameter> create (const PedalParam& p, const ModeOf& railoMode)
{
    const juce::ParameterID id { text (p.id), since };
    if (p.kind == PedalParam::Kind::On) return std::make_unique<juce::AudioParameterBool> (id, text (p.name), p.def >= 0.5f);
    if (p.kind == PedalParam::Kind::Menu)
    {
        const auto& m = pedalInfo (p.pedal.type).menus[static_cast<std::size_t> (p.slot - kMaxKnobs)];
        return menu (p.id, text (p.name), static_cast<int> (p.def), m.count, [m] (int v) { return text (m.places[static_cast<std::size_t> (juce::jlimit (0, juce::jmax (0, m.count - 1), v))]); });
    }
    if (p.pedal.type == PedalType::Railo && p.slot < 2) // Down and Up: an interval or semitones, by the mode
    {
        const auto mode = [railoMode] { const auto* m = railoMode->load(); return m != nullptr ? juce::jlimit (0, 2, m->get()) : 0; };
        return std::make_unique<juce::AudioParameterFloat> (id, text (p.name), juce::NormalisableRange<float> (0.0f, 1.0f), p.def, juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([mode] (float v, int) { const auto words = ui::railo::spoken (mode(), v); return words.isEmpty() ? juce::String (v, 2) : words; })
            .withValueFromStringFunction ([mode] (const juce::String& s) { return ui::railo::valueOf (mode(), s); }));
    }
    return std::make_unique<juce::AudioParameterFloat> (id, text (p.name), juce::NormalisableRange<float> (0.0f, 1.0f), p.def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); }));
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : paramTable()) layout.add (create (p));
    std::array<ModeOf, static_cast<std::size_t> (kPedalCopies)> railoModes;
    for (auto& m : railoModes) m = std::make_shared<std::atomic<const juce::AudioParameterInt*>> (nullptr);
    for (const auto& p : pedalParams())
    {
        const auto& mode = railoModes[static_cast<std::size_t> (p.pedal.copy - 1)];
        auto made = create (p, mode);
        if (p.pedal.type == PedalType::Railo && p.kind == PedalParam::Kind::Menu && p.slot == menuIndex (0)) mode->store (dynamic_cast<const juce::AudioParameterInt*> (made.get()));
        layout.add (std::move (made));
    }
    return layout;
}

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo())),
      parameters_ (*this, nullptr, "poljin", createLayout()),
      board_ (keeper_, *this, parameters_),
      ownCabinet_ (keeper_, *this),
      ownAmp_ (keeper_, *this)
{
    for (const auto& p : paramTable()) own_[static_cast<std::size_t> (p.param)] = parameters_.getParameter (text (p.id));
    for (const auto& p : pedalParams()) pedals_.push_back (parameters_.getParameter (text (p.id)));
    bypass_ = own_[static_cast<std::size_t> (ParamId::Bypass)];
}

std::vector<juce::RangedAudioParameter*> PluginProcessor::inOrder() const
{
    std::vector<juce::RangedAudioParameter*> all (own_.begin(), own_.end());
    all.insert (all.end(), pedals_.begin(), pedals_.end());
    return all;
}

/** The engine passes over what has not changed. */
void PluginProcessor::passParameters() noexcept
{
    const auto plain = [] (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (static_cast<const juce::AudioProcessorParameter&> (p).getValue()); };
    keeper_.pass ([&]
    {
        for (const auto& p : paramTable()) engine_.setParam (p.param, plain (*own_[static_cast<std::size_t> (p.param)]));
        for (std::size_t i = 0; i < pedals_.size(); ++i) engine_.setPedalParam (static_cast<int> (i), plain (*pedals_[i]));
    });
}

void PluginProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    maxBlock = juce::jmax (1, maxBlock);
    passParameters();
    keeper_.prepare (sampleRate, maxBlock);
    asleepTuner_.prepare (sampleRate);
    asleepReads_ = false;
    const auto late = static_cast<std::size_t> (engine_.latencySamples());
    lateL_.assign (late, 0.0f);
    lateR_ = lateL_;
    for (auto* v : { &spareL_, &spareR_, &mono_ }) v->assign (static_cast<std::size_t> (maxBlock), 0.0f);
    throughStep_ = 1.0f / static_cast<float> (juce::jmax (1.0, 0.02 * sampleRate));
    reset();
    setLatencySamples (engine_.latencySamples());
}

void PluginProcessor::reset()
{
    passParameters();
    engine_.reset();
    std::fill (lateL_.begin(), lateL_.end(), 0.0f);
    std::fill (lateR_.begin(), lateR_.end(), 0.0f);
    lateAt_ = 0;
    through_ = bypass_->getValue() >= 0.5f ? 0.0f : 1.0f;
    empty_ = true;
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    return (in == out && (in == mono || in == stereo)) || (in == mono && out == stereo);
}

/** What the engine would have listened to. Leaves something else in `l`. */
void PluginProcessor::listenAsleep (float* l, float* r, int n) noexcept
{
    engine_.inputStep().listen (l, r, n);
    const bool wanted = own_[static_cast<std::size_t> (ParamId::Tuner)]->getValue() >= 0.5f;
    if (wanted)
    {
        const auto& input = *own_[static_cast<std::size_t> (ParamId::Input)];
        const float gain = 0.5f * juce::Decibels::decibelsToGain (input.convertFrom0to1 (static_cast<const juce::AudioProcessorParameter&> (input).getValue()));
        if (! asleepReads_.load (std::memory_order_relaxed)) asleepTuner_.reset();
        for (int i = 0; i < n; ++i)
        {
            const float both = gain * (l[i] + r[i]);
            l[i] = std::isfinite (both) ? juce::jlimit (-64.0f, 64.0f, both) : 0.0f;
        }
        asleepTuner_.listen (l, n);
    }
    asleepReads_ = wanted;
}

/** At most as many samples as were prepared. */
void PluginProcessor::play (float* l, float* r, int n, const Transport& t) noexcept
{
    const bool off = bypass_->getValue() >= 0.5f;
    for (int i = 0; i < n; ++i)
    {
        const auto k = static_cast<std::size_t> (i);
        spareL_[k] = l[i];
        spareR_[k] = r[i];
        if (lateL_.empty()) continue;
        std::swap (spareL_[k], lateL_[lateAt_]);
        std::swap (spareR_[k], lateR_[lateAt_]);
        if (++lateAt_ == lateL_.size()) lateAt_ = 0;
    }
    // Asleep. Meanwhile the engine is emptied, a little in each block. If the bypass ends before that is done, it lasts until then.
    if (through_ <= 0 && (off || ! empty_))
    {
        listenAsleep (l, r, n);
        if (! empty_) empty_ = engine_.resetSome (n);
        std::copy_n (spareL_.data(), n, l);
        std::copy_n (spareR_.data(), n, r);
        return;
    }
    if (through_ <= 0) engine_.reset(); // quick now, and with every knob where it stands
    empty_ = false;
    asleepReads_ = false;
    engine_.process (l, r, n, t);
    if (! off && through_ >= 1) return;
    for (int i = 0; i < n; ++i)
    {
        const auto k = static_cast<std::size_t> (i);
        through_ = juce::jlimit (0.0f, 1.0f, through_ + (off ? -throughStep_ : throughStep_));
        l[i] = spareL_[k] + through_ * (l[i] - spareL_[k]);
        r[i] = spareR_[k] + through_ * (r[i] - spareR_[k]);
    }
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    const int length = audio.getNumSamples(), outputs = getMainBusNumOutputChannels(), inputs = getMainBusNumInputChannels();
    if (outputs < 1 || audio.getNumChannels() < outputs || spareL_.empty()) return;
    passParameters();
    if (length > 0) blocks_.fetch_add (1, std::memory_order_relaxed);

    Transport t;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            t.bpm = position->getBpm().orFallback (120.0);
            t.beat = position->getPpqPosition().orFallback (0.0);
            t.playing = position->getIsPlaying();
        }

    const double perSample = t.playing && getSampleRate() > 0 ? t.bpm / (60.0 * getSampleRate()) : 0.0;
    auto* left = audio.getWritePointer (0);
    auto* right = outputs > 1 ? audio.getWritePointer (1) : nullptr;
    if (right != nullptr && inputs == 1) juce::FloatVectorOperations::copy (right, left, length);
    for (int done = 0; done < length;)
    {
        const int n = juce::jmin (length - done, static_cast<int> (spareL_.size()));
        auto now = t;
        now.beat += done * perSample;
        if (right != nullptr)
            play (left + done, right + done, n, now);
        else
        {
            // One channel: the engine still works in stereo, and the two sides are mixed.
            juce::FloatVectorOperations::copy (mono_.data(), left + done, n);
            play (left + done, mono_.data(), n, now);
            for (int i = 0; i < n; ++i) left[done + i] = 0.5f * (left[done + i] + mono_[static_cast<std::size_t> (i)]);
        }
        done += n;
    }
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new ui::Window (*this, board_, { ownCabinet_, ownAmp_ }, ears_, boards_); }

void PluginProcessor::getStateInformation (juce::MemoryBlock& block)
{
    auto state = parameters_.copyState();
    state.setProperty ("format", 1, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    board_.save (state);
    ownCabinet_.save (state);
    ownAmp_.save (state);
    if (const auto xml = state.createXml()) copyXmlToBinary (*xml, block);
}

/** A value that is no number would stay in its parameter for ever. Without it, the parameter has its default. */
static void onlyNumbers (juce::ValueTree& state)
{
    static const juce::Identifier name { "value" };
    for (auto child : state)
        if (const auto* v = child.getPropertyPointer (name))
            if (const auto s = v->toString().trim(); ! s.containsAnyOf ("0123456789") || ! s.containsOnly ("0123456789+-.eE") || ! std::isfinite (static_cast<float> (static_cast<double> (*v)))) child.removeProperty (name, nullptr);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = readState (data, size);
    if (xml == nullptr || ! xml->hasTagName (parameters_.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    onlyNumbers (state);
    const EngineKeeper::Hold hold (keeper_);
    parameters_.replaceState (state);
    board_.load (state);
    ownCabinet_.open (state);
    ownAmp_.open (state);
}

} // namespace poljin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new poljin::PluginProcessor(); }
