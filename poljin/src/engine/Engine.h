#pragma once
#include "Board.h"
#include "BoardText.h"
#include "Params.h"
#include "Quick.h"
#include "../cabinet/Cabinets.h"
#include "../drive/Amps.h"
#include "../dynamics/InputStep.h"
#include "../dynamics/Tuner.h"
#include <KindSwitch.h>
#include <tkt/Handover.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace poljin {

struct Transport { double bpm = 120, beat = 0; bool playing = false; };

/** Poljin without a host: input, pedals, amp, cabinet, pedals, output.

    Threads. setBoard(), setQuick(), setOwnCabinet() and collect(): any thread but the audio thread, one at a time, also while it
    plays. prepare(): nothing may be playing. The rest belongs to the audio thread, which never waits, allocates or
    frees. The output doesn't depend on how the audio is cut into blocks. */
class Engine
{
public:
    Engine();
    ~Engine();

    void prepare (double sampleRate, int maxBlock);
    void setBoard (const BoardOrder& o) { setBoard (o, quick_); }
    /** With what the quick knobs move. Nothing: the usual map, which follows the board. */
    void setBoard (const BoardOrder&, const std::optional<QuickMap>&);
    void setQuick (const std::optional<QuickMap>& map) { setBoard (board(), map); }
    const BoardOrder& board() const noexcept { return board_.order(); }
    /** An empty one takes it away. */
    void setOwnCabinet (const tkt::Impulse&);
    void collect();
    /** For tests: other pedals than makePedal(). */
    void setPedalFactory (PedalFactory f) { board_.setFactory (std::move (f)); }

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
    bool isChanging() const noexcept { return board_.isChanging() || amp_.isChanging() || cabinet_.isChanging(); }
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
    struct Own { std::unique_ptr<Processor> cabinet; };
    /** Arrives after 20 ms, in a straight line. */
    struct Ramp
    {
        void aim (float to, int steps) noexcept { target = to; left = steps; step = (to - now) / static_cast<float> (steps); }
        void snap() noexcept { now = target; left = 0; }
        float next() noexcept { if (left > 0) now = --left == 0 ? target : now + step; return now; }
        float now = 1, target = 1, step = 0;
        int left = 0;
    };

    /** Where the knob stands. */
    float value (ParamId p) const noexcept { return params_[static_cast<std::size_t> (p)]; }
    void apply (ParamId) noexcept;
    void choose (bool atOnce) noexcept;
    void takeNews() noexcept;
    QuickPlan makePlan() const { return quickPlan (quick_.value_or (usualQuick (board_.order())), board_.order()); }
    void takePlan() noexcept;
    QuickPlan::Amounts quickKnobs() const noexcept;
    /** The same in the sound, with what the quick knobs add. */
    float moved (ParamId) const noexcept;
    float moved (int pedal, int slot) const noexcept;
    void settle (const QuickPlan::Target&) noexcept;
    void settlePedal (int pedal, int slot) noexcept;
    void retireCabinet() noexcept;

    PedalValues pedals_; ///< as in the sound
    std::array<std::array<float, static_cast<std::size_t> (kPedalSlots)>, static_cast<std::size_t> (kNumPedals)> hands_ {}; ///< as the knobs stand
    Board board_ { 1, pedals_ };
    std::array<std::unique_ptr<Processor>, kNumAmps> amps_;
    std::array<std::unique_ptr<Processor>, kNumModelledCabinets> cabinets_;
    Wire wire_;
    tkt::KindSwitch amp_, cabinet_;
    tkt::Handover<Own> news_;
    Own *own_ = nullptr, *ownBefore_ = nullptr;

    std::optional<QuickMap> quick_;      ///< the project's own. Not the audio thread's
    tkt::Handover<QuickPlan> plans_;
    QuickPlan* plan_ = nullptr;

    std::array<float, static_cast<std::size_t> (kNumParams)> params_ {}, heard_ {}; ///< as the knobs stand, and as in the sound
    Ramp input_, output_, mute_;
    Tuner tuner_;
    InputStep inputStep_;
    double rate_ = 48000;
    int maxBlock_ = 0, latency_ = 0, rampSteps_ = 960;
    std::vector<float> clean_, spareL_, spareR_;
};

} // namespace poljin
