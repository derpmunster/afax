#pragma once
#include "Capture.h"
#include <memory>
#include <vector>

namespace nam { class DSP; }

namespace poljin {

/** Only for src/ownamp. */
class Capture
{
public:
    virtual ~Capture() = default;
    /** A model of its own, which runs at `rate` for up to `block` samples at a time and has settled on silence. Allocates and takes a while.
        Nothing if there is no memory. */
    virtual std::unique_ptr<nam::DSP> make (int block) const noexcept = 0;

    double rate = 48000;       ///< at which it was captured
    int memory = 0;            ///< samples after which it has forgotten what it heard
    float still = 0;           ///< what it gives for silence
    double gain = 1;           ///< what makes it as loud as the other amps
};

/** A guitar at -18 dBFS rms, which is what the input step aims for: plucked strings, one after the other and as a chord. */
std::vector<float> testGuitar (double seconds, double rate);
/** How loud it is through a speaker, roughly: mean power in dB of what is left between 100 Hz and 4 kHz. */
double speakerLevel (const float*, std::size_t count, double rate) noexcept;

} // namespace poljin
