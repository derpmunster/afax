#include "Stack.h"
#include "PluginProcessor.h"
#include "StackPresets.h"
#include "effects/ControlHelp.h"
#include "effects/EffectBase.h"

namespace afax
{

namespace
{
    const juce::Identifier unitType { "UNIT" }, controlType { "CONTROL" };
    const juce::Identifier mainProp { "main" }, onProp { "on" }, selectedProp { "selected" }, numberProp { "n" }, unitProp { "unit" }, idProp { "id" };
    constexpr const char* fileExtension = ".afaxstack";

    /** Effects that may stop working while they have nothing to do. All they remember fades with the
        sound. Not here: whatever runs on a clock (a sweep would come back at another place), makes
        sound of its own, or measures a whole song. */
    bool mayRest (EffectId id)
    {
        switch (id)
        {
            case EffectId::iikuu:
            case EffectId::moltibandi:
            case EffectId::presoori:
            case EffectId::diilei:
            case EffectId::riiverbi:
            case EffectId::dissari:
            case EffectId::nakkimuki:
            case EffectId::diiassari:
            case EffectId::takakontti:
                return true;
            case EffectId::masteri:
            case EffectId::flainsari:
            case EffectId::feisseri:
            case EffectId::bittikrassari:
            case EffectId::limitteri:
            case EffectId::chorus:
            case EffectId::loyly:
            case EffectId::suodatin:
            case EffectId::peikko:
            case EffectId::count:
                break;
        }
        return false;
    }

    bool quieterThan (const juce::AudioBuffer<float>& b, int numSamples, float limit) noexcept
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            if (b.getMagnitude (ch, 0, numSamples) > limit)
                return false;
        return true;
    }

    juce::AudioBuffer<float> part (juce::AudioBuffer<float>& b, int start, int length) noexcept
    {
        return { b.getArrayOfWritePointers(), b.getNumChannels(), start, length };
    }
} // namespace

//==============================================================================
StackControl::StackControl (int n)
    : AudioParameterFloat (juce::ParameterID { idOf (n), 4 }, "Stack Control " + juce::String (n), juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.0f),
      number (n)
{
}

StackControl::~StackControl() { clear(); }

juce::String StackControl::getName (int maximumLength) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const auto own = "Stack Control " + juce::String (number);
    return (targetName.isEmpty() ? own : juce::String (number) + ": " + targetName).substring (0, maximumLength);
}

juce::String StackControl::getText (float normalised, int maximumLength) const
{
    const auto keep = getUnit(); // so that the control can't go away meanwhile
    if (auto* t = keep != nullptr ? getTarget() : nullptr)
        return t->getText (normalised, maximumLength);
    return juce::String (juce::roundToInt (normalised * 100.0f)) + " %";
}

float StackControl::getValueForText (const juce::String& text) const
{
    const auto keep = getUnit();
    if (auto* t = keep != nullptr ? getTarget() : nullptr)
        return t->getValueForText (text);
    return juce::jlimit (0.0f, 1.0f, text.getFloatValue() / 100.0f);
}

std::shared_ptr<AfaxProcessor> StackControl::getUnit() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return unit.lock();
}

juce::RangedAudioParameter* StackControl::getTarget() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return target;
}

juce::String StackControl::getTargetId() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return targetId;
}

void StackControl::assign (std::shared_ptr<AfaxProcessor> newUnit, const juce::String& id, bool takeItsValue)
{
    clear();
    auto* t = newUnit != nullptr ? newUnit->getState().getParameter (id) : nullptr;
    if (t == nullptr)
        return;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        unit = newUnit;
        target = t;
        targetId = id;
        targetName = t->getName (100);
    }
    t->addListener (this);
    passed.store (takeItsValue ? t->getValue() : get());
    if (takeItsValue && std::abs (t->getValue() - get()) > 1.0e-7f)
        setValueNotifyingHost (t->getValue());
}

void StackControl::clear()
{
    if (const auto keep = getUnit())
        if (auto* t = getTarget())
            t->removeListener (this);
    const juce::SpinLock::ScopedLockType sl (lock);
    unit.reset();
    target = nullptr;
    targetId.clear();
    targetName.clear();
}

