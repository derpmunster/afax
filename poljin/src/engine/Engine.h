#pragma once
#include "Board.h"
#include "BoardText.h"
#include "Params.h"
#include "Quick.h"
#include "../cabinet/Cabinets.h"
#include "../drive/Amps.h"
#include "../ownamp/OwnAmp.h"
#include "../dynamics/InputStep.h"
#include "../dynamics/Tuner.h"
#include <KindSwitch.h>
#include <tkt/Handover.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace poljin {

struct Transport { double bpm = 120, beat = 0; bool playing = false; };

/** Where every knob and switch stands, plain, as in paramTable() and pedalParams(). */
struct Settings
{
    Settings();                                        ///< the defaults
    std::array<float, static_cast<std::size_t> (kNumParams)> params;
    std::vector<float> pedals;
};
struct BoardFile;
/** What a ready board sets (BoardFile.h), and the defaults for the rest. */
Settings settingsOf (const BoardFile&);

/** Poljin without a host: input, pedals, amp, cabinet, pedals, output.

    Threads. setBoard(), load(), setQuick(), setOwnCabinet(), setOwnAmp() and
    collect(): any thread but the audio thread, one at a time, also
    while it plays. prepare(): nothing may be playing. The rest belongs to the audio thread, which never waits, allocates or
    frees. The output doesn't depend on how the audio is cut into blocks.

    A change by hand, setBoard() or a knob, fades each part by itself. load() puts a whole other board in place: it gets pedals, an
    amp and a cabinet of its own, which come in one after the other, play along unheard until they have settled, and then there is one
    fade from all of the old to all of the new. What has a tail behind the old amp rings out beside it. */
class Engine
{
public:
    /** How long a loaded board plays along unheard, and how long the fade is, in seconds. In the last part of the
        first, what it remembers of how hard it is played moves as slowly as it always does. */
    static constexpr double kSettle = 0.100, kUnhurried = 0.020, kFade = 0.030;
    /** And before that, so much of what was played last is played to it as fast as it goes, by the thread that loads it. */
    static constexpr double kRehearsal = 1.0;

    Engine();
    ~Engine();

    void prepare (double sampleRate, int maxBlock);
    void setBoard (const BoardOrder& o) { setBoard (o, quick_); }
    /** With what the quick knobs move. Nothing: the usual map, which follows the board. */
    void setBoard (const BoardOrder&, const std::optional<QuickMap>&);
    void setQuick (const std::optional<QuickMap>& map) { setBoard (board(), map); }
    /** The board and every knob at once, but for what belongs to the player (keptByBoards()). Of several that come quickly the last one
        wins. What setParam() and setPedalParam() say after the audio thread has seen it (arrive()) is about the new board. */
    void load (const BoardOrder&, const std::optional<QuickMap>&, const Settings&);
    const BoardOrder& board() const noexcept { return latest_->board.order(); }
    /** An empty one takes it away. */
    void setOwnCabinet (const tkt::Impulse&);
    /** The same for the amp. False when there is no memory for it, and then all stays as it was. */
    bool setOwnAmp (std::shared_ptr<const Capture>);
    void collect();
    /** For tests: other pedals than makePedal(). */
    void setPedalFactory (PedalFactory f) { latest_->board.setFactory (factory_ = std::move (f)); }

    /** Looks whether a board was loaded. process() does it as well. For who sets parameters before each block, so that those of the
        loaded board aren't given to the one before it. */
    void arrive() noexcept;
    void reset() noexcept;
    /** While nobody listens, instead of a reset() that takes longer than a block of `n` samples lasts: does what there is time for.
        After it has said true, reset() is quick. Not to be mixed with process(). */
    bool resetSome (int n) noexcept;
    /** In the parameter's own unit; clamped. */
    void setParam (ParamId, float) noexcept;
    /** `index` is a place in pedalParams(); the value is plain, as there. */
    void setPedalParam (int index, float) noexcept;
    void process (float* l, float* r, int n, const Transport&) noexcept;

