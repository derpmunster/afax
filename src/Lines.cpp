#include "Lines.h"
#include "PluginProcessor.h"
#include "Presets.h"

namespace afax
{

namespace
{
    const juce::Identifier linesType { "LINES" }, lineType { "LINE" }, valueType { "P" };
    const juce::Identifier activeProp { "active" }, idProp { "id" }, valueProp { "v" };
    constexpr const char *oldSoundId = "old_sound", *v1SoundId = "v1_sound"; // not parameters: see Effect::Sound
} // namespace

Lines::Lines (juce::AudioProcessorValueTreeState& s, UndoHistory& u, std::vector<std::unique_ptr<Effect>>& e) : state (s), undo (u), effects (e) {}

int Lines::getActive() const
{
    const juce::ScopedLock sl (lock);
    return active;
}

bool Lines::isStored (int line) const
{
    const juce::ScopedLock sl (lock);
    return line >= 0 && line < numLines && ! lines[(size_t) line].empty();
}

Lines::Snapshot Lines::capture() const
{
    Snapshot snap;
    auto* effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    const auto& info = getEffectInfo (static_cast<EffectId> (effectParam->getIndex()));
    const juce::String prefix = juce::String (info.key.data(), info.key.size()) + ".";

    for (auto* id : { ParamIDs::effect, ParamIDs::inGain, ParamIDs::mix, ParamIDs::outGain, ParamIDs::focus, ParamIDs::focusLow,
                      ParamIDs::focusHigh, ParamIDs::focusPart, ParamIDs::focusWhen })
        snap.push_back ({ id, state.getParameter (id)->getValue() });
    for (auto* id : ParamIDs::movement)
        snap.push_back ({ id, state.getParameter (id)->getValue() });
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID().startsWith (prefix))
                snap.push_back ({ ranged->getParameterID(), ranged->getValue() });
    const auto& effect = *effects[(size_t) effectParam->getIndex()];
    if (effect.changedInV1())
        snap.push_back ({ oldSoundId, effect.isFromBeforeV1() ? 1.0f : 0.0f });
    if (effect.changedSinceV1())
        snap.push_back ({ v1SoundId, effect.isFromV1() ? 1.0f : 0.0f });
    return snap;
}

void Lines::recall (const Snapshot& snap, const juce::String& undoName)
{
    const UndoHistory::ScopedGroup group (undo, undoName);
    auto set = [this] (const juce::String& id, float normalised)
    {
        if (auto* p = state.getParameter (id))
            if (std::abs (p->getValue() - normalised) > 1.0e-7f)
                UndoHistory::setAsGesture (*p, normalised);
    };
    for (const auto& v : snap) // the effect choice comes first, then its parameters
        set (v.id, v.normalised);

    // The effect is the stored one by now. Versions stored before v1.0.0 say nothing about its sound, and those
    // stored by v1.0.0 only whether it is an even older one.
    auto* effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    auto& effect = *effects[(size_t) effectParam->getIndex()];
    const auto isOld = [&snap] (const char* id)
    {
        const auto it = std::find_if (snap.begin(), snap.end(), [id] (const Value& s) { return s.id == id; });
        return it == snap.end() || it->normalised > 0.5f;
    };
    UndoHistory::changeSound (undo, effect, effect.changedInV1() && isOld (oldSoundId) ? Effect::Sound::beforeV1
                                            : isOld (v1SoundId) ? Effect::Sound::v1 : Effect::Sound::latest);

    // Settings from after the version was stored, by an older ÄfÄX: as it sounded then.
    for (const auto& v : capture())
        if (v.id != oldSoundId && v.id != v1SoundId && std::none_of (snap.begin(), snap.end(), [&v] (const Value& s) { return s.id == v.id; }))
        {
            auto normalised = state.getParameter (v.id)->getDefaultValue();
            for (const auto& old : legacyDefaults)
                if (v.id == old.id)
                    normalised = state.getParameter (v.id)->convertTo0to1 (old.value);
            set (v.id, normalised);
        }
}

void Lines::select (int line)
{
    if (line < 0 || line >= numLines || line == getActive())
        return;

    auto current = capture();
    Snapshot target;
    {
        const juce::ScopedLock sl (lock);
        lines[(size_t) active] = current;
        if (lines[(size_t) line].empty())
            lines[(size_t) line] = current;
        else
            target = lines[(size_t) line];
        active = line;
    }
    if (! target.empty())
        recall (target, "Line " + juce::String (line + 1));
}

void Lines::copyActiveTo (int line)
{
    if (line < 0 || line >= numLines || line == getActive())
        return;
    auto current = capture();
    const juce::ScopedLock sl (lock);
    lines[(size_t) active] = current;
    lines[(size_t) line] = current;
}

juce::ValueTree Lines::toValueTree() const
{
    const juce::ScopedLock sl (lock);
    juce::ValueTree tree (linesType);
    tree.setProperty (activeProp, active, nullptr);
    for (const auto& snap : lines)
    {
        juce::ValueTree lt (lineType);
        for (const auto& v : snap)
        {
            juce::ValueTree vt (valueType);
            vt.setProperty (idProp, v.id, nullptr);
            vt.setProperty (valueProp, v.normalised, nullptr);
            lt.appendChild (vt, nullptr);
        }
        tree.appendChild (lt, nullptr);
    }
    return tree;
}

void Lines::fromValueTree (const juce::ValueTree& tree)
{
    const juce::ScopedLock sl (lock);
    for (auto& snap : lines)
        snap.clear();
    active = 0;
    if (! tree.hasType (linesType))
        return;

    active = juce::jlimit (0, numLines - 1, (int) tree.getProperty (activeProp, 0));
    for (int i = 0; i < juce::jmin (numLines, tree.getNumChildren()); ++i)
        for (const auto& vt : tree.getChild (i))
            lines[(size_t) i].push_back ({ vt[idProp].toString(), juce::jlimit (0.0f, 1.0f, (float) vt[valueProp]) });
}

} // namespace afax
