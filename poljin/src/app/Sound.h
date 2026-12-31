#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <vector>

/** Poljin as an app of its own: what a host does elsewhere. */
namespace poljin::app {

/** What the devices of this computer are reached through. On Windows the one with the least delay that still lets other programs be
    heard comes first. No ASIO: Steinberg wants a signed agreement for it (docs/DECISIONS.md, P21). */
class Devices : public juce::AudioDeviceManager
{
public:
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>&) override;
};

/** One input goes to both sides. Of more, the first two are left and right. None is silence. */
void route (const float* const* in, int numIn, float* left, float* right, int numSamples) noexcept;
/** The other way: to one output the mean of both sides, to more than two silence on the rest. `gain` moves in a line from `from` to `to`. */
void deliver (const float* left, const float* right, float* const* out, int numOut, int numSamples, float from, float to) noexcept;
/** Judged by its name. Only for a warning. */
bool looksLikeMicrophone (const juce::String& deviceName);

/** Plays a processor through the audio devices, and remembers which. Everything here is for the window thread but the callback.

    Nothing is heard until setOn (true). That belongs to one input device with one output device: when either becomes another one,
    whoever changed it, nothing is heard again, so that a guitar that is unplugged never leaves an open microphone in front of
    speakers. The devices and their setting are kept, and so is setOn. */
class Sound final : private juce::AudioIODeviceCallback, private juce::ChangeListener, private juce::AudioPlayHead
{
public:
    Sound (juce::AudioProcessor&, juce::PropertySet& kept, std::unique_ptr<juce::AudioDeviceManager> = std::make_unique<Devices>());
    ~Sound() override;

    bool isOn() const noexcept { return on_.load(); }
    void setOn (bool);

    /** Of everything that keeps time, in beats per minute. It is kept too. There is no song, so nothing ever plays or has a place in it. */
    double tempo() const noexcept { return tempo_.load (std::memory_order_relaxed); }
    void setTempo (double);

    using Setup = juce::AudioDeviceManager::AudioDeviceSetup;
    juce::AudioDeviceManager& devices() noexcept { return *devices_; }
    juce::AudioIODevice* device() const { return devices_->getCurrentAudioDevice(); }
    Setup setup() const { return devices_->getAudioDeviceSetup(); }
    /** Changes a part of the setup and keeps it. What went wrong, or nothing: then the setup before is back, if it still works. */
    juce::String change (const std::function<void (Setup&)>&);
    juce::String changeType (const juce::String& typeName);
    /** From the string to the ear, or 0 when nothing runs. Both the device and Poljin itself. */
    double delayMs() const;
    /** What a device said when it broke down. Forgotten when one starts. */
    juce::String trouble() const;
    /** The loudest that came in since the last call, on or off, 0 to 1 and over. */
    float takePeak() noexcept { return peak_.exchange (0.0f); }

private:
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceError (const juce::String&) override;
    juce::Optional<PositionInfo> getPosition() const override; ///< the audio thread asks once in each block
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void open();
    void openSomething();
    void smallBuffer();
    void keep();
    juce::String pair() const;
    juce::String present() const; ///< every device, to see that one has come or gone

    juce::AudioProcessor& processor_;
    juce::PropertySet& kept_;
    std::unique_ptr<juce::AudioDeviceManager> devices_;
    juce::String present_, trouble_;
    juce::CriticalSection lock_;  ///< of the two strings that a device's thread may reach
    juce::String onFor_;
    std::atomic<bool> on_ { false };
    std::atomic<float> peak_ { 0 };
    std::atomic<double> tempo_;
    static_assert (std::atomic<double>::is_always_lock_free);
    float gain_ = 0, step_ = 1;
    juce::AudioBuffer<float> audio_;
    juce::MidiBuffer noMidi_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sound)
};

} // namespace poljin::app
