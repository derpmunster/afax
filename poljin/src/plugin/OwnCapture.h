#pragma once
#include "EngineKeeper.h"
#include "ui/Parts.h"
#include <memory>
#include <mutex>

namespace poljin {

/** The user's own capture of an amp, which `amp_model` has as its last choice. The project keeps the file itself, packed, if it isn't large,
    so that it opens on another computer. Of a large one it keeps where it is and what it was, and says so when it isn't there any more.

    Not for the audio thread. Sends a change message when there is another one. */
class OwnCapture final : public ui::CaptureModel
{
public:
    static constexpr std::size_t largestKept = 1 << 20; ///< bytes of the file

    OwnCapture (EngineKeeper& e, juce::AudioProcessor& p) : engine_ (e), processor_ (p) {}

    /** A `.nam` file. Gives back what is wrong with it, or nothing, and then all stays as it was. Does not choose it: that is `amp_model`. */
    juce::String load (const juce::File&) override;
    void clear() override;

    bool exists() const override { const std::scoped_lock l (lock_); return plays_; }
    juce::String name() const override { const std::scoped_lock l (lock_); return is_.name; }
    juce::String problem() const override { const std::scoped_lock l (lock_); return problem_; }

    bool isLarge() const override { const std::scoped_lock l (lock_); return is_.path.isNotEmpty(); }

    void save (juce::ValueTree&) const;
    void open (const juce::ValueTree&);

private:
    /** What the project says of it. */
    struct Is
    {
        juce::String name, path, hash, data;    ///< `path` and `hash` only of a large one, `data` only of another: packed, in Base64
        bool operator== (const Is&) const = default;
    };
    static Is isOf (const juce::File&, const juce::MemoryBlock&);
    juce::String take (const juce::MemoryBlock&);

    EngineKeeper& engine_;
    juce::AudioProcessor& processor_;
    mutable std::mutex lock_;
    Is is_;
    bool plays_ = false;
    juce::String problem_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnCapture)
};

} // namespace poljin