void StackControl::passOn (juce::RangedAudioParameter& t) noexcept
{
    const float v = get();
    if (juce::exactlyEqual (passed.exchange (v), v))
        return;
    passing.store (true);
    t.setValueNotifyingHost (v);
    passing.store (false);
}

void StackControl::parameterValueChanged (int, float v)
{
    if (passing.load()) // the control may round it, and must not send that back
        return;
    passed.store (v);
    if (std::abs (v - get()) > 1.0e-7f)
        setValueNotifyingHost (v);
}

void StackControl::parameterGestureChanged (int, bool starting)
{
    if (starting)
        beginChangeGesture();
    else
        endChangeGesture();
}

//==============================================================================
/** The chain before and after an edit. Holding on to the effects keeps their settings, not their
    audio memory, so taking an effect out and undoing it brings it back as it was. */
class Stack::LayoutAction final : public juce::UndoableAction
{
public:
    LayoutAction (Stack& s, Layout a, Layout b, int selectedBefore, int selectedAfter)
        : stack (s), before (std::move (a)), after (std::move (b)), from (selectedBefore), to (selectedAfter)
    {
    }
    bool perform() override { stack.setLayout (after, to); return true; }
    bool undo() override { stack.setLayout (before, from); return true; }

private:
    Stack& stack;
    Layout before, after;
    int from, to;
};

Stack::Stack (AfaxProcessor& m)
    : mainEffect (m),
      mainUnit (&m, [] (AfaxProcessor*) {}),
      userFolder (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AfAX").getChildFile ("Stacks"))
{
    auto& state = m.getState();
    for (int i = 0; i < numControls; ++i)
    {
        controls[(size_t) i] = dynamic_cast<StackControl*> (state.getParameter (StackControl::idOf (i + 1)));
        jassert (controls[(size_t) i] != nullptr);
    }
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::bypass));
    deltaParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::delta));
    matchParam = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (ParamIDs::gainMatch));
    wanted = { mainUnit };
}

Stack::~Stack()
{
    for (auto* c : controls)
        c->clear();
}

void Stack::addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("stack", "Stack", "|");
    g->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamIDs::mainOn, 4 }, "Main Effect On", true));
    for (int i = 1; i <= numControls; ++i)
        g->addChild (std::make_unique<StackControl> (i));
    layout.add (std::move (g));
}

//==============================================================================
Stack::Layout Stack::getLayout() const
{
    const juce::ScopedLock sl (lock);
    return wanted;
}

int Stack::size() const
{
    const juce::ScopedLock sl (lock);
    return (int) wanted.size();
}

bool Stack::isOnlyMain() const
{
    const juce::ScopedLock sl (lock);
    return wanted.size() == 1 && wanted[0] == mainUnit;
}

bool Stack::isOn (int index) const
{
    const auto l = getLayout();
    return index >= 0 && index < (int) l.size() && l[(size_t) index]->isUnitOn();
}

EffectId Stack::getEffect (int index) const
{
    const auto l = getLayout();
    return l[(size_t) juce::jlimit (0, (int) l.size() - 1, index)]->getSelectedEffect();
}

int Stack::getSelected() const
{
    const juce::ScopedLock sl (lock);
    return selected;
}

void Stack::select (int index)
{
    const juce::ScopedLock sl (lock);
    index = juce::jlimit (0, (int) wanted.size() - 1, index);
    if (index != selected)
    {
        selected = index;
        ++version;
    }
}

bool Stack::contains (const Layout& l, const AfaxProcessor* p) const
{
    return std::any_of (l.begin(), l.end(), [p] (const Unit& u) { return u.get() == p; });
}

Stack::Unit Stack::makeUnit (EffectId id)
{
    auto unit = std::make_shared<AfaxProcessor> (id, mainEffect);
    unit->getUndo().setOwner (unit);
    unit->setUiAdvanced (mainEffect.getUiAdvanced());
    return unit;
}

void Stack::perform (Layout after, const juce::String& name, int newSelection)
{
    const auto before = getLayout();
    const int from = getSelected();
    auto& undo = mainEffect.getUndo();
    const UndoHistory::ScopedGroup group (undo, name);
    undo.perform (new LayoutAction (*this, before, std::move (after), from, newSelection));
}

