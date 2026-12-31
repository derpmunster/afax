#include "Versions.h"
#include <utility>

namespace poljin {

static void keep (juce::ValueTree& state, const juce::String& name, bool is, const std::string& text)
{
    if (is) state.setProperty (name, juce::String::fromUTF8 (text.c_str()), nullptr);
    else    state.removeProperty (name, nullptr);
}

void saveReady (juce::ValueTree& state, const juce::String& name, const ReadyBoard* r)
{
    keep (state, name, r != nullptr, r != nullptr ? boardFileText (r->board, true) : std::string());
    keep (state, name + "_own", r != nullptr && r->own, "1");
}

std::shared_ptr<const ReadyBoard> loadReady (const juce::ValueTree& state, const juce::String& name)
{
    std::string why;
    auto board = parseBoardFile (state.getProperty (name).toString().toStdString(), why, true);
    return board ? std::make_shared<const ReadyBoard> (ReadyBoard { std::move (*board), state.hasProperty (name + "_own") }) : nullptr;
}

static juce::String nameOf (int i) { return "version_" + juce::String (i + 1); }

void Versions::save (juce::ValueTree& state) const
{
    keep (state, "version_now", now > 0, std::to_string (now + 1));
    for (int i = 0; i < count; ++i)
    {
        const auto& one = kept[static_cast<std::size_t> (i)];
        const bool is = i != now && one.has_value();
        const auto& lost = unread[static_cast<std::size_t> (i)];
        keep (state, nameOf (i), is || (i != now && ! lost.empty()), is ? boardFileText (one->board, true) : lost);
        saveReady (state, nameOf (i) + "_ready", is ? one->ready.get() : nullptr);
    }
}

Versions Versions::load (const juce::ValueTree& state)
{
    Versions v;
    v.now = juce::jlimit (1, count, static_cast<int> (state.getProperty ("version_now", 1))) - 1;
    for (int i = 0; i < count; ++i)
    {
        std::string why;
        if (i == v.now) continue;
        const auto text = state.getProperty (nameOf (i)).toString().toStdString();
        if (auto board = parseBoardFile (text, why, true); ! board) v.unread[static_cast<std::size_t> (i)] = text;
        else
            v.kept[static_cast<std::size_t> (i)] = Kept { std::move (*board), loadReady (state, nameOf (i) + "_ready") };
    }
    return v;
}

} // namespace poljin
