// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Models.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "Processor.h"
#include "StringInstrument.h"
#include <memory>
#include <vector>

namespace tkt {

/** Every sound model, by name. The Engine is wired from these and never names a class. */

// core/src/strings/ (string engineer)
enum class PickupKind { TightHumbucker, ThickHumbucker, Clear };
enum class BassHand { Pick, Finger, Slap };
/** StringInstrument::setKind() changes the pickup, or the hand, later. */
std::unique_ptr<StringInstrument> makeGuitar (PickupKind);
std::unique_ptr<StringInstrument> makeBass (BassHand);

// core/src/tone/ (tone engineer). Parameter indices are listed beside each model.
/** Stereo in, stereo out. 0 threshold, 1 hold and release. Listens to Context::clean. */
std::unique_ptr<Processor> makeGate();
/** 0 drive, 1 low, 2 mid, 3 high, 4 tight, 5 level. Neutral at 0.5 except drive and tight. */
std::unique_ptr<Processor> makeIndustrialAmp();
/** The four amps, all with the industrial amp's parameters and all equally late, so that changing amps never
    changes the latency. The numbers are saved: add new ones at the end. */
enum class AmpKind { Clean = 0, Crunch = 1, Modern = 2, Industrial = 3 };
std::unique_ptr<Processor> makeGuitarAmp (AmpKind);
/** 0 microphone position (centre to edge), 1 distance, 2 model: closed four, open two, small and boxy
    (0, 0.5 and 1). Latency 0. */
std::unique_ptr<Processor> makeGuitarCabinet();
/** The user's own recording of a cabinet, one or two channels. `trim` cuts silence in front and long tails. */
struct Impulse { double rate = 48000.0; std::vector<float> l, r; };
/** Runs any impulse up to 200 ms, turned to the rate of prepare(), as loud as the modelled cabinet, with latency
    0. Not for the audio thread: a new impulse is a new processor, and the Engine fades to it. No parameters. */
std::unique_ptr<Processor> makeImpulseCabinet (const Impulse&);
/** The whole driven bass: split near 130 Hz, clean compressed low part, driven upper part, cabinet.
    0 drive, 1 low level, 2 high level, 3 tone. */
std::unique_ptr<Processor> makeDrivenBassRig();
/** Both have the driven rig's parameters and are equally late. The numbers are saved. */
enum class BassRigKind { Clean = 0, Driven = 1 };
std::unique_ptr<Processor> makeBassRig (BassRigKind);
/** Glue for the full mix: compression and a true-peak ceiling of -1 dBTP. 0 amount. */
std::unique_ptr<Processor> makeMaster();

// core/src/machine/
/** The machine layer: sine, saw and noise that follow the strokes, the pitch, the palm and the bends of one take.
    It plays like an instrument and is added to that take's strings before the gate, so it goes through the same
    pedals and the same amp. `kind` is unused. Silent, and next to free, while its level is 0.
    0 level (0 is off, 0.5 as loud as the strings, 1 dominant), 1 sine, 2 saw, 3 noise, 4 octave (0 down, 0.5 as
    played, 1 up), 5 decay (0 a click, 1 as long as the string), 6 tone (a filter that opens with every stroke). */
class MachineLayer : public StringInstrument
{
public:
    static constexpr int kNumParams = 7;
    /** `normalised` is 0 to 1. Smoothed. Between blocks, on the audio thread. */
    virtual void setParam (int index, float normalised) noexcept = 0;
};
std::unique_ptr<MachineLayer> makeMachine();

} // namespace tkt
