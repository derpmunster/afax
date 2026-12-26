#include "Movement.h"
#include "Presets.h"

namespace afax
{

/** Peikko (v0.8.0): singers of every size, drums, basses, chords, and sounds turned to stone. Anything that
    joins a song moves by octaves, fifths or fourths, so it stays in key. */
const std::vector<FactoryPreset>& getPeikkoPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::peikko;
    auto to = [] (const char* control) { return (float) Movement::targetFor (control); };
    // Mode: 0 Voice, 1 Drums, 2 Texture. Melody: 0 Own, 1 Nearest Note, 2 One Note. Grain at 10 is Auto.
    // Repeat: 1 a beat, 2 half a bar, 3 a bar, 4 two bars. When: 0 every 2nd time, 1 every 4th, 2 three times out of 4,
    // 3 and 4 at the end of 4 and 8 bars, 5 Hold. Scatter By: 0 grains, then 1/16, 1/8 and 1/4 notes.
    // Motion's settings: source 0 shape, 1 input level, 2 sidechain. Shapes: 0 sine, 1 triangle, 2 rising,
    // 3 falling, 4 square, 5 random steps, 6 random drift. Lengths: 9 = 1/4, 12 = 1/2, 14 to 16 = 1, 2, 4 bars.
    // The depth is a share of the knob's whole way, so 25 on Pitch is one octave from top to bottom.
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Vocal, Same Tune, Bigger Singer", { { "formant", -3.5f } }, P::character },
        { e, "Start Here: Vocal, Same Tune, Smaller Singer", { { "formant", 3.5f } }, P::character },
        { e, "Start Here: Vocal, Wide Double", { { "spread", 65.0f } }, P::fit },
        { e, "Start Here: Vocal, Shadow an Octave Below", { { "pitch", -12.0f }, { "formant", -2.0f }, { "spread", 25.0f }, { "mix", 38.0f } }, P::fit },
        { e, "Start Here: Vocal, Goblin", { { "pitch", 12.0f }, { "formant", 8.0f } }, P::transform },
        { e, "Start Here: Vocal, Giant", { { "pitch", -12.0f }, { "formant", -8.0f } }, P::transform },
        { e, "Start Here: Drums, Bigger Kit", { { "mode", 1.0f }, { "pitch", -4.0f } }, P::character },
        { e, "Start Here: Drums, Loop in a New Order", { { "mode", 1.0f }, { "scatter", 70.0f } }, P::transform },
        { e, "Start Here: Bass, Octave Down Beside It", { { "pitch", -12.0f }, { "formant", -3.0f }, { "mix", 50.0f } }, P::fit },
        { e, "Start Here: Keys, Halo an Octave Above",
          { { "mode", 2.0f }, { "pitch", 12.0f }, { "scatter", 20.0f }, { "spread", 80.0f }, { "mix", 40.0f } }, P::character },
        { e, "Start Here: Pad, Turned to Stone", { { "mode", 2.0f }, { "scatter", 45.0f }, { "spread", 70.0f }, { "freeze", 1.0f } }, P::transform },
        { e, "Start Here: Mix, Whole Song Down a Semitone", { { "mode", 2.0f }, { "pitch", -1.0f } }, P::fit },

