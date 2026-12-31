#pragma once
// After Takatalvi's core/src/Board.h at 38f3e2b, with menus of more than one switch and pedals that say themselves
// whether they have a tail. The method is the same; its tests came along in tests/BoardTests.cpp.
#include "PedalParams.h"
#include "SlowTwin.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

namespace poljin {

using PedalFactory = std::function<std::unique_ptr<Processor> (PedalType)>;

/** What all pedals, both copies, are set to. The audio thread writes it, and whoever builds a board reads it. */
class PedalValues
{
public:
    static constexpr int kPerPedal = kPedalSlots;

    PedalValues();
    std::atomic<float>& at (int pedal, int index) noexcept { return values_[static_cast<std::size_t> (pedal)][static_cast<std::size_t> (index)]; }
    float get (int pedal, int index) const noexcept { return values_[static_cast<std::size_t> (pedal)][static_cast<std::size_t> (index)].load (std::memory_order_relaxed); }
    std::atomic<bool>& on (int pedal) noexcept { return on_[static_cast<std::size_t> (pedal)]; }
    bool isOn (int pedal) const noexcept { return on_[static_cast<std::size_t> (pedal)].load (std::memory_order_relaxed); }

private:
    std::array<std::array<std::atomic<float>, kPerPedal>, kNumPedals> values_ {};
    std::array<std::atomic<bool>, kNumPedals> on_ {};
};

/** The pedals of one board as they stand, and the change from one order to another.

    A board has lanes: one per take before the amp, and one after it, which all takes share. An order is
    built and prepared by the thread that calls setOrder(), and laid into a mailbox that holds one. The audio
    thread takes it out at the start of a block, unless it is still busy with the change before, so that after
    many quick changes the last one wins. Then, counted in samples and not in blocks:

      copy   one pedal after the other, the new instance becomes the twin of the one that is playing, so that
             filters, envelopes and echoes go on. From there on it plays along unheard. Until all are
             there, a delay still hears what its twin hears.
      warm   the new lane goes on unheard, until its pedals have settled in their new places. At the start of
             it, what the delays hear goes over to the new lane, from the old place to the new one in step, so
             that not even their next repeat has a seam.
      fade   from the old lane to the new one, with the power kept level.

    The old order is then marked as done, and freed by the next setOrder() or collect(). A lane whose pedals
    keep their order is handed over as it is and never fades.

    A delay or a reverb must not break off, and what it repeats must not change its sound on the way. When one
    leaves its lane, or another pedal has moved across it, the old instance goes on as a ghost beside the lane:
    it hears nothing more, and its echoes are added where they pass the same pedals as before. If some of those
    now stand on the wrong side of that place, the ghost has copies of its own, its trail. In its new place the
    pedal starts empty. When it comes back to where a ghost of it still rings, the two change places. A frozen
    reverb would never ring out, so it is moved with what is in it. Switched off, a tail rings out as well. */
class Board
{
public:
    /** How long the steps take, in seconds. Chosen by measurement, see Takatalvi's tests/board_tests.cpp. */
    struct Times
    {
        double warm = 0.050, fade = 0.020;
        double turn = 0.020;              ///< a pedal's switch, and what a delay hears from its old place to its new one
        double ring = 10.0, end = 3.0;    ///< a ghost rings this long and then fades, if it is not quiet before
        double quiet = 4.0;               ///< and it is over after this long under -100 dBFS
    };

    Board (int takes, const PedalValues&);
    ~Board();

    // Any thread but the audio thread, one at a time.
    void setFactory (PedalFactory f) { factory_ = std::move (f); }
    void setTimes (const Times& t) { times_ = t; }
    /** May run beside the audio thread. */
    void setOrder (const BoardOrder&);
    const BoardOrder& order() const noexcept { return target_; }
    /** Nothing may be playing. Ends all changes. */
    void prepare (double sampleRate, int maxBlock);
    /** Frees what is no longer played. May run beside the audio thread. */
    void collect();

    // Audio thread.
    void reset() noexcept;
    /** The same bit by bit, for when nobody listens and a block has no time for all: at least one pedal, and no more than
        `tails` with a tail, whose memory is what takes long. Call it until it says true, and don't play in between. Then a reset()
        costs little, because what is empty already is not emptied again. A new order or a full reset() starts it over. */
    bool resetSome (int tails) noexcept;
    /** How many of the next n samples can be played in one run, after begin(). Less than n when a change ends in
        between, so that the block size makes no difference to when the next one begins, or to how the parts are
        added up. */
    int longestRun (int n) const noexcept;
    /** Before the first lane of every run of at most maxBlock samples, and after the last. */
    void begin() noexcept;
    void end (int n) noexcept;
    /** For a whole board that comes in place of another (Engine::load()), just prepared and heard by nobody yet. It can play what was
        played last, between mute() and wait(), so that it stands as if it had been there. What repeats hears nothing of that, and
        nothing for the next `samples` after enter() either, or what rings in the board before would ring here once more.
        After wait() none of its pedals plays, and each enter() lets the next one in, because the first samples of a pedal cost a multiple
        of the later ones. */
    void mute() noexcept;
    void wait() noexcept { entered_ = 0; }
    void enter (int samples) noexcept;
    /** The pedals before the amp and behind it, as they play now. */
    int countBefore() const noexcept { return now_ != nullptr ? static_cast<int> (now_->lanes.front().size()) : 0; }
    int countAfter() const noexcept { return now_ != nullptr ? static_cast<int> (now_->lanes[takes_].size()) : 0; }
    /** What a drive or a compressor remembers of how hard it is played is found in a hurry. For a time in which nobody hears it. */
    void hurry (bool) noexcept;
    /** The board before, once nothing goes in any more: its tails ring out as if they were switched off. */
    void leave() noexcept;
    /** After leave(): is there still something to hear behind the amp? */
    bool rings() const noexcept;
    void before (int take, float* l, float* r, int n, const Context&) noexcept;
    void after (float* l, float* r, int n, const Context&) noexcept;
    /** False if nothing stands after the amp and nothing rings there. */
    bool hasAfter() const noexcept;
    bool isChanging() const noexcept { return next_ != nullptr; }
    /** An order has come that is not being played yet. */
    bool hasNews() const noexcept { return mailbox_.load (std::memory_order_relaxed) != nullptr; }
    /** Of a pedal that leaves the board nothing moves any more: it fades out, or rings out, as it was. */
    void valueChanged (int pedal, int index, float normalised) noexcept;
    void switched (int pedal, bool on) noexcept;

private:
    static constexpr int kMaxGhosts = 6;       ///< in one lane; with more, echoes move with their pedal