/** Back to how a new effect starts: Default, and nothing in the controls that presets leave alone. */
void Stack::resetShared (AfaxProcessor& unit)
{
    for (auto* id : { ParamIDs::inGain, ParamIDs::outGain, ParamIDs::trim, ParamIDs::focus, ParamIDs::focusLow, ParamIDs::focusHigh,
                      ParamIDs::focusPart, ParamIDs::focusWhen, ParamIDs::focusListen })
        if (auto* p = unit.getState().getParameter (id); std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-7f)
            UndoHistory::setAsGesture (*p, p->getDefaultValue());
    if (! unit.isUnitOn())
        UndoHistory::setAsGesture (unit.getOnParam(), unit.isAddedEffect() ? 0.0f : 1.0f);
}

bool Stack::add (EffectId id, int at)
{
    auto l = getLayout();
    if ((int) l.size() >= maxUnits)
        return false;
    at = juce::jlimit (0, (int) l.size(), at);
    const UndoHistory::ScopedGroup group (mainEffect.getUndo(), "Add effect");
    if (! contains (l, &mainEffect)) // its controls can all be automated, so it goes first
    {
        resetShared (mainEffect);
        mainEffect.getPresets().loadDefault (id);
        l.insert (l.begin() + at, mainUnit);
    }
    else
        l.insert (l.begin() + at, makeUnit (id));
    perform (std::move (l), "Add effect", at);
    return true;
}

bool Stack::remove (int index)
{
    auto l = getLayout();
    if (index < 0 || index >= (int) l.size() || l.size() < 2)
        return false;
    l.erase (l.begin() + index);
    const int now = getSelected();
    perform (std::move (l), "Remove effect", juce::jmax (0, now > index || now == (int) l.size() ? now - 1 : now));
    return true;
}

bool Stack::move (int from, int to)
{
    auto l = getLayout();
    const int n = (int) l.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to)
        return false;
    const auto chosen = l[(size_t) getSelected()];
    const auto unit = l[(size_t) from];
    l.erase (l.begin() + from);
    l.insert (l.begin() + to, unit);
    const int selection = (int) (std::find (l.begin(), l.end(), chosen) - l.begin());
    perform (std::move (l), "Move effect", selection);
    return true;
}

bool Stack::replace (int index, EffectId id)
{
    auto l = getLayout();
    if (index < 0 || index >= (int) l.size())
        return false;
    auto& unit = l[(size_t) index];
    if (unit->getSelectedEffect() == id)
        return false;
    if (unit == mainUnit) // it holds every effect, and fades from one to the other
    {
        auto* p = mainEffect.getState().getParameter (ParamIDs::effect);
        const UndoHistory::ScopedGroup group (mainEffect.getUndo(), "Replace effect");
        UndoHistory::setAsGesture (*p, p->convertTo0to1 ((float) id));
        return true;
    }
    auto fresh = makeUnit (id);
    fresh->setUiAdvanced (unit->getUiAdvanced());
    unit = fresh;
    perform (std::move (l), "Replace effect", index);
    return true;
}

bool Stack::duplicate (int index)
{
    auto l = getLayout();
    if (index < 0 || index >= (int) l.size() || (int) l.size() >= maxUnits)
        return false;
    const auto& source = *l[(size_t) index];
    auto copy = makeUnit (source.getSelectedEffect());
    copy->fromSound (source.toSound(), false);
    copy->setUiAdvanced (source.getUiAdvanced());
    copy->setUnitOnQuietly (source.isUnitOn());
    l.insert (l.begin() + index + 1, copy);
    perform (std::move (l), "Duplicate effect", index + 1);
    return true;
}

void Stack::setOn (int index, bool on)
{
    const auto l = getLayout();
    if (index < 0 || index >= (int) l.size() || l[(size_t) index]->isUnitOn() == on)
        return;
    auto& unit = *l[(size_t) index];
    const UndoHistory::ScopedGroup group (mainEffect.getUndo(), on ? "Switch effect on" : "Switch effect off");
    UndoHistory::setAsGesture (unit.getOnParam(), on == unit.isAddedEffect() ? 0.0f : 1.0f);
}

