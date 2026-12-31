#pragma once
#include "Sound.h"
#include <juce_data_structures/juce_data_structures.h>

namespace poljin::app {

/** One Poljin that plays, and what the app keeps between two starts: the whole board, the tempo, the devices and the window's place. */
class Session final : private juce::Timer
{
public:
    /** Opens where the last one ended. */
    explicit Session (juce::PropertiesFile&, std::unique_ptr<juce::AudioDeviceManager> = std::make_unique<Devices>());
    ~Session() override;

    juce::AudioProcessor& processor() noexcept { return *processor_; }
    Sound& sound() noexcept { return *sound_; }
    juce::PropertiesFile& kept() noexcept { return kept_; }

    void keep(); ///< writes it down now. A clock does that as well, so little is lost if the power goes.

    /** A file with everything that is set, as a music program keeps it in a project, and the tempo. What went wrong, or nothing. */
    juce::String save (const juce::File&);
    juce::String open (const juce::File&);
    /** What is wrong with it, or nothing: before anything is asked. */
    static juce::String check (const juce::File&);
    /** Is something set here that stands in no file? Also after a restart. The tuner and the bypass don't count. */
    bool isUnsaved() const;
    static constexpr const char* suffix = ".poljin";

private:
    void timerCallback() override { keep(); }
    static juce::String read (const juce::File&, juce::MemoryBlock&);
    juce::String mark() const; ///< a number of everything that is set
    void inFile() { kept_.setValue ("in_file", mark()); }

    juce::PropertiesFile& kept_;
    std::unique_ptr<juce::AudioProcessor> processor_;
    std::unique_ptr<Sound> sound_;
    juce::String asNew_;       ///< the mark of a Poljin that nobody has touched

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Session)
};

} // namespace poljin::app
