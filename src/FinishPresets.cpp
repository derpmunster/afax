#include "Presets.h"

namespace afax
{

/** New in v0.8.0: presets for Nakkimuki's Sub Note, Kuri-Kalle's Clip and Stereo Link, and Shhh! on whole mixes and hard voices. */
const std::vector<FactoryPreset>& getFinishPresets()
{
    using E = EffectId;
    using P = PresetPurpose;
    static const std::vector<FactoryPreset> presets {
        // Nakkimuki. Sub Octave: 0 Auto, 1 Same, 2 One Down.
        { E::nakkimuki, "Kick: Thin Sample, Real Chest",
          { { "source", 5.0f }, { "fat", 30.0f }, { "grease", 5.0f }, { "lard", 40.0f }, { "subnote", 100.0f } }, P::fix },
        { E::nakkimuki, "Kick: Long Low Tail",
          { { "source", 5.0f }, { "fat", 25.0f }, { "grease", 5.0f }, { "lard", 20.0f }, { "squash", 160.0f }, { "sub", 130.0f }, { "subnote", 85.0f } }, P::transform },
        { E::nakkimuki, "Snare: Weight Under the Crack",
          { { "source", 6.0f }, { "fat", 35.0f }, { "grease", 15.0f }, { "lard", 55.0f }, { "subnote", 70.0f }, { "level", 1.0f } }, P::character },
        { E::nakkimuki, "Bass: Put the Bottom Back",
          { { "source", 1.0f }, { "fat", 25.0f }, { "grease", 10.0f }, { "subnote", 55.0f } }, P::fix },
        { E::nakkimuki, "Bass: Line With a Basement",
          { { "source", 1.0f }, { "fat", 30.0f }, { "grease", 20.0f }, { "subnote", 70.0f }, { "suboct", 2.0f } }, P::transform },
        { E::nakkimuki, "Guitar: Riff and Its Bass Player",
          { { "source", 3.0f }, { "fat", 40.0f }, { "grease", 30.0f }, { "subnote", 75.0f }, { "suboct", 2.0f } }, P::transform },
        { E::nakkimuki, "Vocal: Something Under the Bed",
          { { "source", 2.0f }, { "fat", 35.0f }, { "grease", 30.0f }, { "subnote", 100.0f }, { "suboct", 2.0f } }, P::transform },
        { E::nakkimuki, "Drums: Loop With a Floor",
          { { "source", 0.0f }, { "fat", 30.0f }, { "grease", 15.0f }, { "lard", 35.0f }, { "subnote", 80.0f } }, P::character },

        // Kuri-Kalle. Styles: 0 Transparent, 1 Punchy, 2 Loud, 3 Safe.
        { E::limitteri, "Master: Loud Without the Pumping",
          { { "gain", 8.0f }, { "clip", 4.0f }, { "ceiling", -1.0f }, { "style", 0.0f }, { "release", 80.0f }, { "target", 4.0f } }, P::fit },
        { E::limitteri, "Electronic: Drop at Full Height",
          { { "gain", 10.0f }, { "clip", 5.0f }, { "ceiling", -0.5f }, { "style", 1.0f }, { "release", 50.0f }, { "target", 5.0f } }, P::fit },
        { E::limitteri, "Rock: Loud, and the Snare Still Cracks",
          { { "gain", 7.0f }, { "clip", 3.0f }, { "ceiling", -1.0f }, { "style", 1.0f }, { "release", 90.0f }, { "target", 4.0f } }, P::fit },
        { E::limitteri, "Hip-Hop: 808 Holds Still Under the Clap",
          { { "gain", 8.0f }, { "clip", 6.0f }, { "ceiling", -1.0f }, { "style", 0.0f }, { "release", 200.0f }, { "lookahead", 5.0f }, { "target", 4.0f } }, P::fit },
        { E::limitteri, "Drums: Spikes Off, Body Stays",
          { { "gain", 6.0f }, { "clip", 6.0f }, { "ceiling", -1.0f }, { "style", 0.0f }, { "release", 60.0f }, { "lookahead", 1.0f } }, P::fix },
        { E::limitteri, "Bass: Slaps Trimmed to Size",
          { { "gain", 5.0f }, { "clip", 5.0f }, { "ceiling", -2.0f }, { "style", 0.0f }, { "release", 120.0f } }, P::fix },
        { E::limitteri, "Mix Bus: Left Doesn't Bother Right",
          { { "gain", 6.0f }, { "clip", 3.0f }, { "ceiling", -1.0f }, { "style", 0.0f }, { "release", 70.0f }, { "link", 25.0f }, { "target", 1.0f } }, P::fit },
        { E::limitteri, "Percussion: Two Sides, Two Limiters",
          { { "gain", 6.0f }, { "clip", 3.0f }, { "ceiling", -1.0f }, { "style", 1.0f }, { "release", 40.0f }, { "link", 0.0f } }, P::fit },

        // Shhh!. Detection: 0 Relative, 1 Absolute, 2 Full Mix. Part: 0 All, 1 Mid, 2 Side.
        { E::diiassari, "Mix Bus: Sharp Singer, Finished Song",
          { { "detection", 2.0f }, { "threshold", -14.0f }, { "range", 8.0f } }, P::fix },
        { E::diiassari, "Mix Bus: Only the Middle Hushed",
          { { "detection", 2.0f }, { "part", 1.0f }, { "threshold", -18.0f }, { "range", 10.0f } }, P::fix },
        { E::diiassari, "Mix Bus: Calmer Sides",
          { { "part", 2.0f }, { "tracking", 0.0f }, { "freq", 9000.0f }, { "threshold", -11.0f }, { "range", 5.0f }, { "release", 80.0f } }, P::fix },
        { E::diiassari, "Vocal: Chopped Samples, Clean Starts",
          { { "freq", 7000.0f }, { "threshold", -18.0f }, { "range", 10.0f }, { "attack", 0.2f }, { "release", 40.0f }, { "lookahead", 2.5f } }, P::fix },
        { E::diiassari, "Vocal: Shouting Without the Edge",
          { { "freq", 6500.0f }, { "threshold", -14.0f }, { "range", 6.0f }, { "harsh", 80.0f }, { "harshfreq", 3200.0f } }, P::fix },
        { E::diiassari, "Voice: Phone Microphone, Made Kinder",
          { { "freq", 6000.0f }, { "threshold", -18.0f }, { "range", 8.0f }, { "harsh", 90.0f }, { "harshfreq", 2600.0f } }, P::fix },
        { E::diiassari, "Guitar: Bright Acoustic, Softer Pick",
          { { "freq", 5500.0f }, { "tracking", 0.0f }, { "threshold", -14.0f }, { "range", 3.0f }, { "harsh", 55.0f }, { "harshfreq", 3500.0f }, { "lookahead", 1.0f } }, P::fix },
        { E::diiassari, "Brass & Winds: Trumpet Two Steps Back",
          { { "freq", 6000.0f }, { "tracking", 0.0f }, { "threshold", -20.0f }, { "range", 4.0f }, { "harsh", 75.0f }, { "harshfreq", 2800.0f } }, P::fix },
    };
    return presets;
}

} // namespace afax
