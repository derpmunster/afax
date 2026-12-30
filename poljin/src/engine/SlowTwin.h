#pragma once
#include <tkt/Processor.h>

namespace poljin {

/** A second way for a pedal with a long memory to become the twin of another. copyStateFrom() copies seconds of sound at
    once, which at 192 kHz takes longer than a block of 64 samples lasts. Here only the small things are copied at once. The
    memory follows bit by bit with every process(), and what is not there yet is read where it lies in the other one. The
    output is the same to the last bit.

    In return the other one has to stay alive until finishCopy(), and to go on in step: whenever this one plays, the other has
    played the same samples before, and at most one block more. Not for the audio of two threads. */
class SlowTwin
{
public:
    virtual ~SlowTwin() = default;
    virtual bool startCopyFrom (const tkt::Processor&) noexcept = 0;
    /** What is left, at once. After this the other one is not needed. Costs nothing if nothing is left. */
    virtual void finishCopy() noexcept = 0;
};

} // namespace poljin
