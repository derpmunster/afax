// The plugin without a host: what it saves, how it bypasses, and that its window opens.
#include "../AllocationCounter.h"
#include "../Test.h"
#include "../Tools.h"
#include "plugin/PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Window.h"
#include <set>

using namespace poljin;
using namespace testtools;

namespace {

constexpr int kAmpLamp[] { 180, 110 };

void set (PluginProcessor& p, const char* id, float plain)
{
    auto* parameter = p.parameters().getParameter (id);
    if (parameter == nullptr) throw std::runtime_error (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
}

juce::AudioBuffer<float> through (PluginProcessor& p, const Buffer& x, int block = 256)
{
    juce::AudioBuffer<float> out (2, static_cast<int> (x.size()));
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, x.data(), out.getNumSamples());
    juce::MidiBuffer midi;
    for (int at = 0; at < out.getNumSamples(); at += block)
    {
        float* channels[] { out.getWritePointer (0, at), out.getWritePointer (1, at) };
        juce::AudioBuffer<float> part (channels, 2, juce::jmin (block, out.getNumSamples() - at));
        p.processBlock (part, midi);
    }
    return out;
}

bool same (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < 2; ++c)
        if (! std::equal (a.getReadPointer (c), a.getReadPointer (c) + a.getNumSamples(), b.getReadPointer (c))) return false;
    return true;
}

} // namespace

int runTests (int, char**); // tests/main.cpp
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juce;
    return runTests (argc, argv);
}

TEST ("plugin", "a project that is saved and opened again sounds the same")
{
    const auto x = guitar (4);
    PluginProcessor a;
    a.board().setOrder (board ("pakkanen.1 paine.2 | kaiku.1 usva.1"));
    set (a, "ped_pakkanen_1_mode", 1);
    set (a, "ped_pakkanen_1_drive", 0.83f);
    set (a, "ped_kaiku_1_repeats", 0.61f);
    set (a, "amp_model", 2);
    set (a, "cab_model", 8);
    set (a, "input_gain", 3.3f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    PluginProcessor b;
    b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (a.board().order() == b.board().order());
    for (auto* p : { &a, &b }) { p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256); }
    CHECK (same (through (a, x), through (b, x)));
    b.setStateInformation ("nonsense", 8); // is passed over
    CHECK (a.board().order() == b.board().order());
}

TEST ("plugin", "undo and redo of the order")
{
    PluginProcessor p;
    p.board().setOrder (board ("routa.1 |"));
    p.board().setOrder (board ("routa.1 ahjo.1 |"));
    p.board().undo();
    CHECK (p.board().order() == board ("routa.1 |") && p.board().canRedo());
    p.board().redo();
    CHECK (p.board().order() == board ("routa.1 ahjo.1 |") && ! p.board().canRedo());
}

TEST ("plugin", "bypassed, it is a wire that is as late as the plugin")
{
    const auto x = guitar (2);
    PluginProcessor p;
    p.board().setOrder (board ("halla.1 | usva.1"));
    set (p, "bypass", 1);
    p.setRateAndBufferSizeDetails (48000, 256);
    p.prepareToPlay (48000, 256);
    const auto out = through (p, x);
    const auto late = static_cast<std::size_t> (p.getLatencySamples());
    int differ = 0;
    for (std::size_t i = late; i < x.size(); ++i) differ += ! juce::exactlyEqual (out.getSample (0, static_cast<int> (i)), x[i - late]);
    CHECK_NEAR ("samples that differ", differ, 0, 0);
}

TEST ("plugin", "playing allocates nothing, whatever the block size")
{
    PluginProcessor p;
    p.board().setOrder (board ("pakkanen.1 railo.1 | revontuli.1 kaiku.1 usva.1"));
    p.setRateAndBufferSizeDetails (48000, 64);
    p.prepareToPlay (48000, 64);
    juce::AudioBuffer<float> audio (2, 500); // more than was prepared
    audio.clear();
    juce::MidiBuffer midi;
    int count = 0;
    for (int i = 0; i < 2000; ++i)
    {
        juce::AudioBuffer<float> part (audio.getArrayOfWritePointers(), 2, i % 500);
        const AllocationCounter counter;
        p.processBlock (part, midi);
        count += counter.count();
    }
    CHECK_NEAR ("allocations", count, 0, 0);
}

TEST ("plugin", "a menu keeps its place in a host's automation however long it grows")
{
    PluginProcessor p;
    for (auto* each : p.inOrder())
        if (dynamic_cast<juce::AudioParameterInt*> (each) != nullptr) CHECK (each->getNumSteps() == kMenuPlaces);
    auto* mode = p.parameters().getParameter ("ped_pakkanen_1_mode");
    CHECK (mode->getText (menuValue (1), 32) == "Bite" && mode->getText (1.0f, 32) == mode->getText (menuValue (pedalInfo (PedalType::Pakkanen).menus[0].count - 1), 32));
}

/** POLJIN_PICTURES=<folder> keeps what the window looks like. */
TEST ("plugin", "the window opens, and draws at its smallest and at twice its size")
{
    PluginProcessor p;
    p.board().setOrder (board (juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURE_BOARD", "routa.1 paine.1 pakkanen.1 | kaiku.1 usva.1").toStdString()));
    for (const auto& [w, h] : { std::pair { 900, 560 }, std::pair { ui::Window::width, ui::Window::height }, std::pair { 2 * ui::Window::width, 2 * ui::Window::height } })
    {
        const std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
        window->setSize (w, h);
        const auto picture = window->createComponentSnapshot (window->getLocalBounds());
        std::set<juce::uint32> colors;
        for (int x = 0; x < picture.getWidth(); x += 7) for (int y = 0; y < picture.getHeight(); y += 7) colors.insert (picture.getPixelAt (x, y).getARGB());
        CHECK (colors.size() > 50);
        if (const auto folder = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); folder.isNotEmpty())
        {
            const auto file = juce::File (folder).getChildFile ("window-" + juce::String (w) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (picture, stream);
        }
        p.editorBeingDeleted (window.get());
    }
}

TEST ("plugin", "the amp's lamp is where tests/plugin/FlHost.cpp clicks it")
{
    PluginProcessor p;
    const std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
    window->setSize (ui::Window::width, ui::Window::height);
    CHECK (dynamic_cast<ui::Lamp*> (window->getComponentAt (kAmpLamp[0], kAmpLamp[1])) != nullptr);
    p.editorBeingDeleted (window.get());
}