    /** The same for every amp, with the amp and the cabinet on or off. */
    int latencySamples() const noexcept { return latency_; }
    bool isChanging() const noexcept { return waiting_ != nullptr || next_ != nullptr || now_->board.isChanging() || heads_[head_].amp.isChanging() || heads_[head_].cabinet.isChanging(); }
    /** Boards from before whose echoes are still heard. */
    int ringing() const noexcept { return static_cast<int> (std::count_if (ringing_.begin(), ringing_.end(), [] (const Ringing& r) { return r.stand != nullptr; })); }
    /** What comes in after the input knob, as heard before all pedals. Of the last run of process(), for the tuner. */
    const std::vector<float>& clean() const noexcept { return clean_; }
    /** Any thread may read() it. It listens and the output is silent while the parameter `tuner` is on. */
    const Tuner& tuner() const noexcept { return tuner_; }
    /** For the window: start(), state(), progress(), gainDb(). */
    InputStep& inputStep() noexcept { return inputStep_; }

private:
    /** As late as the amps, for when they are off. */
    class Wire final : public Processor
    {
    public:
        void setLate (int samples) { late_ = samples; }
        void prepare (double, int) override { l_.assign (static_cast<std::size_t> (late_), 0.0f); r_ = l_; at_ = 0; }
        void reset() noexcept override { std::fill (l_.begin(), l_.end(), 0.0f); std::fill (r_.begin(), r_.end(), 0.0f); at_ = 0; }
        void setParam (int, float) noexcept override {}
        void process (float* l, float* r, int n, const Context&) noexcept override;
        int latencySamples() const noexcept override { return late_; }
    private:
        int late_ = 0;
        std::size_t at_ = 0;
        std::vector<float> l_, r_;
    };
    static constexpr std::size_t kHeads = 2;            ///< one for the board that plays, and one for the board that comes
    /** One for each head, since both may play it at once. */
    struct OwnCabinets { std::array<std::unique_ptr<Processor>, kHeads> each; };
    struct OwnAmps { std::array<std::unique_ptr<OwnAmp>, kHeads> each; };
    /** What the user loaded, what it replaces as long as that is heard, and what comes next. */
    template <typename T> struct Own
    {
        /** Null if there is none. */
        auto* at (std::size_t head) const noexcept { return now != nullptr ? now->each[head].get() : nullptr; }
        /** True if there is something new. Not while the one before is still heard. */
        bool take() noexcept
        {
            if (before != nullptr) return false;
            auto* next = news.take();
            if (next == nullptr) return false;
            before = std::exchange (now, next);
            return true;
        }
        /** `isUsed (head, processor)` */
        template <typename F> void retire (F&& isUsed) noexcept
        {
            if (before == nullptr) return;
            for (std::size_t i = 0; i < kHeads; ++i) if (isUsed (i, before->each[i].get())) return;
            tkt::Handover<T>::finish (std::exchange (before, nullptr));
        }
        tkt::Handover<T> news;
        T *now = nullptr, *before = nullptr;
    };
    /** Arrives after 20 ms, in a straight line. */
    struct Ramp
    {
        void aim (float to, int steps) noexcept { target = to; left = steps; step = (to - now) / static_cast<float> (steps); }
        void snap() noexcept { now = target; left = 0; }
        float next() noexcept { if (left > 0) now = --left == 0 ? target : now + step; return now; }
        float now = 1, target = 1, step = 0;
        int left = 0;
    };

    /** A board with everything that is set on it. A loaded one is built by load(), and from then on belongs to the audio thread until that
        has finished with it. Only the two mailboxes, of the board and of the plans, stay open for the thread that built it. */
    struct Stand
    {
        Stand (const Settings&, const BoardOrder&, const std::optional<QuickMap>&, const PedalFactory&);
        /** Where the knob stands. */
        float value (ParamId p) const noexcept { return params[static_cast<std::size_t> (p)]; }
        QuickPlan::Amounts quickKnobs() const noexcept;
        /** The same in the sound, with what the quick knobs add. */
        float moved (ParamId) const noexcept;
        float moved (int pedal, int slot) const noexcept;

        std::array<float, static_cast<std::size_t> (kNumParams)> params, heard; ///< as the knobs stand, and as in the sound
        std::array<std::array<float, static_cast<std::size_t> (kPedalSlots)>, static_cast<std::size_t> (kNumPedals)> hands {}; ///< as the knobs stand
        PedalValues pedals;                  ///< as in the sound
        Board board { 1, pedals };
        tkt::Handover<QuickPlan> plans;
        QuickPlan* plan = nullptr;
        std::atomic<bool> finished { false }; ///< the audio thread will not touch it again
    };
    /** The amps and cabinets between the pedals, and the output knob. */
    struct Head
    {
        std::array<std::unique_ptr<Processor>, kNumAmps> amps;
        std::array<std::unique_ptr<Processor>, kNumModelledCabinets> cabinets;
        Wire wire;
        tkt::KindSwitch amp, cabinet;
        Ramp output;
        void hurry (bool) noexcept;
    };
    /** A board from before that rings out, at a level that leaves room for the one that plays. Or the one that is being faded out, if
        something in it will ring. */
    struct Ringing
    {
        Stand* stand = nullptr;
        Ramp output;
        float level = 1, end = 1;            ///< `end` falls when its place is needed
        bool ends = false;
        std::uint32_t since = 0;             ///< which of them is the oldest
        std::vector<float> l, r;
    };