    /** Which instance in the lane before goes on here. */
    struct Source { enum class Kind { Nothing, Pedal, Ghost } kind = Kind::Nothing; int ghost = -1; };
    /** One place in a lane. */
    struct Slot
    {
        PedalId id;
        int ghost = -1;                        ///< a number of its own, or -1 for a pedal on the board
        Source source;
        std::vector<PedalId> trail;            ///< the pedals that only a ghost goes through, in order
    };

    /** One pedal in one lane. */
    struct Stage
    {
        PedalId id;
        int ghost = -1;
        Source source;
        bool tail = false;
        std::unique_ptr<Processor> pedal;
        SlowTwin* slow = nullptr;    ///< the same pedal, if its memory can be copied a little at a time
        std::array<float, PedalValues::kPerPedal> applied {};

        struct State
        {
            float turn = 1;          ///< 0 is off, 1 is on, and between them a switch being pressed
            float level = 1;         ///< of a tail that is running out
            bool on = true, asleep = false;
            int wait = 0;            ///< samples left before a pedal that was asleep is heard, or a tail hears
            int ringing = 0, quiet = 0;
        } state;

        const Stage* twin = nullptr; ///< while `follow` is over 0, part of the input is what this one hears
        int follow = 0;
        std::vector<float> tapL, tapR; ///< what a tail has heard in this run, for its twin in the new lane
        std::vector<std::unique_ptr<Stage>> trail;
    };
    using Lane = std::vector<std::unique_ptr<Stage>>;

    struct Order
    {
        std::vector<Slot> before, after;       ///< never changes, unlike the lanes, so the builder can read it
        bool sameBefore = false, sameAfter = false; ///< those lanes are empty here; the ones that play are taken over
        std::uint64_t stands = 0;              ///< a bit for each pedal that is on the board, by PedalId::index()
        std::vector<Lane> lanes;               ///< one per take, and last the one after the amp
        std::atomic<bool> done { false };      ///< the audio thread will not touch it again
    };

    struct Fade { double ab = 0, aa = 0, bb = 0; float correlation = 1; };

    std::unique_ptr<Order> build (const BoardOrder&, const Order* last);
    std::vector<Slot> slotsFor (const std::vector<PedalId>&, bool before, const std::vector<Slot>& last) const;
    std::unique_ptr<Stage> buildStage (PedalId) const;
    Lane buildLane (const std::vector<Slot>&) const;
    std::atomic<bool>& gone (std::size_t lane, int ghost) const noexcept { return gone_[lane * kMaxGhosts + static_cast<std::size_t> (ghost)]; }
    bool isGone (bool before, int ghost) const noexcept;

    template <typename Function> void everyStage (Function&&) noexcept;
    void take (Order*) noexcept;
    void finish() noexcept;
    void refresh (Stage&) noexcept;
    void stayAsItWas (Stage&, const Stage& before) noexcept;
    bool isStanding (int pedal) const noexcept;
    void resetStage (Stage&) noexcept;
    void startStage (std::size_t lane, Stage&, const Lane& old, int offset) noexcept;
    void playLane (std::size_t lane, float* l, float* r, int n, const Context&) noexcept;
    void playStage (Stage&, float* l, float* r, int n, int offset, const Context&) noexcept;
    void playGhost (std::size_t lane, Stage&, float* l, float* r, int n, int offset, const Context&) noexcept;
    float stillOld (Stage&) const noexcept;
    void ring (Stage::State&, float l, float r) const noexcept;

    const std::size_t takes_;
    const PedalValues& values_;
    PedalFactory factory_;
    Times times_;

    // The builder's.
    BoardOrder target_;
    std::vector<std::unique_ptr<Order>> owned_; ///< every order that exists, the newest last
    double rate_ = 0;
    int maxBlock_ = 0;

    // Between the threads.
    std::atomic<Order*> mailbox_ { nullptr };
    std::unique_ptr<std::atomic<bool>[]> gone_; ///< per lane and ghost: it has rung out

    // The audio thread's.
    Order *now_ = nullptr, *next_ = nullptr;
    static constexpr int kAll = 1 << 20;
    int entered_ = kAll;                        ///< so many of the pedals play, see wait()
    std::size_t resetAt_ = 0;                   ///< of resetSome(): how many stages are done
    int at_ = 0;                                ///< samples since the change began
    int copyEnd_ = 0, warmEnd_ = 0, fadeEnd_ = 0;
    int warm_ = 0, fade_ = 0, turn_ = 1, ring_ = 0, quiet_ = 0;
    float turnStep_ = 1, endStep_ = 1;
    std::vector<Fade> fades_;
    std::vector<float> newL_, newR_, dryL_, dryR_, wetL_, wetR_;
};

} // namespace poljin
