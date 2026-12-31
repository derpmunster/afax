// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Table.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include <tkt/Pedals.h>

namespace tkt {

// PERMANENT IDs, like those in Params.cpp. Never rename or reuse a pedal ID or a knob ID, and never
// shorten or reorder a pedal's list of modes. Names, defaults and the one-line jobs are free to change
// until the first release; after it a default is part of every saved project and stays.
static constexpr std::array<PedalInfo, kNumPedalTypes> table { {
    { PedalType::Routa, "routa", "Routa", "Noise gate that shuts fast and can listen to the clean string",
      { { { "threshold", "Threshold", 0.5f }, { "hold", "Hold", 0.2f }, { "release", "Release", 0.3f }, { "depth", "Depth", 1.0f } } }, 4,
      { { "Clean string", "Own input" } }, 2 },
    { PedalType::Paine, "paine", "Paine", "Compressor with the untouched sound blended back in",
      { { { "squeeze", "Squeeze", 0.5f }, { "attack", "Attack", 0.4f }, { "release", "Release", 0.4f }, { "blend", "Blend", 0.6f }, { "level", "Level", 0.5f } } }, 5,
      { {  } }, 0 },
    { PedalType::Isku, "isku", "Isku", "Makes the start of each stroke harder or softer",
      { { { "strike", "Strike", 0.7f }, { "body", "Body", 0.5f }, { "focus", "Focus", 0.5f }, { "level", "Level", 0.5f } } }, 4,
      { {  } }, 0 },
    { PedalType::Pakkanen, "pakkanen", "Pakkanen", "Tight overdrive that cuts the lows before the amp",
      { { { "drive", "Drive", 0.2f }, { "tone", "Tone", 0.5f }, { "tight", "Tight", 0.6f }, { "level", "Level", 0.5f } } }, 4,
      { { "Tight", "Bite" } }, 2 },
    { PedalType::Ahjo, "ahjo", "Ahjo", "High-gain distortion that needs no amp to be loud",
      { { { "gain", "Gain", 0.6f }, { "low", "Low", 0.5f }, { "mid", "Mid", 0.5f }, { "high", "High", 0.5f }, { "level", "Level", 0.5f } } }, 5,
      { { "Forge", "Saw" } }, 2 },
    { PedalType::Halla, "halla", "Halla", "Torn fuzz that chokes when the note dies",
      { { { "fuzz", "Fuzz", 0.7f }, { "tear", "Tear", 0.4f }, { "body", "Body", 0.5f }, { "tone", "Tone", 0.5f }, { "level", "Level", 0.5f } } }, 5,
      { {  } }, 0 },
    { PedalType::Railo, "railo", "Railo", "Adds an octave below and above",
      { { { "down", "Down", 0.6f }, { "up", "Up", 0.0f }, { "dry", "Dry", 0.7f }, { "tone", "Tone", 0.5f } } }, 4,
      { {  } }, 0 },
    { PedalType::Kide, "kide", "Kide", "Crushes bits and sample rate",
      { { { "bits", "Bits", 0.4f }, { "rate", "Rate", 0.4f }, { "tone", "Tone", 0.6f }, { "blend", "Blend", 0.6f }, { "level", "Level", 0.5f } } }, 5,
      { {  } }, 0 },
    { PedalType::Avanto, "avanto", "Avanto", "Filter and wah, moved by hand, by the playing or in time",
      { { { "frequency", "Frequency", 0.45f }, { "peak", "Peak", 0.5f }, { "amount", "Amount", 0.6f }, { "speed", "Speed", 0.5f }, { "blend", "Blend", 1.0f } } }, 5,
      { { "By hand", "Playing", "In time" } }, 3 },
    { PedalType::Tuisku, "tuisku", "Tuisku", "Chops the sound in time with the song",
      { { { "depth", "Depth", 0.8f }, { "speed", "Speed", 0.5f }, { "shape", "Shape", 0.5f }, { "swing", "Swing", 0.0f }, { "blend", "Blend", 1.0f } } }, 5,
      { { "Tremolo", "Stutter", "Gate" } }, 3 },
    { PedalType::Revontuli, "revontuli", "Revontuli", "Slow moving colours: phaser and flanger",
      { { { "speed", "Speed", 0.25f }, { "depth", "Depth", 0.6f }, { "feedback", "Feedback", 0.4f }, { "colour", "Colour", 0.5f }, { "blend", "Blend", 0.5f } } }, 5,
      { { "Phaser", "Flanger" } }, 2 },
    { PedalType::Napa, "napa", "Napa", "Equaliser with a tight low cut",
      { { { "cut", "Low cut", 0.3f }, { "low", "Low", 0.5f }, { "mud", "Low mid", 0.5f }, { "bite", "High mid", 0.5f }, { "high", "High", 0.5f }, { "level", "Level", 0.5f } } }, 6,
      { {  } }, 0 },
    { PedalType::Kaiku, "kaiku", "Kaiku", "Delay, in time with the song or free",
      { { { "time", "Time", 0.5f }, { "repeats", "Repeats", 0.35f }, { "tone", "Tone", 0.45f }, { "drift", "Drift", 0.15f }, { "duck", "Duck", 0.3f }, { "blend", "Blend", 0.3f } } }, 6,
      { { "In time", "Free" } }, 2 },
    { PedalType::Usva, "usva", "Usva", "Reverb from a small room to a frozen drone",
      { { { "size", "Size", 0.45f }, { "decay", "Decay", 0.4f }, { "tone", "Tone", 0.4f }, { "delay", "Pre-delay", 0.1f }, { "blend", "Blend", 0.25f } } }, 5,
      { { "Room", "Frozen" } }, 2 },
} };

const std::array<PedalInfo, kNumPedalTypes>& pedalTable() noexcept { return table; }
const PedalInfo& pedalInfo (PedalType t) noexcept { return table[static_cast<std::size_t> (t)]; }

std::unique_ptr<Processor> makePedal (PedalType t)
{
    switch (t)
    {
        case PedalType::Routa: return makeRouta();
        case PedalType::Paine: return makePaine();
        case PedalType::Isku: return makeIsku();
        case PedalType::Pakkanen: return makePakkanen();
        case PedalType::Ahjo: return makeAhjo();
        case PedalType::Halla: return makeHalla();
        case PedalType::Railo: return makeRailo();
        case PedalType::Kide: return makeKide();
        case PedalType::Avanto: return makeAvanto();
        case PedalType::Tuisku: return makeTuisku();
        case PedalType::Revontuli: return makeRevontuli();
        case PedalType::Napa: return makeNapa();
        case PedalType::Kaiku: return makeKaiku();
        case PedalType::Usva: return makeUsva();
        case PedalType::Count: break;
    }
    return nullptr;
}

} // namespace tkt