bool Stack::load (const StackPreset& preset)
{
    if (preset.steps.empty() || (int) preset.steps.size() > maxUnits)
        return false;
    const auto name = juce::String::fromUTF8 (preset.name);
    const UndoHistory::ScopedGroup group (mainEffect.getUndo(), "Stack: " + name);
    Layout l;
    for (const auto& step : preset.steps)
    {
        const bool isMain = l.empty();
        const Unit unit = isMain ? mainUnit : makeUnit (step.effect);
        std::unique_ptr<UndoHistory::ScopedMute> quiet; // a new effect has nothing to go back to
        if (! isMain)
            quiet = std::make_unique<UndoHistory::ScopedMute> (mainEffect.getUndo());
        resetShared (*unit);
        const bool found = unit->getPresets().loadFactory (step.effect, juce::String::fromUTF8 (step.preset));
        jassert (found);
        juce::ignoreUnused (found);
        const auto prefix = juce::String (getEffectInfo (step.effect).key.data(), getEffectInfo (step.effect).key.size()) + ".";
        for (const auto& [id, value] : step.changes)
        {
            auto* p = unit->getState().getParameter (prefix + id);
            if (p == nullptr)
                p = unit->getState().getParameter (id);
            jassert (p != nullptr);
            if (p != nullptr)
                UndoHistory::setAsGesture (*p, p->convertTo0to1 (value));
        }
        l.push_back (unit);
    }
    perform (std::move (l), "Stack: " + name, 0);
    return true;
}

bool Stack::loadSounds (const std::vector<std::pair<juce::ValueTree, bool>>& sounds, const juce::String& name)
{
    if (sounds.empty())
        return false;
    const UndoHistory::ScopedGroup group (mainEffect.getUndo(), "Stack: " + name);
    Layout l;
    for (const auto& [sound, on] : sounds)
    {
        if (l.empty())
        {
            mainEffect.fromSound (sound, true);
            if (mainEffect.isUnitOn() != on)
                UndoHistory::setAsGesture (mainEffect.getOnParam(), on ? 1.0f : 0.0f);
            l.push_back (mainUnit);
            continue;
        }
        auto unit = makeUnit (AfaxProcessor::effectOfSound (sound));
        unit->fromSound (sound, false);
        unit->setUnitOnQuietly (on);
        l.push_back (std::move (unit));
    }
    perform (std::move (l), "Stack: " + name, 0);
    return true;
}

bool Stack::loadFile (const juce::File& file)
{
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("AfaxStack"))
        return false;
    std::vector<std::pair<juce::ValueTree, bool>> sounds;
    for (const auto* e : xml->getChildWithTagNameIterator (unitType))
        if (const auto* first = e->getFirstChildElement(); first != nullptr && (int) sounds.size() < maxUnits)
            if (const auto sound = juce::ValueTree::fromXml (*first); AfaxProcessor::effectOfSound (sound) != EffectId::count)
                sounds.emplace_back (sound, e->getBoolAttribute (onProp, true));
    return loadSounds (sounds, xml->getStringAttribute ("name", file.getFileNameWithoutExtension()));
}

bool Stack::saveFile (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty() || ! userFolder.createDirectory().wasOk())
        return false;
    juce::XmlElement xml ("AfaxStack");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("name", name);
    for (const auto& unit : getLayout())
    {
        auto* e = xml.createNewChildElement (unitType);
        e->setAttribute (onProp, unit->isUnitOn() ? 1 : 0);
        e->addChildElement (unit->toSound().createXml().release());
    }
    return xml.writeTo (userFolder.getChildFile (juce::File::createLegalFileName (name) + fileExtension));
}

std::vector<juce::File> Stack::getUserFiles() const
{
    auto found = userFolder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    found.sort();
    return { found.begin(), found.end() };
}

//==============================================================================
int Stack::controlFor (const AfaxProcessor& unit, const juce::String& paramId) const
{
    for (int i = 0; i < numControls; ++i)
        if (controls[(size_t) i]->getUnit().get() == &unit && controls[(size_t) i]->getTargetId() == paramId)
            return i;
    return -1;
}

int Stack::automate (const Unit& unit, const juce::String& paramId)
{
    if (const int already = controlFor (*unit, paramId); already >= 0)
        return already;
    const int i = getFreeControl();
    if (i < 0)
        return -1;
    controls[(size_t) i]->assign (unit, paramId, true);
    {
        const juce::ScopedLock sl (lock);
        publish();
    }
    mainEffect.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true).withNonParameterStateChanged (true));
    return i;
}

