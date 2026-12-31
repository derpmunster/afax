#pragma once
#include "Capture.h"
#include "../drive/Amps.h"
#include <memory>

namespace poljin {

/** The last choice of the amp menu: a capture that the user loads. Until there is one, the first amp stands in for it. */
inline constexpr int kOwnAmpPlace = 7;
inline constexpr int kNumAmpPlaces = kOwnAmpPlace + 1;
inline constexpr std::string_view kOwnAmpName = "Own amp";
static_assert (kNumAmps == kOwnAmpPlace); // a place is permanent: the next amp of Poljin's own goes behind it

/** It hears both sides together and gives both the same, since a capture is of one amp and costs a lot.

    Gain and Master are trims before and after, and the other four a tone stack behind it that does nothing in the middle. Sag does nothing. */
class OwnAmp : public tkt::Processor
{
public:
    /** Before prepare(): how late it shall be. */
    virtual void setLate (int samples) noexcept = 0;
    /** How much later than that it is, in samples: only where the other amps aren't late at all and the capture has another sample rate. */
    virtual double extraLate() const noexcept = 0;
    /** False when there was no memory for it. */
    virtual bool works() const noexcept = 0;
    /** What the model remembers can't be wiped, it has to hear silence for a while. reset() leaves that to this: up to `n` samples of it, on
        the audio thread, while nobody listens. True when nothing is left. */
    virtual bool rinse (int n) noexcept = 0;
};
std::unique_ptr<OwnAmp> makeOwnAmp (std::shared_ptr<const Capture>);

} // namespace poljin
