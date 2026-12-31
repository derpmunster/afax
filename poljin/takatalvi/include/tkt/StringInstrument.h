// Copied from github.com/derpmunster/takatalvi, core/include/tkt/StringInstrument.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "Performance.h"
#include "Tuning.h"
#include <cstdint>

namespace tkt {

/** A guitar or a bass, up to and including its pickup. Output is mono, before any amp.

    Level: a full-force open low string peaks near -12 dBFS.

    Timing: the Engine cuts the block at every event. By the time stroke() or release() is called,
    sampleOffset is always 0 and the event happens on the first sample of the next process() call.

    Block size: process() is called with n from 1 to maxBlock, cut at arbitrary places. The output
    must not depend on where the cuts fall, so count samples and never "once per call" (see Rng.h).

    A stroke on a string that still rings takes the string over; no release comes first.

    Only prepare() may allocate. */
class StringInstrument
{
public:
    virtual ~StringInstrument() = default;

    virtual void prepare (double sampleRate, int maxBlock) = 0;
    /** Silence, and the start of the random sequence for this seed. */
    virtual void reset (std::uint64_t seed) noexcept = 0;
    /** Takes effect from the next stroke. */
    virtual void setTuning (const Tuning&) noexcept = 0;
    /** Another pickup (PickupKind) or another hand (BassHand), from the next stroke of each string. What rings is
        not cut off and does not jump. An unknown number changes nothing. */
    virtual void setKind (int kind) noexcept { (void) kind; }

    virtual void stroke (const Stroke&) noexcept = 0;
    virtual void release (const Release&) noexcept = 0;
    /** Moves a held string to `cents` from its fret's pitch, smoothly. Called right after stroke(), the
        note starts there. Ignored on a string that is silent or let go. The next stroke starts anew. */
    virtual void bend (int string, float cents) noexcept { (void) string; (void) cents; }

    /** Overwrites mono[0..n). */
    virtual void process (float* mono, int n) noexcept = 0;
};

} // namespace tkt
