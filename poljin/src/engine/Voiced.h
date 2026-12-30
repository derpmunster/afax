#pragma once
#include "Pedals.h"
#include "SlowTwin.h"
#include <vector>

namespace poljin {

/** A pedal whose switch chooses between circuits that have nothing in common, each a Processor of its own. One runs.

    During a change two do. A pedal without a tail fades between them, with the power kept level. In one with a tail
    only what goes in is faded: the old circuit rings on beside the new one until it is quiet, so echoes are never cut.
    One that would ring for ever, a frozen reverb, is turned down after ten seconds.
    A circuit that has not run starts from silence.

    A circuit has the pedal's knobs with the same numbers. Its own switch, if it has one, is its parameter `modeParam`. */
class Voiced final : public Processor, public SlowTwin
{
public:
    explicit Voiced (PedalType);

    /** The next `places` of the first menu, or of all places of both menus counted as mode + 8 * second. */
    struct Circuit { std::unique_ptr<Processor> sound; int modeParam = -1; int modes = 1; };
    /** Setting up only. Returns the circuit's number. */
    int add (Circuit);
    /** Place `mode` with `second` in the other menu plays `circuit`, set to its own mode `inner`. */
    void at (int mode, int second, int circuit, int inner = 0);

    void prepare (double sampleRate, int maxBlock) override;
    void reset() noexcept override;
    void setParam (int index, float normalised) noexcept override;
    void process (float* l, float* r, int n, const Context&) noexcept override;
    int latencySamples() const noexcept override { return 0; }
    void hurry (bool) noexcept override;
    bool copyStateFrom (const Processor& other) noexcept override { return copy (other, false); }
    /** Slowly where a circuit can, and at once where it can't. */
    bool startCopyFrom (const Processor& other) noexcept override { return copy (other, true); }
    void finishCopy() noexcept override;

private:
    static constexpr double kFade = 0.020, kUnheard = 0.008; ///< as in tkt::KindSwitch
    struct Way { int circuit = -1, inner = 0; };
    struct State
    {
        std::array<int, 2> place {};           ///< of each menu
        int now = 0, next = -1, wanted = 0;    ///< circuits
        int at = 0;                            ///< samples into a change
        double ab = 0, aa = 0, bb = 0;
        // With a tail:
        std::array<float, kMaxModes> feed {};  ///< how much of the input each circuit gets
        std::array<bool, kMaxModes> runs {};
        std::array<int, kMaxModes> quiet {}, age {}; ///< how long it has been quiet, and how long it has not been chosen
        bool hurried = false;
    };

    bool copy (const Processor&, bool slowly) noexcept;
    Way way() const noexcept;
    void follow() noexcept;                    ///< the menus
    void processFading (float*, float*, int, const Context&) noexcept;
    void processRinging (float*, float*, int, const Context&) noexcept;

    const PedalInfo& info_;
    std::vector<Circuit> circuits_;
    std::vector<SlowTwin*> slow_;              ///< the same circuits, or null
    std::array<std::array<Way, kMaxModes>, kMaxModes> ways_ {};
    State s_;
    int fade_ = 960, unheard_ = 384, quietEnough_ = 48000, longest_ = 480000, end_ = 144000;
    std::vector<float> dryL_, dryR_, outL_, outR_;
};

} // namespace poljin
