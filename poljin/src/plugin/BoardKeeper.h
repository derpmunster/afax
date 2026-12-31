#pragma once
#include "EngineKeeper.h"
#include "engine/BoardFile.h"
#include "ui/BoardModel.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace poljin {

/** The order of the pedals and what the quick knobs move: what the window shows, what the project keeps, what the engine plays, and
    the way back. Never for the audio thread. A host may open a project from any thread, so a lock keeps that apart from the window. */
class BoardKeeper final : public BoardModel
{
public:
    static constexpr std::size_t maxSteps = 100;

    BoardKeeper (EngineKeeper& e, juce::AudioProcessor& p, juce::AudioProcessorValueTreeState&);

    BoardOrder order() const override { const std::scoped_lock l (lock_); return now_.order; }
    bool setOrder (const BoardOrder&) override;
    bool canUndo() const override { const std::scoped_lock l (lock_); return ! undo_.empty(); }
    bool canRedo() const override { const std::scoped_lock l (lock_); return ! redo_.empty(); }
    void undo() override { step (undo_, redo_); }
    void redo() override { step (redo_, undo_); }
    juce::AudioProcessorValueTreeState& parameters() override { return parameters_; }

    /** What the quick knobs move now. */
    QuickMap quick() const override { const std::scoped_lock l (lock_); return now_.quick.value_or (usualQuick (now_.order)); }
    /** A map of the project's own, or with nothing the usual one again, which follows the board. One step of undo. False for a map that
        breaks a rule (isValid() says which). */
    bool setQuick (const std::optional<QuickMap>&);
    bool hasOwnQuick() const { const std::scoped_lock l (lock_); return now_.quick.has_value(); }

    //============================================================================== ready boards, for Boards
    /** The ready board that this one began as. */
    struct Ready
    {
        BoardFile board;           ///< as it was when it was loaded or saved, with the quick knobs
        bool own = false;          ///< the user's, and not Poljin's
    };
    std::shared_ptr<const Ready> ready() const { const std::scoped_lock l (lock_); return ready_; }
    void setReady (std::shared_ptr<const Ready>);
    /** Everything that a ready board sets, as it is now, without a name. The quick knobs stand in it by themselves as in a project, or are
        worked into what they move as in a file, so that it sounds the same with them at rest. */
    BoardFile capture (bool quickWorkedIn) const;
    /** Puts all of it in place, and the quick knobs at rest. One step of undo, which brings the parameters back as well. Window thread. */
    void load (const BoardFile&, bool own);

    //==============================================================================
    void save (juce::ValueTree&) const;
    /** What is not there, or cannot be read, is an empty board and the usual map. Forgets all steps of undo. */
    void load (const juce::ValueTree&);
    /** How long echoes go on after the last sound, from the settings of the pedals that stand on the board and are on: that of the
        longest. Infinite for one that never ends. Any thread. */
    double tailSeconds() const noexcept;

private:
    struct Board { BoardOrder order {}; std::optional<QuickMap> quick; };
    struct Everything { std::vector<float> values; std::shared_ptr<const Ready> ready; }; ///< values as touched_
    struct Step { Board board; std::optional<Everything> all; }; ///< the rest only where a ready board was loaded
    /** A parameter that ready boards set. */
    struct Touched { juce::RangedAudioParameter* parameter; std::string id; float def; int pedal; int places; ///< -1: none; 0: no menu
                     int quick; }; ///< which of the quick knobs, or -1

    void play (const Board&);
    void remember();
    void step (std::vector<Step>& from, std::vector<Step>& to);
    std::vector<float> values() const;
    void setValues (const std::vector<float>&);
    void tellEveryone() { sendChangeMessage(); tellHost (processor_); }

    EngineKeeper& engine_;
    juce::AudioProcessor& processor_;
    juce::AudioProcessorValueTreeState& parameters_;
    std::vector<Touched> touched_;
    mutable std::mutex lock_;
    Board now_;
    std::shared_ptr<const Ready> ready_;
    std::vector<Step> undo_, redo_; // the last step last

    // For tailSeconds()
    std::atomic<std::uint64_t> stands_ { 0 }; // one bit for each pedal on the board that has a tail
    struct Setting
    {
        const std::atomic<float>* value = nullptr;
        const PedalParam* info = nullptr;
        std::array<std::atomic<float>, static_cast<std::size_t> (kNumQuick)> amounts {}; // from the quick knobs
    };
    std::array<std::array<Setting, static_cast<std::size_t> (kPedalSlots)>, static_cast<std::size_t> (kNumPedals)> settings_ {};
    std::array<const std::atomic<float>*, static_cast<std::size_t> (kNumPedals)> on_ {};
    std::array<const std::atomic<float>*, static_cast<std::size_t> (kNumQuick)> quickKnobs_ {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoardKeeper)
};

} // namespace poljin
