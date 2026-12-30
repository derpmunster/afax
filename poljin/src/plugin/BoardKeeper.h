#pragma once
#include "EngineKeeper.h"
#include "ui/BoardModel.h"
#include <atomic>
#include <mutex>
#include <vector>

namespace poljin {

/** The order of the pedals: what the window shows, what the project keeps, what the engine plays, and the way back.
    Never for the audio thread. A host may open a project from any thread, so a lock keeps that apart from the window. */
class BoardKeeper final : public BoardModel
{
public:
    static constexpr std::size_t maxSteps = 100;

    BoardKeeper (EngineKeeper& e, juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s) : engine_ (e), processor_ (p), parameters_ (s) {}

    BoardOrder order() const override { const std::scoped_lock l (lock_); return order_; }
    bool setOrder (const BoardOrder&) override;
    bool canUndo() const override { const std::scoped_lock l (lock_); return ! undo_.empty(); }
    bool canRedo() const override { const std::scoped_lock l (lock_); return ! redo_.empty(); }
    void undo() override { step (undo_, redo_); }
    void redo() override { step (redo_, undo_); }
    juce::AudioProcessorValueTreeState& parameters() override { return parameters_; }

    void save (juce::ValueTree&) const;
    /** What is not there, or cannot be read, is an empty board. Forgets all steps of undo. */
    void load (const juce::ValueTree&);
    /** How long echoes may go on after the last sound. Any thread. */
    double tailSeconds() const noexcept { return rings_ ? 10.0 : 0.0; }

private:
    void play (const BoardOrder&);
    void step (std::vector<BoardOrder>& from, std::vector<BoardOrder>& to);
    void tellEveryone() { sendChangeMessage(); tellHost (processor_); }

    EngineKeeper& engine_;
    juce::AudioProcessor& processor_;
    juce::AudioProcessorValueTreeState& parameters_;
    mutable std::mutex lock_;
    BoardOrder order_ {};
    std::vector<BoardOrder> undo_, redo_; // the last step last
    std::atomic<bool> rings_ { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoardKeeper)
};

} // namespace poljin
