#pragma once
#include "EngineKeeper.h"
#include "ui/BoardModel.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace poljin {

/** The order of the pedals: what the window shows, what the project keeps, what the engine plays, and the way back.
    Never for the audio thread. A host may open a project from any thread, so a lock keeps that apart from the window. */
class BoardKeeper final : public BoardModel
{
public:
    static constexpr std::size_t maxSteps = 100;

    BoardKeeper (EngineKeeper& e, juce::AudioProcessor& p, juce::AudioProcessorValueTreeState&);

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
    /** How long echoes go on after the last sound, from the settings of the pedals that stand on the board and are on: that of the
        longest. Infinite for one that never ends. Any thread. */
    double tailSeconds() const noexcept;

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
    std::atomic<std::uint32_t> stands_ { 0 }; // one bit for each pedal on the board that has a tail
    struct Setting { const std::atomic<float>* value = nullptr; const PedalParam* info = nullptr; };
    std::array<std::array<Setting, static_cast<std::size_t> (kPedalSlots)>, static_cast<std::size_t> (kNumPedals)> settings_ {};
    std::array<const std::atomic<float>*, static_cast<std::size_t> (kNumPedals)> on_ {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoardKeeper)
};

} // namespace poljin
