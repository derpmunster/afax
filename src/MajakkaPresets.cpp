#include "Presets.h"

namespace afax
{

/** Majakka: starting points, the gear of the time, then rhythms and motion for everything else. Speeds in Hz suit
    playing without a click; the rest turns in time with the song. */
const std::vector<FactoryPreset>& getMajakkaPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::majakka;
    // Style: 0 Harmonic, 1 Optical, 2 Tube, 3 Pan. Flashes: 0 Every Turn, 1 3 of 4, 2 2 of 4, 3 3-3-2.
    // Note: 3 1/16, 5 1/8T, 6 1/8, 7 1/8D, 8 1/4T, 9 1/4, 10 1/4D, 12 1/2, 14 1/1, 15 2/1.
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Guitar, Brown Amp Swirl", { { "style", 0.0f }, { "depth", 75.0f }, { "rate", 4.6f }, { "notch", 70.0f }, { "drive", 30.0f }, { "level", 1.6f } }, P::character },
        { e, "Start Here: Guitar, Surf Chop", { { "style", 1.0f }, { "depth", 85.0f }, { "rate", 6.6f }, { "level", 1.9f } }, P::character },
        { e, "Start Here: Keys, Stage Piano Side to Side", { { "style", 3.0f }, { "depth", 80.0f }, { "shape", 25.0f }, { "rate", 4.2f } }, P::character },
        { e, "Start Here: Vocal, Lighthouse in the Fog", { { "style", 0.0f }, { "depth", 55.0f }, { "rate", 0.35f }, { "width", 100.0f }, { "split", 1100.0f }, { "notch", 35.0f }, { "drive", 0.0f }, { "level", 0.3f } }, P::character },
        { e, "Start Here: Pad, Pulsing Eighths", { { "style", 2.0f }, { "depth", 85.0f }, { "shape", 25.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "drive", 0.0f }, { "level", 1.7f } }, P::transform },
        { e, "Start Here: Pad, Chopped 3-3-2", { { "style", 2.0f }, { "depth", 100.0f }, { "shape", 75.0f }, { "flashes", 3.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "drive", 0.0f }, { "level", 4.6f } }, P::transform },
        { e, "Start Here: Synth, Faster When You Dig In", { { "style", 0.0f }, { "depth", 80.0f }, { "rate", 3.5f }, { "touchspeed", 90.0f }, { "width", 40.0f }, { "level", 1.6f } }, P::character },
        { e, "Start Here: Drums, Room That Breathes", { { "style", 0.0f }, { "depth", 60.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "split", 450.0f }, { "notch", 20.0f }, { "drive", 0.0f }, { "level", 1.8f } }, P::character },
        { e, "Start Here: Keys, Wide and Slow", { { "style", 3.0f }, { "depth", 65.0f }, { "rate", 1.6f } }, P::fit },
        { e, "Start Here: Bass, Highs Move and Lows Stay", { { "style", 0.0f }, { "depth", 35.0f }, { "rate", 5.0f }, { "split", 250.0f }, { "notch", 0.0f }, { "drive", 20.0f } }, P::fit },

        { e, "Guitar: Tube Amp, Slow and Low", { { "style", 2.0f }, { "depth", 70.0f }, { "rate", 3.2f }, { "drive", 45.0f }, { "level", 1.5f } }, P::character },
        { e, "Guitar: Small Combo, Late Night", { { "style", 2.0f }, { "depth", 50.0f }, { "rate", 5.2f }, { "drive", 30.0f }, { "level", 1.2f } }, P::character },
        { e, "Guitar: Shimmering Chords", { { "style", 0.0f }, { "depth", 60.0f }, { "rate", 6.2f }, { "split", 900.0f }, { "notch", 60.0f }, { "width", 50.0f }, { "drive", 15.0f }, { "level", 1.6f } }, P::character },
        { e, "Guitar: Comes Up as the Note Fades", { { "style", 1.0f }, { "depth", 65.0f }, { "rate", 5.4f }, { "touchdepth", -100.0f }, { "level", 0.7f } }, P::character },
        { e, "Guitar: Two Amps, One Each Side", { { "style", 1.0f }, { "depth", 70.0f }, { "rate", 4.8f }, { "width", 100.0f }, { "level", 0.9f } }, P::character },
        { e, "Amp: Tubes on Their Last Legs", { { "style", 2.0f }, { "depth", 95.0f }, { "rate", 4.0f }, { "drive", 100.0f }, { "lean", -20.0f }, { "level", 2.7f } }, P::transform },
        { e, "Blues: Swamp Pulse", { { "style", 2.0f }, { "depth", 80.0f }, { "shape", 10.0f }, { "rate", 2.4f }, { "drive", 60.0f }, { "level", 1.9f } }, P::character },
        { e, "Country: Lonesome Baritone", { { "style", 1.0f }, { "depth", 60.0f }, { "rate", 5.8f }, { "level", 0.6f } }, P::character },
        { e, "Rock: Eighth-Note Stutter Chords", { { "style", 1.0f }, { "depth", 100.0f }, { "shape", 60.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "level", 2.8f } }, P::transform },
        { e, "Psychedelic: Swirl Without a Phaser", { { "style", 0.0f }, { "depth", 100.0f }, { "rate", 1.4f }, { "notch", 100.0f }, { "split", 800.0f }, { "width", 50.0f }, { "drive", 40.0f }, { "level", 1.5f } }, P::transform },
        { e, "Shoegaze: Wall That Sways", { { "style", 0.0f }, { "depth", 85.0f }, { "sync", 1.0f }, { "note", 12.0f }, { "width", 100.0f }, { "notch", 80.0f }, { "drive", 50.0f }, { "level", 2.0f } }, P::character },

