#include "Lines.h"
#include "PluginProcessor.h"

namespace afax
{

namespace
{
    const juce::Identifier linesType { "LINES" }, lineType { "LINE" }, valueType { "P" };
    const juce::Identifier activeProp { "active" }, idProp { "id" }, valueProp { "v" };
} // namespace

Lines::Lines (juce::AudioProcessorValueTreeState& s, UndoHistory& u) : state (s), undo (u) {}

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
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID().startsWith (prefix))
                snap.push_back ({ ranged->getParameterID(), ranged->getValue() });
    return snap;
}

void Lines::recall (const Snapshot& snap, const juce::String& undoName)
{
    const UndoHistory::ScopedGroup group (undo, undoName);
    for (const auto& v : snap) // the effect choice comes first, then its parameters
        if (auto* p = state.getParameter (v.id))
            if (std::abs (p->getValue() - v.normalised) > 1.0e-7f)
                UndoHistory::setAsGesture (*p, v.normalised);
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