int Stack::getFreeControl() const
{
    // One that nothing uses; else one whose effect has been taken out of the chain.
    const auto l = getLayout();
    for (const bool alsoLeft : { false, true })
        for (int i = 0; i < numControls; ++i)
        {
            const auto its = controls[(size_t) i]->getUnit();
            if (its == nullptr || (alsoLeft && ! contains (l, its.get())))
                return i;
        }
    return -1;
}

void Stack::stopAutomating (int i)
{
    if (i < 0 || i >= numControls)
        return;
    controls[(size_t) i]->clear();
    {
        const juce::ScopedLock sl (lock);
        publish();
    }
    mainEffect.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true).withNonParameterStateChanged (true));
}

//==============================================================================
void Stack::setLayout (const Layout& l, int newSelection)
{
    {
        const juce::ScopedLock sl (lock);
        for (const auto& u : wanted)
            if (! contains (l, u.get()))
                leaving.push_back (u);
        wanted = l;
        selected = juce::jlimit (0, juce::jmax (0, (int) l.size() - 1), newSelection);
        if (prepared)
            for (const auto& u : wanted)
                if (! u->isUnitReady())
                    u->prepareUnit (rate, block, channels);
        publish();
        ++version;
    }
    mainEffect.updateLatency();
    mainEffect.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

std::unique_ptr<Stack::Chain> Stack::makeChain (const Layout& l)
{
    auto c = std::make_unique<Chain>();
    c->owned = l;
    for (const auto& u : l)
        c->units.push_back (u.get());
    for (auto* control : controls)
        if (const auto u = control->getUnit(); u != nullptr && contains (l, u.get()))
            c->links.push_back ({ control, control->getTarget() });
    if (l.size() > 1 || l[0] != mainUnit)
    {
        const int late = (int) l.size() * ((int) std::ceil (rate * AfaxProcessor::maxLatencySeconds) + 64);
        c->dry.setMaxSamples (late, channels);
        c->key.setMaxSamples (late + block, 2);
        c->dryBuffer.setSize (channels, block);
        c->keyBuffer.setSize (2, block);
    }
    return c;
}

/** Hands the wanted chain to the audio thread. Call with the lock held. */
void Stack::publish()
{
    if (! prepared)
        return;
    chains.push_back (makeChain (wanted));
    if (auto* neverPlayed = pending.exchange (chains.back().get()))
        discard (neverPlayed);
}

/** Frees a chain the audio thread is done with, and the audio memory of effects in no other one. */
void Stack::discard (Chain* c)
{
    const auto it = std::find_if (chains.begin(), chains.end(), [c] (const auto& x) { return x.get() == c; });
    if (it == chains.end())
        return;
    const auto gone = std::move (*it);
    chains.erase (it);
    for (const auto& u : gone->owned)
        if (! contains (wanted, u.get()) && std::none_of (chains.begin(), chains.end(), [&] (const auto& x) { return contains (x->owned, u.get()); }))
        {
            u->releaseUnit();
            leaving.push_back (u);
        }
}

void Stack::prepare (double sampleRate, int blockSize, int numChannels)
{
    const juce::ScopedLock sl (lock);
    pending.store (nullptr);
    retired.store (nullptr);
    current = next = nullptr;
    for (const auto& c : chains)
        for (const auto& u : c->owned)
            if (! contains (wanted, u.get()))
            {
                u->releaseUnit();
                leaving.push_back (u);
            }
    chains.clear();
    rate = sampleRate;
    block = juce::jmax (1, blockSize);
    channels = juce::jmax (1, numChannels);
    prepared = true;
    for (const auto& u : wanted)
        u->prepareUnit (rate, block, channels);

    fade = Fade::none;
    fadeLength = juce::jmax (1, juce::roundToInt (rate * fadeSeconds));
    fadeLeft = 0;
    for (auto* s : { &wetAmount, &deltaAmount })
        s->reset (rate, 0.02);
    matchGain.reset (rate, 0.2);
    wetAmount.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setCurrentAndTargetValue (deltaParam->get() ? 1.0f : 0.0f);
    matchGain.setCurrentAndTargetValue (1.0f);
    matchDryPow = matchFxPow = 0.0;
    matchDb.store (0.0f);
    chains.push_back (makeChain (wanted));
    current = chains.back().get();
}

void Stack::release()
{
    const juce::ScopedLock sl (lock);
    pending.store (nullptr);
    retired.store (nullptr);
    current = next = nullptr;
    for (const auto& c : chains)
        for (const auto& u : c->owned)
            u->releaseUnit();
    for (const auto& u : wanted)
        u->releaseUnit();
    chains.clear();
    prepared = false;
}

void Stack::service()
{
    Layout units, freed;
    std::vector<Chain::Link> links;
    {
        const juce::ScopedLock sl (lock);
        if (auto* done = retired.exchange (nullptr))
            discard (done);
        units = wanted;
        freed.swap (leaving);
        if (! chains.empty())
            links = chains.back()->links;
    }
    if (forgetSteps.exchange (false))
        mainEffect.getUndo().clear();
    for (const auto& u : units)
        u->serviceUnit();
    for (const auto& l : links) // the audio thread does this too, but only while it runs
        l.control->passOn (*l.target);
}

int Stack::getLatencySamples() const
{
    int sum = 0;
    for (const auto& u : getLayout())
        sum += u->getUnitLatency();
    return sum;
}

double Stack::getTailSeconds() const
{
    double sum = 0.0;
    for (const auto& u : getLayout())
        sum += u->getUnitTail();
    return sum;
}

int Stack::getNumResting() const
{
    const auto l = getLayout();
    return (int) std::count_if (l.begin(), l.end(), [] (const Unit& u) { return u->idle.resting.load(); });
}

//==============================================================================
void Stack::flush() noexcept
{
    if (current == nullptr)
        return;
    for (auto* u : current->units)
        u->flushUnit();
    current->dry.clear();
    current->key.clear();
}

void Stack::takePending() noexcept
{
    if (pending.load (std::memory_order_relaxed) == nullptr || retired.load() != nullptr)
        return; // nothing new, or no room yet to leave the old one
    next = pending.exchange (nullptr);
    if (next == nullptr)
        return;
    if (next->units == current->units) // only other links: go on without a gap
    {
        std::swap (next->dry, current->dry);
        std::swap (next->key, current->key);
        retired.store (std::exchange (current, std::exchange (next, nullptr)));
        return;
    }
    gateFrom = 0;
    while (gateFrom < (int) juce::jmin (next->units.size(), current->units.size())
           && next->units[(size_t) gateFrom] == current->units[(size_t) gateFrom])
        ++gateFrom;
    fade = Fade::out;
    fadeLeft = fadeLength;
}

void Stack::process (juce::AudioBuffer<float>& main, const juce::AudioBuffer<float>* key, double bpm, double beats) noexcept
{
    if (current == nullptr)
        return;
    const int numSamples = main.getNumSamples();
    const double beatsPerSample = bpm / (60.0 * rate);
    for (int pos = 0; pos < numSamples;)
    {
        if (fade == Fade::none)
            takePending();
        const int n = juce::jmin (block, numSamples - pos, fade == Fade::none ? numSamples : fadeLeft);
        auto chunk = part (main, pos, n);
        juce::AudioBuffer<float> keyChunk;
        if (key != nullptr) // only read from: the view just needs pointers it could write through
            keyChunk.setDataToReferTo (const_cast<float* const*> (key->getArrayOfReadPointers()), key->getNumChannels(), pos, n);
        processPart (chunk, key != nullptr ? &keyChunk : nullptr, bpm, beats + pos * beatsPerSample);
        pos += n;

        if (fade == Fade::none)
            continue;
        fadeLeft -= n;
        if (fadeLeft > 0)
            continue;
        if (fade == Fade::out) // everything that changes is silent now
        {
            for (auto* u : next->units)
                if (std::find (current->units.begin(), current->units.end(), u) == current->units.end())
                    u->enterChain();
            retired.store (std::exchange (current, std::exchange (next, nullptr)));
            fade = Fade::in;
            fadeLeft = fadeLength;
        }
        else
            fade = Fade::none;
    }
}

void Stack::runUnit (AfaxProcessor& unit, juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* key, double bpm, double beats) noexcept
{
    const int n = buffer.getNumSamples();
    auto& rest = unit.idle;
    const bool quiet = quieterThan (buffer, n, 1.0e-9f) && (key == nullptr || quieterThan (*key, n, 1.0e-9f));
    if (rest.resting.load (std::memory_order_relaxed))
    {
        if (quiet && restingAllowed.load (std::memory_order_relaxed))
        {
            buffer.clear();
            return;
        }
        unit.stopResting();
        unit.settleControls();
    }
    unit.processUnit (buffer, key, bpm, beats, false);

    rest.quietFor = quiet && quieterThan (buffer, n, 1.0e-7f) ? juce::jmin (rest.quietFor + n, 1 << 30) : 0;
    if ((double) rest.quietFor > restSeconds * rate && restingAllowed.load (std::memory_order_relaxed) && mayRest (unit.getActiveEffect())
        && ! unit.isMoving() && (double) rest.quietFor > unit.getUnitTail() * rate + unit.getUnitLatency())
        rest.resting.store (true);
}

void Stack::processPart (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* key, double bpm, double beats) noexcept
{
    auto& chain = *current;
    const int n = buffer.getNumSamples(), nch = juce::jmin (buffer.getNumChannels(), channels);
    for (const auto& link : chain.links)
        link.control->passOn (*link.target);

    const float gateStart = fade == Fade::out ? (float) fadeLeft / (float) fadeLength : 1.0f - (float) fadeLeft / (float) fadeLength;
    const float gateEnd = fade == Fade::out ? (float) (fadeLeft - n) / (float) fadeLength : 1.0f - (float) (fadeLeft - n) / (float) fadeLength;
    auto gate = [&] (int place)
    {
        if (fade != Fade::none && place >= gateFrom)
            buffer.applyGainRamp (0, n, gateStart, gateEnd);
    };

    if (chain.units.size() == 1 && chain.units[0] == &mainEffect) // exactly as it was before there were chains
    {
        gate (0);
        mainEffect.processUnit (buffer, key, bpm, beats, true);
        gate (1);
        return;
    }

    for (int ch = 0; ch < nch; ++ch)
        chain.dryBuffer.copyFrom (ch, 0, buffer, ch, 0, n);
    if (key != nullptr)
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                chain.key.push (ch, key->getSample (juce::jmin (ch, key->getNumChannels() - 1), i));
            chain.key.advance();
        }

    // Every effect hears the song later, by the latency of those before it. So the key and the
    // position in the song wait for it.
    int late = 0;
    const double beatsPerSample = bpm / (60.0 * rate);
    for (int k = 0; k < (int) chain.units.size(); ++k)
    {
        auto& unit = *chain.units[(size_t) k];
        const bool usesKey = key != nullptr && unit.hearsKey();
        juce::AudioBuffer<float> itsKey;
        if (usesKey)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* d = chain.keyBuffer.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                    d[i] = chain.key.readInt (ch, juce::jmin (late + n - i, chain.key.capacity()));
            }
            itsKey = part (chain.keyBuffer, 0, n);
        }
        gate (k);
        runUnit (unit, buffer, usesKey ? &itsKey : nullptr, bpm, beats - late * beatsPerSample);
        late += unit.getUnitLatency();
    }
    gate ((int) chain.units.size());

    // Around the whole chain: Bypass, Delta and Level Match, against what came in, equally late.
    late = juce::jmin (late, chain.dry.capacity());
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = chain.dryBuffer.getWritePointer (ch);
            chain.dry.push (ch, d[i]);
            if (late > 0)
                d[i] = chain.dry.readInt (ch, late);
        }
        chain.dry.advance();
    }

    double dryPow = 0.0, fxPow = 0.0;
    for (int ch = 0; ch < nch; ++ch)
    {
        const auto* d = chain.dryBuffer.getReadPointer (ch);
        const auto* f = buffer.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
        {
            dryPow += (double) d[i] * d[i];
            fxPow += (double) f[i] * f[i];
        }
    }
    const double count = juce::jmax (1, n * nch), a = 1.0 - std::exp (-(double) n / (1.5 * rate));
    matchDryPow += a * (dryPow / count - matchDryPow);
    matchFxPow += a * (fxPow / count - matchFxPow);
    if (! matchParam->get())
        matchGain.setTargetValue (1.0f);
    else if (fade == Fade::none && matchDryPow > 1.0e-8 && matchFxPow > 1.0e-10)
        matchGain.setTargetValue ((float) juce::jlimit (1.0 / 16.0, 16.0, std::sqrt (matchDryPow / matchFxPow)));
    matchDb.store (juce::Decibels::gainToDecibels (matchGain.getTargetValue()), std::memory_order_relaxed);

    wetAmount.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);
    deltaAmount.setTargetValue (deltaParam->get() && ! bypassParam->get() ? 1.0f : 0.0f);
    const bool untouched = ! wetAmount.isSmoothing() && ! deltaAmount.isSmoothing() && ! matchGain.isSmoothing()
                        && wetAmount.getTargetValue() >= 1.0f && deltaAmount.getTargetValue() <= 0.0f && juce::exactlyEqual (matchGain.getTargetValue(), 1.0f);
    if (untouched)
        return;
    for (int i = 0; i < n; ++i)
    {
        const float wet = wetAmount.getNextValue(), d = deltaAmount.getNextValue(), mg = matchGain.getNextValue();
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const float dry = chain.dryBuffer.getReadPointer (ch)[i];
            out[i] = dry * (1.0f - d) + wet * (out[i] * mg - dry);
        }
    }
}

