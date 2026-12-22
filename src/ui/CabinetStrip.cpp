#include "CabinetStrip.h"

namespace afax
{

static constexpr const char* cabinetFiles = "*.wav;*.aif;*.aiff;*.flac";

CabinetStrip::CabinetStrip (AfaxProcessor& p, Dissari& d) : processor (p), effect (d)
{
    loadButton.setTooltip ("Load a speaker cabinet recording (impulse response) as WAV, AIFF or FLAC. You can also drop the file here.");
    clearButton.setTooltip ("Remove the cabinet file");
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a cabinet recording", juce::File(), cabinetFiles);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { use (fc.getResult()); });
    };
    clearButton.onClick = [this]
    {
        effect.getOwnCabinet().clear();
        setUsed (false);
        timerCallback();
    };
    addAndMakeVisible (loadButton);
    addAndMakeVisible (clearButton);
    startTimerHz (5);
    timerCallback();
}

CabinetStrip::~CabinetStrip() { stopTimer(); }

void CabinetStrip::setUsed (bool on)
{
    if (auto* prm = processor.getState().getParameter ("dissari.owncab"))
        UndoHistory::setAsGesture (*prm, on ? 1.0f : 0.0f);
}

void CabinetStrip::use (const juce::File& file)
{
    if (! file.existsAsFile())
        return;
    effect.getOwnCabinet().load (file);
    if (effect.getOwnCabinet().isLoaded())
        setUsed (true);
    timerCallback();
}

bool CabinetStrip::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac");
}

void CabinetStrip::filesDropped (const juce::StringArray& files, int, int) { use (juce::File (files[0])); }

void CabinetStrip::timerCallback()
{
    const auto& cab = effect.getOwnCabinet();
    const auto status = cab.getStatus();
    const auto text = status.isEmpty() ? juce::String ("Own cabinet: no file loaded") : "Own cabinet: " + status;
    clearButton.setEnabled (cab.hasPath());
    if (text != shown)
    {
        shown = text;
        repaint();
    }
}

void CabinetStrip::resized()
{
    auto r = getLocalBounds().reduced (4, 3);
    loadButton.setBounds (r.removeFromLeft (120));
    r.removeFromLeft (4);
    clearButton.setBounds (r.removeFromLeft (24));
    r.removeFromLeft (10);
    textArea = r;
}

void CabinetStrip::paint (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (findColour (juce::Label::textColourId).withAlpha (0.8f));
    g.setFont (juce::FontOptions (12.5f));
    g.drawFittedText (shown, textArea, juce::Justification::centredLeft, 1);
}

} // namespace afax
