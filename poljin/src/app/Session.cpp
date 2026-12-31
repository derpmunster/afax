#include "Session.h"
#include "Tempo.h"
#include "plugin/StateText.h"
#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>

namespace poljin::app {

static constexpr const char* kBoard = "board";
static constexpr const char* kTempo = "app_tempo"; ///< in a file. The plugin neither reads it nor minds it: a host has a tempo of its own

Session::Session (juce::PropertiesFile& kept, std::unique_ptr<juce::AudioDeviceManager> devices)
    : kept_ (kept), processor_ (juce::createPluginFilterOfType (juce::AudioProcessor::wrapperType_Standalone))
{
    asNew_ = mark();
    juce::MemoryBlock state;
    if (state.fromBase64Encoding (kept_.getValue (kBoard)) && ! state.isEmpty())
        processor_->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    sound_ = std::make_unique<Sound> (*processor_, kept_, std::move (devices));
    startTimer (15000);
}

Session::~Session() { keep(); }

void Session::keep()
{
    juce::MemoryBlock state;
    processor_->getStateInformation (state);
    kept_.setValue (kBoard, state.toBase64Encoding()); // the file is written only if this is another one
    kept_.saveIfNeeded();
}

juce::String Session::save (const juce::File& file)
{
    juce::MemoryBlock state;
    processor_->getStateInformation (state);
    if (const auto xml = readState (state.getData(), static_cast<int> (state.getSize())))
    {
        xml->setAttribute (kTempo, sound_->tempo());
        juce::AudioProcessor::copyXmlToBinary (*xml, state);
    }
    if (! file.replaceWithData (state.getData(), state.getSize())) return "The file can't be written. Try another folder";
    inFile();
    return {};
}

/** Rounded, since a value may change in its last bits on the way through a file. */
juce::String Session::mark() const
{
    juce::MemoryBlock block;
    processor_->getStateInformation (block);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
    if (xml == nullptr) return {};
    juce::StringArray all;
    for (int i = 0; i < xml->getNumAttributes(); ++i)
        if (const auto& name = xml->getAttributeName (i); name != "version" && name != kTempo) all.add (name + "=" + xml->getAttributeValue (i));
    for (const auto* p : xml->getChildIterator())
        if (const auto id = p->getStringAttribute ("id"); id != "tuner" && id != "bypass") all.add (id + "=" + juce::String (juce::roundToInt (p->getDoubleAttribute ("value") * 10000)));
    if (const double bpm = sound_ != nullptr ? sound_->tempo() : Tempo::usual; ! juce::exactlyEqual (bpm, Tempo::usual)) all.add ("tempo=" + Tempo::shown (bpm));
    all.sort (false);
    return juce::String::toHexString (all.joinIntoString ("\n").hashCode64());
}

bool Session::isUnsaved() const
{
    const auto now = mark();
    return now != asNew_ && now != kept_.getValue ("in_file");
}

juce::String Session::read (const juce::File& file, juce::MemoryBlock& state)
{
    if (file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (state)) return "The file can't be read";
    if (state.toString().startsWith ("poljin board")) return "This is a single board. Put it in Poljin's folder of boards, and it is in the list under Yours";
    const auto xml = readState (state.getData(), static_cast<int> (state.getSize()));
    return xml == nullptr || ! xml->hasTagName ("poljin") ? juce::String ("This file isn't from Poljin") : juce::String();
}

juce::String Session::check (const juce::File& file)
{
    juce::MemoryBlock state;
    return read (file, state);
}

juce::String Session::open (const juce::File& file)
{
    juce::MemoryBlock state;
    if (const auto wrong = read (file, state); wrong.isNotEmpty()) return wrong;
    processor_->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto xml = readState (state.getData(), static_cast<int> (state.getSize()));
    sound_->setTempo (xml->getDoubleAttribute (kTempo, Tempo::usual)); // a file from before had none, and everything ran at this
    inFile();
    keep();
    return {};
}

} // namespace poljin::app