//==============================================================================
juce::ValueTree Stack::toValueTree() const
{
    const auto l = getLayout();
    juce::ValueTree tree (treeType);
    tree.setProperty (selectedProp, getSelected(), nullptr);
    for (const auto& u : l)
    {
        juce::ValueTree t (unitType);
        if (u == mainUnit)
            t.setProperty (mainProp, true, nullptr);
        else
        {
            t.setProperty (onProp, u->isUnitOn(), nullptr);
            t.appendChild (u->toSound(), nullptr);
            t.appendChild (u->toEditorTree(), nullptr);
        }
        tree.appendChild (t, nullptr);
    }
    for (int i = 0; i < numControls; ++i)
        if (const auto u = controls[(size_t) i]->getUnit())
            if (const auto it = std::find (l.begin(), l.end(), u); it != l.end())
            {
                juce::ValueTree t (controlType);
                t.setProperty (numberProp, i + 1, nullptr);
                t.setProperty (unitProp, (int) (it - l.begin()), nullptr);
                t.setProperty (idProp, controls[(size_t) i]->getTargetId(), nullptr);
                tree.appendChild (t, nullptr);
            }
    return tree;
}

void Stack::fromValueTree (const juce::ValueTree& tree)
{
    Layout l;
    std::vector<int> places; // where each saved effect went; -1 for one that this version doesn't know
    if (tree.hasType (treeType))
        for (const auto& t : tree)
        {
            if (! t.hasType (unitType))
                continue;
            places.push_back (-1);
            if ((int) l.size() >= maxUnits)
                continue;
            if (t.getProperty (mainProp, false))
            {
                if (contains (l, &mainEffect))
                    continue;
                l.push_back (mainUnit);
            }
            else
            {
                const auto sound = t.getChildWithName (AfaxProcessor::soundType);
                const auto id = AfaxProcessor::effectOfSound (sound);
                if (id == EffectId::count)
                    continue;
                auto unit = makeUnit (id);
                unit->fromSound (sound, false);
                unit->fromEditorTree (t);
                unit->setUnitOnQuietly (t.getProperty (onProp, true));
                l.push_back (std::move (unit));
            }
            places.back() = (int) l.size() - 1;
        }
    if (l.empty())
        l.push_back (mainUnit);

    for (auto* c : controls)
        c->clear();
    for (const auto& t : tree)
        if (t.hasType (controlType))
        {
            const int n = (int) t[numberProp] - 1, u = t[unitProp];
            const int place = u >= 0 && u < (int) places.size() ? places[(size_t) u] : -1;
            if (n >= 0 && n < numControls && place >= 0 && l[(size_t) place] != mainUnit)
                controls[(size_t) n]->assign (l[(size_t) place], t[idProp].toString(), false);
        }
    if (l.size() > 1 || ! isOnlyMain())
        forgetSteps.store (true);
    setLayout (l, tree.getProperty (selectedProp, 0));
    mainEffect.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true));
}

} // namespace afax
