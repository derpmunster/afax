#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <string_view>

namespace poljin {

/** False for text in which elements stand in each other deeper than anything of Poljin's, and for comments and declarations, which it never
    writes. JUCE calls itself for each element, so that a file made to do harm would run out of stack. */
inline bool isShallow (std::string_view xml) noexcept
{
    int depth = 0;
    bool inTag = false;
    char quote = 0;
    for (std::size_t i = 0; i < xml.size(); ++i)
    {
        const char c = xml[i], next = i + 1 < xml.size() ? xml[i + 1] : '\0';
        if (quote != 0) { if (c == quote) quote = 0; }
        else if (c == '<')
        {
            if (next == '!') return false;
            inTag = true;
            if (next == '/') --depth;
            else if (next != '?' && ++depth > 32) return false;
        }
        else if (! inTag) continue;
        else if (c == '"' || c == '\'') quote = c;
        else if (c == '>') inTag = false;
        else if (c == '/' && next == '>') --depth;
    }
    return true;
}

/** A saved project as getStateInformation() of a JUCE plugin writes it, or null. */
inline std::unique_ptr<juce::XmlElement> readState (const void* data, int size)
{
    if (size <= 8 || ! isShallow ({ static_cast<const char*> (data) + 8, static_cast<std::size_t> (size) - 8 })) return nullptr;
    return juce::AudioProcessor::getXmlFromBinary (data, size);
}

} // namespace poljin
