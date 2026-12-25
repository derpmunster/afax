#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace afax
{

/** How large somebody last made a window of ÄfÄX, for windows that nobody has resized yet. All projects and hosts share it.
    Without a file, as in the tests and the tools, every window opens at its normal size. */
class LastWindowSize
{
public:
    /** 1 is the normal size, which is also the answer when nothing or nonsense was saved. */
    double get() const
    {
        const double scale = file == juce::File() ? 1.0 : open().getDoubleValue (key, 1.0);
        return std::isfinite (scale) && scale > 0.0 ? scale : 1.0;
    }

    void set (double scale) const
    {
        if (file != juce::File())
            open().setValue (key, scale); // written as it goes out of scope
    }

    void setFile (const juce::File& f) { file = f; }

    /** AfAX.settings, in AppData on Windows and in Library/Application Support on a Mac. */
    static juce::File sharedFile() { return options().getDefaultFile(); }

private:
    static juce::PropertiesFile::Options options()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "AfAX";
        o.filenameSuffix = "settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX
        o.folderName = ".config/AfAX";
       #else
        o.folderName = "AfAX";
       #endif
        return o;
    }
    juce::PropertiesFile open() const { return juce::PropertiesFile (file, options()); }

    static inline const juce::String key { "windowScale" };
    juce::File file;
};

} // namespace afax
