// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Processor.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once

namespace tkt {

struct Context
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double beat = 0.0;              ///< position of the first sample, in quarter notes
    bool playing = false;
    const float* clean = nullptr;   ///< mono clean input for sidechains, n samples, never null in process()
};

/** An amp, a cabinet or a pedal. Works in place on stereo. l and r never alias.

    The output must not depend on how the audio is cut into blocks. Smooth parameters per sample.
    Only prepare() may allocate. */
class Processor
{
public:
    virtual ~Processor() = default;

    virtual void prepare (double sampleRate, int maxBlock) = 0;
    /** Silence, with every parameter already at its target. */
    virtual void reset() noexcept = 0;
    /** `normalised` is 0 to 1. Called on the audio thread, between blocks. */
    virtual void setParam (int index, float normalised) noexcept = 0;
    virtual void process (float* l, float* r, int n, const Context&) noexcept = 0;
    /** Fixed after prepare(). */
    virtual int latencySamples() const noexcept = 0;

    /** True while it runs unheard before it is let into a sound that rings already: what it remembers of how hard
        it is played should be found in a few milliseconds. reset() does not change this. */
    virtual void hurry (bool) noexcept {}

    /** Becomes the exact twin of `other`: filters, envelopes, delay lines, smoothed parameters and all. After it
        both give the same output for the same input. `other` is of the same class and had the same prepare().
        Called on the audio thread, so it may not allocate. False if it cannot, and then nothing has changed.

        This is how a pedal keeps its sound, and its echoes, when a board is put in another order. If every
        member is a number, an array or a vector whose size is settled in prepare(), and none points into the
        object itself, it is one line:

            bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Kaiku&> (other); return true; } */
    virtual bool copyStateFrom (const Processor& /*other*/) noexcept { return false; }
};

} // namespace tkt
