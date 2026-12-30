// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Performance.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <cstdint>

namespace tkt {

inline constexpr int kMaxStrings = 9;
inline constexpr int kMaxFret = 24;
/** Highest fretted note minus lowest fretted note that one hand can hold. */
inline constexpr int kMaxStretch = 5;

/** The numbers are stored and compared, so add new ones at the end. Power chords and tremolo
    picking are several strokes, not articulations. A bend is `Stroke::bendCents`. */
enum class Articulation : std::uint8_t
{
    Open = 0,
    PalmMute = 1,
    Dead = 2,
    HammerOn = 3,
    PullOff = 4,
    Slide = 5,
    Vibrato = 6,
    NaturalHarmonic = 7,
    PinchHarmonic = 8,
    Scrape = 9
};

/** One hit on one string. Mouse, MIDI and riffs all become this. String 0 is the LOWEST. */
struct Stroke
{
    int sampleOffset = 0;        ///< from the start of the next process() call
    std::uint8_t string = 0;     ///< 0 is the lowest
    std::uint8_t fret = 0;       ///< 0 to kMaxFret
    float velocity = 1.0f;       ///< 0 to 1
    Articulation art = Articulation::Open;
    float palm = 0.0f;           ///< 0 open to 1 tight
    bool up = false;
    float position = 0.2f;       ///< 0 at the bridge to 1 at the neck
    float bendCents = 0.0f;
};

/** A riff's stroke with the `palm_depth` knob at `depth`: at 1 as it is written, at 0 without a mute. */
inline Stroke lessMuted (Stroke s, float depth) noexcept
{
    s.palm *= depth;
    if (s.palm <= 0.0f && s.art == Articulation::PalmMute) s.art = Articulation::Open;
    return s;
}

struct Release
{
    int sampleOffset = 0;
    std::uint8_t string = 0;
};

/** A ringing string changes its pitch: a slide or a bend while the note is held. */
struct Bend
{
    int sampleOffset = 0;
    std::uint8_t string = 0;
    float cents = 0.0f;          ///< from the pitch of the fret it was struck on
};

/** Where strokes and releases go. An offset may lie beyond the next block; the receiver keeps it. */
class PerformanceSink
{
public:
    virtual ~PerformanceSink() = default;
    virtual void stroke (const Stroke&) noexcept = 0;
    virtual void release (const Release&) noexcept = 0;
    virtual void bend (const Bend&) noexcept {}
};

} // namespace tkt
