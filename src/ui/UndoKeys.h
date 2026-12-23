#pragma once

#include "UndoHistory.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** Ctrl/Cmd+Z, +Shift+Z and +Y. Returns true when the key was one of them. */
inline bool handleUndoKey (UndoHistory& undo, const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (! mods.isCommandDown() || (key.getKeyCode() != 'Z' && key.getKeyCode() != 'Y'))
        return false;
    if (key.getKeyCode() == 'Y' || mods.isShiftDown())
        undo.redo();
    else
        undo.undo();
    return true;
}

} // namespace afax
