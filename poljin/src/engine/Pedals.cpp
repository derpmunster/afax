#include "Voiced.h"
#include "drive/Green.h"
#include "dynamics/Dynamics.h"
#include "drive/Modes.h"
#include "space/Space.h"
#include "unique/Unique.h"
#include <tkt/Pedals.h>
#include <algorithm>
#include <cmath>

namespace poljin {

// PERMANENT IDs, from the first release on: never rename or reuse a pedal ID, a knob ID or a menu ID, and never shorten
// or reorder a menu. The IDs, knobs, defaults and first places are Takatalvi's. IDs keep its spelling ("colour");
// what people read is US English.
static constexpr std::array<PedalInfo, kNumPedalTypes> table { {
    { PedalType::Routa, "routa", "Routa", "Noise Gate", "Noise gate that shuts fast and can listen to the clean string",
      { { { "threshold", "Threshold", 0.5f }, { "hold", "Hold", 0.2f }, { "release", "Release", 0.3f }, { "depth", "Depth", 1.0f } } }, 4,
      { { { "mode", "Mode", { "Clean string", "Own input" }, 2 } } }, 1, false },
    { PedalType::Paine, "paine", "Paine", "Compressor", "Compressor with the untouched sound blended back in",
      { { { "squeeze", "Squeeze", 0.5f }, { "attack", "Attack", 0.4f }, { "release", "Release", 0.4f }, { "blend", "Blend", 0.6f }, { "level", "Level", 0.5f } } }, 5,
      { { { "mode", "Mode", { "Blend", "Country squash", "Studio opto", "Studio FET" }, 4 } } }, 1, false },
    { PedalType::Isku, "isku", "Isku", "Attack Shaper", "Makes the start of each stroke harder or softer",
      { { { "strike", "Strike", 0.7f }, { "body", "Body", 0.5f }, { "focus", "Focus", 0.5f }, { "level", "Level", 0.5f } } }, 4,
      {}, 0, false },
    { PedalType::Pakkanen, "pakkanen", "Pakkanen", "Overdrive", "Tight overdrive that cuts the lows before the amp",
      { { { "drive", "Drive", 0.2f }, { "tone", "Tone", 0.5f }, { "tight", "Tight", 0.6f }, { "level", "Level", 0.5f } } }, 4,
      { { { "mode", "Mode", { "Tight", "Bite", "Green", "Gold", "Blues", "Boost" }, 6 } } }, 1, false },
    { PedalType::Ahjo, "ahjo", "Ahjo", "Distortion", "High-gain distortion that needs no amp to be loud",
      { { { "gain", "Gain", 0.6f }, { "low", "Low", 0.5f }, { "mid", "Mid", 0.5f }, { "high", "High", 0.5f }, { "level", "Level", 0.5f } } }, 5,
      { { { "mode", "Mode", { "Forge", "Saw", "Rodent", "Box" }, 4 } } }, 1, false },
    { PedalType::Halla, "halla", "Halla", "Fuzz", "Torn fuzz that chokes when the note dies",
      { { { "fuzz", "Fuzz", 0.7f }, { "tear", "Tear", 0.4f }, { "body", "Body", 0.5f }, { "tone", "Tone", 0.5f }, { "level", "Level", 0.5f } } }, 5,
      { { { "mode", "Mode", { "Torn", "Round", "Wall", "Octave" }, 4 } } }, 1, false },
    { PedalType::Railo, "railo", "Railo", "Octave, Harmony", "Adds an octave or a harmony, or bends the pitch",
      { { { "down", "Down", 0.6f }, { "up", "Up", 0.0f }, { "dry", "Dry", 0.7f }, { "tone", "Tone", 0.5f } } }, 4,
      { { { "mode", "Mode", { "Octaves", "Harmony", "Bend" }, 3 }, { "key", "Key", { "Follow", "Hold", "C/Am", "Db/Bbm", "D/Bm", "Eb/Cm", "E/C#m", "F/Dm", "F#/D#m", "G/Em", "Ab/Fm", "A/F#m",
          "Bb/Gm", "B/G#m" }, kKeyPlaces } } }, 2, false },
    { PedalType::Kide, "kide", "Kide", "Bitcrusher", "Crushes bits and sample rate",
      { { { "bits", "Bits", 0.4f }, { "rate", "Rate", 0.4f }, { "tone", "Tone", 0.6f }, { "blend", "Blend", 0.6f }, { "level", "Level", 0.5f } } }, 5,
      {}, 0, false },
    { PedalType::Avanto, "avanto", "Avanto", "Wah & Filter", "Filter and wah, moved by hand, by the playing or in time",
      { { { "frequency", "Frequency", 0.45f }, { "peak", "Peak", 0.5f }, { "amount", "Amount", 0.6f }, { "speed", "Speed", 0.5f }, { "blend", "Blend", 1.0f } } }, 5,
      { { { "mode", "Mode", { "By hand", "Playing", "In time" }, 3 } } }, 1, false },
    { PedalType::Tuisku, "tuisku", "Tuisku", "Tremolo & Chop", "Chops the sound in time with the song",
      { { { "depth", "Depth", 0.8f }, { "speed", "Speed", 0.5f }, { "shape", "Shape", 0.5f }, { "swing", "Swing", 0.0f }, { "blend", "Blend", 1.0f } } }, 5,
      { { { "mode", "Mode", { "Tremolo", "Stutter", "Gate", "Harmonic" }, 4 } } }, 1, false },
    { PedalType::Revontuli, "revontuli", "Revontuli", "Modulation", "Slow moving colors, a chorus and a rotary speaker",
      { { { "speed", "Speed", 0.25f }, { "depth", "Depth", 0.6f }, { "feedback", "Feedback", 0.4f }, { "colour", "Color", 0.5f }, { "blend", "Blend", 0.5f } } }, 5,
      { { { "mode", "Mode", { "Phaser", "Flanger", "Chorus", "Lamp vibe", "Rotary" }, 5 } } }, 1, false },
    { PedalType::Napa, "napa", "Napa", "Equalizer", "Equalizer with a tight low cut",
      { { { "cut", "Low cut", 0.3f }, { "low", "Low", 0.5f }, { "mud", "Low mid", 0.5f }, { "bite", "High mid", 0.5f }, { "high", "High", 0.5f }, { "level", "Level", 0.5f } } }, 6,
      {}, 0, false },
    { PedalType::Kaiku, "kaiku", "Kaiku", "Delay", "Delay, in time with the song or free",
      { { { "time", "Time", 0.5f }, { "repeats", "Repeats", 0.35f }, { "tone", "Tone", 0.45f }, { "drift", "Drift", 0.15f }, { "duck", "Duck", 0.3f }, { "blend", "Blend", 0.3f } } }, 6,
      { { { "mode", "Mode", { "In time", "Free" }, 2 }, { "voice", "Voice", { "Clean", "Tape", "Bucket", "Drum" }, 4 } } }, 2, true },
    { PedalType::Usva, "usva", "Usva", "Reverb", "Reverb from a small room to a frozen drone",
      { { { "size", "Size", 0.45f }, { "decay", "Decay", 0.4f }, { "tone", "Tone", 0.4f }, { "delay", "Pre-delay", 0.1f }, { "blend", "Blend", 0.25f } } }, 5,
      { { { "mode", "Mode", { "Room", "Frozen", "Plate", "Hall", "Hall 1978", "Spring" }, 6 } } }, 1, true },
    // No twin in Takatalvi.
    { PedalType::Hoyry, "hoyry", "Höyry", "Steam", "Steam that builds under a held note, whistles and hisses out",
      { { { "steam", "Steam", 0.5f }, { "pressure", "Pressure", 0.5f }, { "whistle", "Whistle", 0.4f }, { "valve", "Valve", 0.5f }, { "tone", "Tone", 0.5f }, { "blend", "Blend", 0.5f } } }, 6,
      { { { "mode", "Mode", { "Kettle", "Locomotive" }, 2 } } }, 1, false },
    { PedalType::Jarvenjaa, "jarvenjaa", "Järvenjää", "Lake Ice", "Chirps run through the sound as through a frozen lake",
      { { { "crack", "Crack", 0.5f }, { "ice", "Ice", 0.5f }, { "distance", "Distance", 0.4f }, { "repeats", "Repeats", 0.3f }, { "tone", "Tone", 0.5f }, { "blend", "Blend", 0.35f } } }, 6,
      { { { "mode", "Mode", { "Strokes", "Always" }, 2 } } }, 1, true },
    { PedalType::Kaamos, "kaamos", "Kaamos", "Swell & Hold", "Chords rise without a pick, and the last one stays under the solo",
      { { { "rise", "Rise", 0.4f }, { "hold", "Hold", 0.5f }, { "width", "Width", 0.5f }, { "tone", "Tone", 0.7f }, { "blend", "Blend", 0.5f } } }, 5,
      { { { "mode", "Mode", { "Rise", "Hold" }, 2 } } }, 1, true },
    { PedalType::Kantele, "kantele", "Kantele", "Ringing Strings", "Tuned strings that ring along in the key of the song",
      { { { "ring", "Ring", 0.5f }, { "touch", "Touch", 0.5f }, { "range", "Range", 0.5f }, { "tone", "Tone", 0.5f }, { "blend", "Blend", 0.35f } } }, 5,
      { { { "mode", "Mode", { "Scale", "Chord" }, 2 }, { "key", "Key", { "Follow", "Hold", "C/Am", "Db/Bbm", "D/Bm", "Eb/Cm", "E/C#m", "F/Dm", "F#/D#m", "G/Em", "Ab/Fm", "A/F#m",
          "Bb/Gm", "B/G#m" }, kKeyPlaces } } }, 2, true },
} };

const std::array<PedalInfo, kNumPedalTypes>& pedalTable() noexcept { return table; }
const PedalInfo& pedalInfo (PedalType t) noexcept { return table[static_cast<std::size_t> (t)]; }

int menuPlace (const Menu& m, float v) noexcept
{
    return std::clamp (static_cast<int> (std::lround (v * static_cast<float> (kMenuPlaces - 1))), 0, std::max (0, m.count - 1));
}

/** Takatalvi's pedal, with its own modes first. */
static int takatalvi (Voiced& v, PedalType t)
{
    const auto& original = tkt::pedalInfo (static_cast<tkt::PedalType> (t));
    auto sound = t == PedalType::Kaiku ? makeCleanEcho() : tkt::makePedal (static_cast<tkt::PedalType> (t));
    const int c = v.add ({ std::move (sound), original.numModes > 0 ? original.numKnobs : -1, std::max (1, original.numModes) });
    for (int m = 0; m < std::max (1, original.numModes); ++m) v.at (m, 0, c, m);
    return c;
}

std::unique_ptr<Processor> makePedal (PedalType t)
{
    auto v = std::make_unique<Voiced> (t);
    if (static_cast<int> (t) < tkt::kNumPedalTypes) takatalvi (*v, t);
    if (t == PedalType::Paine)
    {
        v->at (1, 0, v->add ({ makeCountrySquash() }));
        v->at (2, 0, v->add ({ makeStudioOpto() }));
        v->at (3, 0, v->add ({ makeStudioFet() }));
    }
    if (t == PedalType::Pakkanen)
    {
        v->at (2, 0, v->add ({ makeGreenDrive() }));
        v->at (3, 0, v->add ({ makeGoldDrive() }));
        v->at (4, 0, v->add ({ makeBluesDrive() }));
        v->at (5, 0, v->add ({ makeBoost() }));
    }
    if (t == PedalType::Ahjo)
    {
        v->at (2, 0, v->add ({ makeRodent() }));
        v->at (3, 0, v->add ({ makeBox() }));
    }
    if (t == PedalType::Halla)
    {
        v->at (1, 0, v->add ({ makeRound() }));
        v->at (2, 0, v->add ({ makeWall() }));
        v->at (3, 0, v->add ({ makeOctave() }));
    }
    if (t == PedalType::Tuisku) v->at (3, 0, v->add ({ makeHarmonic() }));
    if (t == PedalType::Revontuli)
    {
        v->at (2, 0, v->add ({ makeChorus() }));
        v->at (3, 0, v->add ({ makeLamp() }));
        v->at (4, 0, v->add ({ makeRotary() }));
    }
    if (t == PedalType::Railo)
    {
        const int harmony = v->add ({ makeHarmony(), kKeyParam, kKeyPlaces }), bend = v->add ({ makePitchBend() });
        for (int key = 0; key < kKeyPlaces; ++key)
        {
            v->at (0, key, 0);
            v->at (1, key, harmony, key);
            v->at (2, key, bend);
        }
    }
    if (t == PedalType::Kaiku)
    {
        const std::array circuits { v->add ({ makeTapeEcho(), kTapeMode, 2 }), v->add ({ makeBucketEcho(), kTapeMode, 2 }), v->add ({ makeDrumEcho(), kTapeMode, 2 }) };
        for (int voice = 0; voice < 3; ++voice)
            for (const int mode : { 0, 1 }) v->at (mode, 1 + voice, circuits[static_cast<std::size_t> (voice)], mode);
    }
    if (t == PedalType::Usva)
    {
        v->at (2, 0, v->add ({ makePlate() }));
        v->at (3, 0, v->add ({ makeHall() }));
        v->at (4, 0, v->add ({ makeOldHall() }));
        v->at (5, 0, v->add ({ makeSpring() }));
    }
    if (t == PedalType::Hoyry)
    {
        const int steam = v->add ({ makeSteam(), kSteamPlace, kSteamModes });
        for (int mode = 0; mode < kSteamModes; ++mode) v->at (mode, 0, steam, mode);
    }
    if (t == PedalType::Kaamos)
    {
        const int kaamos = v->add ({ makeKaamos(), kKaamosPlace, kKaamosModes });
        for (int mode = 0; mode < kKaamosModes; ++mode) v->at (mode, 0, kaamos, mode);
    }
    if (t == PedalType::Kantele)
    {
        const int strings = v->add ({ makeKantele(), kKantelePlace, kKantelePlaces });
        for (const int mode : { 0, 1 }) for (int key = 0; key < kKeyPlaces; ++key) v->at (mode, key, strings, mode * kKeyPlaces + key);
    }
    if (t == PedalType::Jarvenjaa)
    {
        const int ice = v->add ({ makeJarvenjaa(), kIcePlace, kIceModes });
        for (int mode = 0; mode < kIceModes; ++mode) v->at (mode, 0, ice, mode);
    }
    return v;
}

} // namespace poljin