        // Voices
        { e, "Vocal: Helium", { { "formant", 8.0f } }, P::transform },
        { e, "Vocal: Octave Up, Still a Grown-Up", { { "pitch", 12.0f }, { "formant", 1.5f }, { "spread", 20.0f } }, P::transform },
        { e, "Vocal: Robot on One Note", { { "melody", 2.0f }, { "note", 57.0f }, { "glide", 0.0f }, { "formant", -1.0f } }, P::transform },
        { e, "Vocal: Monk on a Low Note", { { "melody", 2.0f }, { "note", 45.0f }, { "glide", 0.0f }, { "formant", -4.0f }, { "spread", 45.0f } }, P::transform },
        { e, "Vocal: Every Note Snapped", { { "melody", 1.0f }, { "glide", 0.0f } }, P::character },
        { e, "Vocal: Gently in Tune", { { "melody", 1.0f }, { "glide", 110.0f } }, P::fix },
        { e, "Vocal: Held Vowels", { { "grain", 170.0f }, { "spread", 25.0f } }, P::transform },
        { e, "Vocal: Words Fall Apart", { { "scatter", 80.0f }, { "scatterby", 2.0f }, { "spread", 40.0f } }, P::transform },
        { e, "Vocal: Last Half Bar Repeat", { { "repeat", 2.0f } }, P::transform },
        { e, "Vocal: Last Word of the Bar Again", { { "repeat", 1.0f }, { "repeatwhen", 1.0f } }, P::transform },
        { e, "Vocal: Chopped on the Eighths", { { "scatter", 45.0f }, { "scatterby", 2.0f } }, P::transform },
        { e, "Vocal: Louder Is Smaller",
          { { "formant", -4.0f }, { "motion", 1.0f }, { "motion_source", 1.0f }, { "motion_target", to ("peikko.formant") }, { "motion_depth", 40.0f },
            { "motion_speed", 120.0f } }, P::character },
        { e, "Voice: Monster in the Radio Play", { { "pitch", -7.0f }, { "formant", -11.0f }, { "scatter", 12.0f } }, P::transform },
        { e, "Voice: Anonymous Witness", { { "pitch", -5.0f }, { "formant", -5.0f }, { "grain", 45.0f } }, P::transform },
        { e, "Voice: Tiny Narrator", { { "pitch", 5.0f }, { "formant", 6.0f } }, P::transform },
        { e, "Voice: More Chest for a Thin Voice", { { "formant", -1.5f } }, P::fix },
        { e, "Voice: Less Boom for a Big Voice", { { "formant", 1.2f } }, P::fix },
        { e, "Voice: One Person, Whole Crowd", { { "mode", 2.0f }, { "grain", 130.0f }, { "scatter", 75.0f }, { "spread", 100.0f }, { "mix", 75.0f } }, P::transform },
        { e, "Pop: Vocal Fifth Above the Hook", { { "pitch", 7.0f }, { "formant", 1.5f }, { "spread", 45.0f }, { "mix", 38.0f } }, P::fit },
        { e, "Pop: Vocal Sparkle an Octave Above", { { "pitch", 12.0f }, { "formant", 3.0f }, { "spread", 60.0f }, { "mix", 28.0f } }, P::fit },
        { e, "R&B: Vocal Fourth Below, Tucked In", { { "pitch", -5.0f }, { "formant", -1.0f }, { "spread", 50.0f }, { "mix", 36.0f } }, P::fit },
        { e, "Hip-Hop: Vocal Ad-Lib, Pitched Down", { { "pitch", -5.0f }, { "formant", -5.0f }, { "spread", 25.0f } }, P::transform },
        { e, "Hip-Hop: Vocal Hook, Octave Down", { { "pitch", -12.0f }, { "formant", -4.0f } }, P::transform },
        { e, "House: Vocal Chop for the Drop", { { "pitch", 12.0f }, { "formant", 5.0f }, { "grain", 60.0f }, { "spread", 35.0f } }, P::transform },
        { e, "Psychedelic: Voice With a Breathing Throat",
          { { "spread", 30.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.formant") }, { "motion_depth", 45.0f }, { "motion_note", 14.0f }, { "motion_shape", 0.0f } }, P::transform },
        { e, "Electronic: Voice on Two Keys",
          { { "melody", 2.0f }, { "note", 51.0f }, { "glide", 0.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.note") }, { "motion_depth", 20.0f }, { "motion_note", 9.0f },
            { "motion_shape", 4.0f } }, P::transform },

        // Drums
        { e, "Drums: Last Bar Repeat", { { "mode", 1.0f }, { "repeat", 3.0f } }, P::transform },
        { e, "Drums: Kit for Goblins", { { "mode", 1.0f }, { "pitch", 8.0f } }, P::transform },
        { e, "Drums: Second Drummer, Bigger Drums", { { "mode", 1.0f }, { "pitch", -8.0f }, { "spread", 30.0f }, { "mix", 48.0f } }, P::character },
        { e, "Drums: Same Pitch, Deeper Shells", { { "mode", 1.0f }, { "formant", -6.0f } }, P::character },
        { e, "Drums: Beat From a Slow Sampler", { { "mode", 1.0f }, { "pitch", -3.0f }, { "formant", -2.0f }, { "grain", 32.0f } }, P::character },
        { e, "Drums: Last Hit Rolls On", { { "mode", 1.0f }, { "freeze", 1.0f } }, P::transform },
        { e, "Drums: Machine-Gun Roll", { { "mode", 1.0f }, { "freeze", 1.0f }, { "grain", 62.5f } }, P::transform },
        { e, "Kick: Two Steps Deeper", { { "mode", 1.0f }, { "pitch", -2.0f } }, P::fit },
        { e, "Snare: Tuned Up to Cut Through", { { "mode", 1.0f }, { "pitch", 3.0f } }, P::fit },
        { e, "Snare: Fat Twin Below", { { "mode", 1.0f }, { "pitch", -7.0f }, { "spread", 35.0f }, { "mix", 42.0f } }, P::character },
        { e, "Hats: Smaller and Sharper", { { "mode", 1.0f }, { "pitch", 5.0f } }, P::character },
        { e, "Percussion: Hand Drums Become Toms", { { "mode", 1.0f }, { "pitch", -12.0f } }, P::transform },
        { e, "Drum and Bass: Break, Up Three and Reshuffled", { { "mode", 1.0f }, { "pitch", 3.0f }, { "scatter", 45.0f } }, P::transform },

        // Basses and one note at a time
        { e, "Bass: Octave Up for Small Speakers", { { "pitch", 12.0f }, { "formant", 3.0f }, { "mix", 35.0f } }, P::fit },
        { e, "Bass: Power Chord From One Note", { { "pitch", 7.0f }, { "formant", 2.0f }, { "mix", 40.0f } }, P::character },
        { e, "Bass: Bigger Body, Same Notes", { { "formant", -4.0f } }, P::character },

        // Chords, pads and whole songs
        { e, "Guitar: Twelve Strings", { { "mode", 2.0f }, { "pitch", 12.0f }, { "spread", 40.0f }, { "mix", 34.0f } }, P::character },
        { e, "Guitar: Baritone", { { "mode", 2.0f }, { "pitch", -5.0f }, { "formant", -2.0f } }, P::transform },
        { e, "Keys: Piano in a Doll's House", { { "mode", 2.0f }, { "pitch", 12.0f }, { "formant", 6.0f } }, P::transform },
        { e, "Synth: Weight an Octave Below", { { "mode", 2.0f }, { "pitch", -12.0f }, { "formant", -2.0f }, { "mix", 42.0f } }, P::fit },
        { e, "Synth: Pad in Splinters", { { "mode", 2.0f }, { "scatter", 85.0f }, { "scatterby", 1.0f }, { "spread", 70.0f } }, P::transform },
        { e, "Synth: Notes in a New Order", { { "mode", 2.0f }, { "scatter", 60.0f }, { "scatterby", 2.0f } }, P::transform },
        { e, "Synth: Arpeggio Rewritten", { { "mode", 2.0f }, { "scatter", 50.0f }, { "scatterby", 1.0f } }, P::transform },
        { e, "Keys: Chords Trade Places", { { "mode", 2.0f }, { "scatter", 60.0f }, { "scatterby", 3.0f } }, P::transform },
        { e, "Strings: More Chairs", { { "mode", 2.0f }, { "scatter", 22.0f }, { "spread", 75.0f } }, P::fit },
        { e, "Brass & Winds: Section From One Horn", { { "mode", 2.0f }, { "scatter", 12.0f }, { "spread", 90.0f }, { "formant", -1.0f } }, P::fit },
        { e, "Ambient: Cloud From Any Chord", { { "mode", 2.0f }, { "grain", 220.0f }, { "scatter", 75.0f }, { "spread", 100.0f } }, P::transform },
        { e, "Ambient: Stone Choir", { { "mode", 2.0f }, { "grain", 260.0f }, { "scatter", 80.0f }, { "spread", 100.0f }, { "formant", -2.5f }, { "freeze", 1.0f } }, P::transform },
        { e, "Ambient: Glitter Above the Clouds",
          { { "mode", 2.0f }, { "pitch", 12.0f }, { "grain", 45.0f }, { "scatter", 75.0f }, { "spread", 100.0f }, { "mix", 45.0f } }, P::transform },
        { e, "Space: Low Moon Behind the Chords", { { "mode", 2.0f }, { "pitch", -12.0f }, { "scatter", 35.0f }, { "spread", 60.0f }, { "mix", 46.0f } }, P::character },
        { e, "Cinematic: Mountain Wakes Up",
          { { "mode", 2.0f }, { "pitch", -12.0f }, { "formant", -6.0f }, { "grain", 180.0f }, { "scatter", 30.0f }, { "spread", 50.0f } }, P::transform },
        { e, "Shoegaze: Wall Behind the Wall", { { "mode", 2.0f }, { "grain", 300.0f }, { "scatter", 55.0f }, { "spread", 90.0f }, { "mix", 62.0f } }, P::character },
        // Repeats that do what they say. In Texture the sound passes through whole, whatever it is.
        { e, "Rhythmic: Last Bar Repeat", { { "mode", 2.0f }, { "repeat", 3.0f } }, P::transform },
        { e, "Rhythmic: Last Bar, Three More Times", { { "mode", 2.0f }, { "repeat", 3.0f }, { "repeatwhen", 2.0f } }, P::transform },
        { e, "Rhythmic: Last Two Bars Repeat", { { "mode", 2.0f }, { "repeat", 4.0f } }, P::transform },
        { e, "Rhythmic: Last Half Bar Repeat", { { "mode", 2.0f }, { "repeat", 2.0f } }, P::transform },
        { e, "Rhythmic: Last Beat Repeat", { { "mode", 2.0f }, { "repeat", 1.0f } }, P::transform },
        { e, "Rhythmic: Beat Repeat at the End of Each Bar", { { "mode", 2.0f }, { "repeat", 1.0f }, { "repeatwhen", 1.0f } }, P::transform },
        { e, "Rhythmic: Bar Repeat Every Four Bars", { { "mode", 2.0f }, { "repeat", 3.0f }, { "repeatwhen", 3.0f } }, P::transform },
        { e, "Rhythmic: Bar Repeat Every Eight Bars", { { "mode", 2.0f }, { "repeat", 3.0f }, { "repeatwhen", 4.0f } }, P::transform },
        { e, "Rhythmic: Every Other Beat an Octave Up",
          { { "mode", 2.0f }, { "pitch", 6.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.pitch") }, { "motion_depth", -25.0f }, { "motion_note", 12.0f }, { "motion_shape", 4.0f } },
          P::transform },
        { e, "Rhythmic: Every Other Beat in Pieces",
          { { "mode", 2.0f }, { "scatter", 50.0f }, { "scatterby", 1.0f }, { "spread", 40.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.scatter") }, { "motion_depth", -100.0f }, { "motion_note", 12.0f },
            { "motion_shape", 4.0f } }, P::transform },
        { e, "Rhythmic: Drums Reshuffled Every Other Bar",
          { { "mode", 1.0f }, { "scatter", 50.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.scatter") }, { "motion_depth", -100.0f }, { "motion_note", 15.0f }, { "motion_shape", 4.0f } },
          P::transform },
        { e, "FX: Hold the Last Bar", { { "mode", 2.0f }, { "repeat", 3.0f }, { "repeatwhen", 5.0f } }, P::transform },
        { e, "FX: Hold the Last Beat", { { "mode", 2.0f }, { "repeat", 1.0f }, { "repeatwhen", 5.0f } }, P::transform },
        { e, "FX: Vocal Siren Over Two Bars",
          { { "motion", 1.0f }, { "motion_target", to ("peikko.pitch") }, { "motion_depth", 50.0f }, { "motion_note", 15.0f }, { "motion_shape", 1.0f } }, P::transform },
        { e, "FX: Sinking Into the Bog",
          { { "mode", 2.0f }, { "pitch", -12.0f }, { "motion", 1.0f }, { "motion_target", to ("peikko.pitch") }, { "motion_depth", 50.0f }, { "motion_note", 16.0f }, { "motion_shape", 3.0f } },
          P::transform },
        { e, "Fix: Vocal in the Wrong Key, Up a Semitone", { { "pitch", 1.0f } }, P::fix },
        { e, "Fix: Vocal a Little Flat", { { "fine", 18.0f } }, P::fix },
        { e, "Fix: Loop From A 440 to A 432", { { "mode", 2.0f }, { "fine", -32.0f } }, P::fix },
    };
    return presets;
}

} // namespace afax
