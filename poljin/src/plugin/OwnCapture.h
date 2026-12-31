#pragma once
#include "EngineKeeper.h"
#include "ui/Parts.h"
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace poljin {

/** The user's own capture of an amp, which `amp_model` has as its last choice. The project keeps the file itself, packed, if it isn't large,
    so that it opens on another computer. Of a large one it keeps where it is and what it was, and says so when it isn't there any more.

    Not for the audio thread. Sends a change message when there is another one. */
class OwnCapture final : public ui::CaptureModel, private juce::AsyncUpdater
{
public:
    static constexpr std::size_t largestKept = 1 << 20; ///< bytes of the file

    OwnCapture (EngineKeeper& e, juce::AudioProcessor& p) : engine_ (e), processor_ (p) {}
    ~OwnCapture() override { nextTurn(); reader_.waitForThreadToExit (-1); cancelPendingUpdate(); }

    /** A `.nam` file. Gives back what is wrong with it, or nothing. If something is, all stays as it was. Does not choose it: that is `amp_model`.
        Waits until it is read. */
    juce::String load (const juce::File&);
    /** The same on a thread of its own, for the window. */
    void load (const juce::File&, std::function<void (const juce::String&)> done) override;
    bool isLoading() const override { const std::scoped_lock l (lock_); return loading_; }
    using AsyncUpdater::handleUpdateNowIfNeeded; ///< for tests, which have no message loop
    void clear() override;

    bool exists() const override { const std::scoped_lock l (lock_); return plays_; }
    juce::String name() const override { const std::scoped_lock l (lock_); return is_.name; }
    juce::String problem() const override { const std::scoped_lock l (lock_); return problem_; }

    bool isLarge() const override { const std::scoped_lock l (lock_); return is_.path.isNotEmpty(); }

    void save (juce::ValueTree&) const;
    /** Waits until it is read: a host may play or render at once after it has opened a project. */
    void open (const juce::ValueTree&);

private:
    /** What the project says of it. */
    struct Is
    {
        juce::String name, path, hash, data;    ///< `path` and `hash` only of a large one, `data` only of another: packed, in Base64
        bool operator== (const Is&) const = default;
    };
    static Is isOf (const juce::File&, const juce::MemoryBlock&);
    using Done = std::function<void (const juce::String&)>;
    /** One that the window has asked for. `turn` says whether anything has come after it. */
    struct Wish { juce::File file; Done done; std::uint32_t turn = 0; };
    struct Reader final : juce::Thread
    {
        explicit Reader (OwnCapture& o) : juce::Thread ("Poljin reads a capture", 4 << 20), own (o) {} // room for Eigen and the JSON
        void run() override { own.readWishes(); }
        OwnCapture& own;
    };
    juce::String take (const juce::MemoryBlock&);
    juce::String read (const juce::File&, std::uint32_t turn);
    std::uint32_t nextTurn() { const std::scoped_lock l (lock_); wish_.reset(); loading_ = false; return ++turn_; }
    void readWishes();
    void handleAsyncUpdate() override;

    EngineKeeper& engine_;
    juce::AudioProcessor& processor_;
    std::mutex change_;                         ///< held while the engine gets another one, which may take long. Always before `lock_`
    mutable std::mutex lock_;                   ///< held for a moment only
    Is is_;
    bool plays_ = false, loading_ = false, reads_ = false; ///< `reads_`: the reader runs
    juce::String problem_;
    std::uint32_t turn_ = 0;
    std::optional<Wish> wish_;
    std::optional<std::pair<Done, juce::String>> over_;
    Reader reader_ { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OwnCapture)
};

} // namespace poljin
