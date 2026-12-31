#pragma once
#include <juce_data_structures/juce_data_structures.h>

/** The little that the window remembers of a person, whatever the project: `~/Library/Application Support/Poljin/Window.settings`,
    `%APPDATA%\Poljin\Window.settings`. Window thread only. */
namespace poljin::ui::remembered {

/** A test may put it elsewhere. */
inline juce::File& file()
{
    static juce::File f = []
    {
        auto home = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        home = home.getChildFile ("Application Support");
       #endif
        return home.getChildFile ("Poljin").getChildFile ("Window.settings");
    }();
    return f;
}

inline constexpr const char* setInput = "set_input_suggested"; ///< that the input can be set was said once

/** Read again each time, since another Poljin may have written it. */
inline bool has (const char* what) { return juce::PropertiesFile (file(), {}).getBoolValue (what); }
inline void keep (const char* what)
{
    juce::PropertiesFile all (file(), {});
    all.setValue (what, true);
    all.saveIfNeeded(); // where that isn't possible, it is said again the next time
}

} // namespace poljin::ui::remembered
