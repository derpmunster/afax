// From Takatalvi's plugins/OwnCabinet.h at 38f3e2b, changed for Poljin.
#pragma once
#include "EngineKeeper.h"
#include "ui/Parts.h"
#include <memory>
#include <mutex>

namespace poljin {

/** The user's own recording of a cabinet, which `cab_model` has as its last choice. The project keeps the audio
    itself, so that it opens on another computer, in 24 bits, and what is heard is made from what is kept.

    Not for the audio thread. Sends a change message when there is another one. */
class OwnCabinet final : public ui::CabinetModel
{
public:
    static constexpr double maxSeconds = 0.2;

    OwnCabinet (EngineKeeper& e, juce::AudioProcessor& p) : engine_ (e), processor_ (p) {}

    /** A WAV file, mono or stereo. What comes before the sound is cut off, and so is what comes after 200 ms. Gives
        back what is wrong with it, or nothing. Does not choose it: that is `cab_model`. */
    juce::String load (const juce::File&) override;
    juce::String load (std::unique_ptr<juce::InputStream>, const juce::String& name);
    void clear() override;

    bool exists() const override { const std::scoped_lock l (lock_); return ! audio_.isEmpty(); }
    /** The file's name, without its end. */
    juce::String name() const override { const std::scoped_lock l (lock_); return name_; }

    void save (juce::ValueTree&) const;
    void open (const juce::ValueTree&);

private:
    void play();
    tkt::Impulse impulse() const;

    EngineKeeper& engine_;
    juce::AudioProcessor& processor_;
    mutable std::mutex lock_;
    juce::MemoryBlock audio_;   // 24 bits, the smallest byte first, left and right by turns; the loudest sample is full scale
    int channels_ = 1;
    double rate_ = 48000;
    juce::String name_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnCabinet)
};

} // namespace poljin