        { e, "Keys: Reed Piano, Built-In Vibrato", { { "style", 1.0f }, { "depth", 50.0f }, { "rate", 5.6f } }, P::character },
        { e, "Keys: Electric Piano, Hard Left and Right", { { "style", 3.0f }, { "depth", 100.0f }, { "shape", 70.0f }, { "sync", 1.0f }, { "note", 6.0f } }, P::transform },
        { e, "Keys: Organ, Shaking Tubes", { { "style", 2.0f }, { "depth", 45.0f }, { "rate", 6.8f }, { "drive", 50.0f }, { "width", 25.0f }, { "level", 1.2f } }, P::character },
        { e, "Soul: Ballad Piano Shimmer", { { "style", 0.0f }, { "depth", 40.0f }, { "rate", 4.8f }, { "split", 1200.0f }, { "notch", 30.0f }, { "width", 60.0f }, { "drive", 10.0f }, { "level", 0.3f } }, P::fit },
        { e, "R&B: Slow Sway on the Chords", { { "style", 3.0f }, { "depth", 55.0f }, { "sync", 1.0f }, { "note", 12.0f } }, P::fit },

        { e, "Vocal: Old Radio Wobble", { { "style", 2.0f }, { "depth", 55.0f }, { "rate", 6.0f }, { "drive", 70.0f }, { "level", 1.7f } }, P::character },
        { e, "Vocal: Harmonies That Circle You", { { "style", 3.0f }, { "depth", 70.0f }, { "sync", 1.0f }, { "note", 15.0f } }, P::character },
        { e, "Vocal: Ethereal, Into a Long Reverb", { { "style", 0.0f }, { "depth", 80.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "width", 100.0f }, { "split", 1400.0f }, { "notch", 50.0f }, { "drive", 0.0f }, { "level", 0.7f } }, P::character },
        { e, "Vocal: Chopped Into Sixteenths", { { "style", 2.0f }, { "depth", 100.0f }, { "shape", 80.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "drive", 0.0f }, { "level", 1.2f } }, P::transform },

        { e, "Synth: Pluck Out of a Pad", { { "style", 2.0f }, { "depth", 100.0f }, { "lean", 100.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "drive", 0.0f }, { "level", 2.2f } }, P::transform },
        { e, "Synth: Swells Into the Beat", { { "style", 2.0f }, { "depth", 95.0f }, { "lean", -85.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "drive", 0.0f }, { "level", 2.4f } }, P::transform },
        { e, "Synth: Lows and Highs Take Turns", { { "style", 0.0f }, { "depth", 100.0f }, { "shape", 55.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "split", 600.0f }, { "notch", 40.0f }, { "drive", 0.0f }, { "level", 1.0f } }, P::transform },
        { e, "Strings: Bows Going Back and Forth", { { "style", 2.0f }, { "depth", 60.0f }, { "shape", 20.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "width", 30.0f }, { "drive", 0.0f }, { "level", 1.3f } }, P::character },
        { e, "Bass: Eighth-Note Pulse, Same Every Bar", { { "style", 2.0f }, { "depth", 70.0f }, { "shape", 35.0f }, { "lean", 40.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "drive", 20.0f }, { "level", 1.1f } }, P::character },
        { e, "Hats: Lean From Side to Side", { { "style", 3.0f }, { "depth", 45.0f }, { "sync", 1.0f }, { "note", 9.0f } }, P::fit },
        { e, "Percussion: Round the Room", { { "style", 3.0f }, { "depth", 75.0f }, { "sync", 1.0f }, { "note", 14.0f } }, P::character },
        { e, "Drums: Loop in Triplet Waves", { { "style", 0.0f }, { "depth", 70.0f }, { "sync", 1.0f }, { "note", 5.0f }, { "split", 500.0f }, { "notch", 20.0f }, { "drive", 25.0f }, { "level", 0.7f } }, P::character },

        { e, "Rhythmic: Three On, One Off", { { "style", 2.0f }, { "depth", 100.0f }, { "shape", 80.0f }, { "flashes", 1.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "drive", 0.0f }, { "level", 2.2f } }, P::transform },
        { e, "Rhythmic: Dotted Waves", { { "style", 2.0f }, { "depth", 80.0f }, { "shape", 15.0f }, { "sync", 1.0f }, { "note", 7.0f }, { "width", 50.0f }, { "drive", 0.0f }, { "level", 1.5f } }, P::character },
        { e, "Trance: Sixteenth Gate, Left and Right", { { "style", 2.0f }, { "depth", 100.0f }, { "shape", 85.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "width", 100.0f }, { "drive", 0.0f }, { "level", 1.5f } }, P::transform },
        { e, "House: Chords That Bounce Off the Kick", { { "style", 2.0f }, { "depth", 85.0f }, { "shape", 20.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "start", 180.0f }, { "drive", 0.0f }, { "level", 1.8f } }, P::fit },
        { e, "Ambient: One Turn in Ten Seconds", { { "style", 0.0f }, { "depth", 90.0f }, { "rate", 0.1f }, { "width", 100.0f }, { "split", 900.0f }, { "notch", 60.0f }, { "drive", 0.0f }, { "level", 1.4f } }, P::character },
        { e, "Lo-Fi: Motor That Winds Down", { { "style", 2.0f }, { "depth", 60.0f }, { "rate", 4.0f }, { "touchspeed", 100.0f }, { "lean", 25.0f }, { "drive", 65.0f }, { "level", 1.5f } }, P::character },
        { e, "FX: Morse From the Rock", { { "style", 1.0f }, { "depth", 100.0f }, { "shape", 100.0f }, { "flashes", 3.0f }, { "sync", 1.0f }, { "note", 1.0f } }, P::transform },
    };
    return presets;
}

} // namespace afax
