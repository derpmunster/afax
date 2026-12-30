#include "Session.h"
#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>

namespace poljin::app {

static constexpr const char* kBoard = "board";

Session::Session (juce::PropertiesFile& kept, std::unique_ptr<juce::AudioDeviceManager> devices)
    : kept_ (kept), processor_ (juce::createPluginFilterOfType (juce::AudioProcessor::wrapperType_Standalone))
{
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
    return file.replaceWithData (state.getData(), state.getSize()) ? juce::String() : "The file can't be written. Try another folder";
}

juce::String Session::open (const juce::File& file)
{
    juce::MemoryBlock state;
    if (file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (state)) return "The file can't be read";
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
    if (xml == nullptr || ! xml->hasTagName ("poljin")) return "This file isn't from Poljin";
    processor_->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    keep();
    return {};
}

} // namespace poljin::app