    static bool isPlayers (ParamId p) noexcept { return p == ParamId::Input || p == ParamId::Tuner || p == ParamId::Bypass; }
    static QuickPlan makePlan (const BoardOrder& o, const std::optional<QuickMap>& q) { return quickPlan (q.value_or (usualQuick (o)), o); }
    /** Whose knobs are turned. */
    Stand& newest() noexcept { return waiting_ != nullptr ? *waiting_ : next_ != nullptr ? *next_ : *now_; }
    /** The number of its head. */
    std::size_t newestHead() const noexcept { return next_ != nullptr ? 1 - head_ : head_; }
    Stand& standAt (std::size_t head) noexcept { return head == head_ ? *now_ : *next_; }
    void rehearse (Stand&) const;
    static void finish (Stand* s) noexcept { if (s != nullptr) s->finished.store (true, std::memory_order_release); }

    void apply (ParamId) noexcept;
    void choose (std::size_t head, bool atOnce) noexcept;
    void takeNews() noexcept;
    void takePlan() noexcept;
    void settle (const QuickPlan::Target&) noexcept;
    void settlePedal (int pedal, int slot) noexcept;
    void retireOwn() noexcept;
    void tuneOwnAmp (std::size_t head) noexcept;
    bool rinseOwnAmps (int n, bool all) noexcept;
    void dress (std::size_t head) noexcept;
    void hurryThrough() noexcept;
    void drop (Ringing&) noexcept;
    void remember (const float* clean, int n) noexcept;
    void startNext() noexcept;
    void enterPart() noexcept;
    void startFade() noexcept;
    void endFade() noexcept;
    void letGo (std::size_t head) noexcept;
    void playHead (Stand&, std::size_t head, float* l, float* r, int n, const Context&, const float* feed, int parts = kAllParts) noexcept;
    void playChange (float* l, float* r, int n, const Context&) noexcept;
    void playRinging (int n, const Context&) noexcept;
    void addRinging (float* l, float* r, int n) noexcept;

    PedalFactory factory_ = makePedal;
    std::vector<std::unique_ptr<Stand>> stands_;        ///< every one that exists. Not the audio thread's
    Stand* latest_;                                     ///< the last one that was loaded. Not the audio thread's
    std::optional<QuickMap> quick_;                     ///< the project's own. Not the audio thread's
    std::atomic<Stand*> mailbox_ { nullptr };

    std::array<Head, kHeads> heads_;
    /** The guitar of the last second, for rehearse(). The audio thread writes, and it does no harm if the other one reads a bit of an older
        second with it. */
    std::vector<std::atomic<float>> played_;
    std::atomic<std::uint32_t> playedAt_ { 0 };
    std::atomic<double> bpm_ { 120 }, beat_ { 0 };
    std::atomic<bool> playing_ { false };
    std::size_t head_ = 0;                              ///< of the board that plays
    Stand *now_, *next_ = nullptr, *waiting_ = nullptr;
    /** The first samples of a pedal, an amp or a cabinet that comes in cost a multiple of the later ones, and so does emptying it. So for each
        of them there is a moment of its own, this many samples after the last. */
    static constexpr int kPart = 32, kPrepared = 3, kAllParts = 1 << 20;
    int at_ = 0, hurried_ = 1, unheard_ = 1, fade_ = 1; ///< samples into a change, and where its parts end; under 0 while they come in
    int parts_ = 0;                                     ///< so many have
    double both_ = 0, olds_ = 0, fresh_ = 0;            ///< how alike the two are, summed up on the way
    float alike_ = 1;
    std::array<Ringing, 3> ringing_;
    Ringing* leaving_ = nullptr;                        ///< the one of them that is still being faded out
    std::uint32_t loads_ = 0;
    /** The power of what plays, of what rings and of the board before, over the last moments. */
    double newPower_ = 0, ringPower_ = 0, oldPower_ = 0;
    double powerStep_ = 1, forget_ = 1, levelDown_ = 1, levelUp_ = 1;
    float endStep_ = 1;

    Own<OwnCabinets> ownCabinet_;
    Own<OwnAmps> ownAmp_;

    Ramp input_, mute_;
    Tuner tuner_;
    InputStep inputStep_;
    double rate_ = 48000;
    int maxBlock_ = 0, latency_ = 0, rampSteps_ = 960;
    std::vector<float> clean_, spareL_, spareR_, oldL_, oldR_, feed_;
};

} // namespace poljin
