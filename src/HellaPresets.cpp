#include "Presets.h"

namespace afax
{

/** Hella: starting points, then one source after the other. The choices are rings: Low At 0 to 6 is 20, 30, 35, 60, 100,
    110, 220 Hz; Mid At 0 to 9 is 200, 360, 500, 700 Hz, 1, 1.6, 2.4, 3.2, 4.8, 7.2 kHz; High At 0 to 6 is 3, 4, 5, 8, 10,
    12, 16 kHz; High Cut At 0 to 2 is 5, 10, 20 kHz; High-Pass 1 to 4 is 50, 80, 160, 300 Hz. Level brings back the
    loudness of what went in. */
const std::vector<FactoryPreset>& getHellaPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::hella;
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Kick, Heavy but Not Muddy", { { "low", 9.0f }, { "lowat", 3.0f }, { "lowcut", 7.0f }, { "high", 4.0f }, { "highat", 1.0f }, { "drive", 20.0f }, { "level", -2.3f } }, P::character },
        { e, "Start Here: Vocal, Finished in Three Knobs", { { "model", 1.0f }, { "low", -2.0f }, { "lowat", 5.0f }, { "mid", 3.0f }, { "midat", 7.0f }, { "high", 4.0f }, { "highat", 5.0f }, { "drive", 15.0f }, { "highpass", 2.0f }, { "level", -1.2f } }, P::fit },
        { e, "Start Here: Vocal, Tube and Silk", { { "low", 3.0f }, { "lowat", 4.0f }, { "lowcut", 4.0f }, { "high", 6.0f }, { "highat", 5.0f }, { "width", 85.0f }, { "drive", 25.0f }, { "level", -0.7f } }, P::character },
        { e, "Start Here: Mix, Bottom and Shine", { { "low", 4.0f }, { "lowat", 1.0f }, { "lowcut", 3.0f }, { "high", 3.0f }, { "highat", 6.0f }, { "width", 95.0f }, { "drive", 10.0f }, { "level", -0.2f } }, P::fit },
        { e, "Start Here: Bass, Deep and Clear", { { "low", 7.0f }, { "lowat", 3.0f }, { "lowcut", 6.0f }, { "mid", 3.0f }, { "midat", 4.0f }, { "width", 70.0f }, { "drive", 25.0f }, { "level", -1.8f } }, P::fit },
        { e, "Start Here: Snare, Crack and Body", { { "model", 1.0f }, { "low", 5.0f }, { "lowat", 6.0f }, { "mid", 5.0f }, { "midat", 8.0f }, { "high", 3.0f }, { "highat", 5.0f }, { "drive", 30.0f }, { "level", -5.4f } }, P::character },
        { e, "Start Here: Guitar, Out of the Way", { { "model", 1.0f }, { "low", -5.0f }, { "lowat", 5.0f }, { "mid", 3.0f }, { "midat", 5.0f }, { "high", 2.0f }, { "highat", 5.0f }, { "drive", 15.0f }, { "highpass", 2.0f }, { "level", -1.4f } }, P::fix },
        { e, "Start Here: Drums, Console on Full", { { "model", 1.0f }, { "low", 8.0f }, { "lowat", 3.0f }, { "mid", -5.0f }, { "midat", 1.0f }, { "high", 7.0f }, { "highat", 5.0f }, { "drive", 80.0f }, { "level", -3.8f } }, P::transform },
        { e, "Start Here: Anything, Out of an Old Radio", { { "low", -8.0f }, { "lowat", 6.0f }, { "mid", 5.0f }, { "midat", 5.0f }, { "highcut", 16.0f }, { "highcutat", 0.0f }, { "drive", 85.0f }, { "highpass", 3.0f }, { "level", 6.6f } }, P::transform },
        { e, "Start Here: Keys, Warm Tubes", { { "low", 4.0f }, { "lowat", 4.0f }, { "mid", -2.0f }, { "midat", 2.0f }, { "high", 2.0f }, { "highat", 3.0f }, { "width", 90.0f }, { "drive", 55.0f }, { "level", -4.0f } }, P::character },
        { e, "Kick: The Old Low Trick at 30", { { "low", 10.0f }, { "lowat", 1.0f }, { "lowcut", 9.0f }, { "drive", 15.0f }, { "level", 1.4f } }, P::character },
        { e, "Kick: The Old Low Trick at 60", { { "low", 10.0f }, { "lowat", 3.0f }, { "lowcut", 9.0f }, { "drive", 15.0f }, { "level", -0.7f } }, P::character },
        { e, "Kick: The Old Low Trick at 100", { { "low", 9.0f }, { "lowat", 4.0f }, { "lowcut", 8.0f }, { "drive", 15.0f }, { "level", -1.6f } }, P::character },
        { e, "Kick: Rock, Beater and Chest", { { "model", 1.0f }, { "low", 6.0f }, { "lowat", 3.0f }, { "mid", -6.0f }, { "midat", 1.0f }, { "high", 5.0f }, { "highat", 3.0f }, { "drive", 35.0f }, { "highpass", 1.0f }, { "level", -3.7f } }, P::character },
        { e, "Kick: Boxy Sample, Opened Up", { { "model", 1.0f }, { "low", 3.0f }, { "lowat", 3.0f }, { "mid", -8.0f }, { "midat", 1.0f }, { "high", 3.0f }, { "highat", 4.0f }, { "width", 40.0f }, { "level", -2.4f } }, P::fix },
        { e, "Snare: Fat Tubes", { { "low", 6.0f }, { "lowat", 6.0f }, { "lowcut", 3.0f }, { "high", 3.0f }, { "highat", 2.0f }, { "width", 70.0f }, { "drive", 55.0f }, { "level", -3.4f } }, P::character },
        { e, "Snare: Wires and Air", { { "model", 1.0f }, { "low", -4.0f }, { "lowat", 5.0f }, { "mid", 3.0f }, { "midat", 9.0f }, { "high", 5.0f }, { "highat", 5.0f }, { "highpass", 2.0f }, { "level", -3.4f } }, P::fit },
        { e, "Hats: Soft Metal", { { "low", -8.0f }, { "lowat", 6.0f }, { "high", -3.0f }, { "highat", 4.0f }, { "highcut", 3.0f }, { "highcutat", 2.0f }, { "drive", 30.0f }, { "highpass", 4.0f }, { "level", 4.7f } }, P::fit },
        { e, "Hats: Crisp on a Console", { { "model", 1.0f }, { "mid", -2.0f }, { "midat", 4.0f }, { "high", 4.0f }, { "highat", 6.0f }, { "drive", 15.0f }, { "highpass", 4.0f }, { "level", -3.4f } }, P::fit },
        { e, "Drums: Overheads, Smooth and Open", { { "low", -2.0f }, { "lowat", 4.0f }, { "mid", -3.0f }, { "midat", 2.0f }, { "high", 4.0f }, { "highat", 6.0f }, { "width", 90.0f }, { "drive", 15.0f }, { "highpass", 1.0f }, { "level", -2.2f } }, P::fit },
        { e, "Drums: Loop, Heavier and Brighter", { { "low", 6.0f }, { "lowat", 3.0f }, { "lowcut", 5.0f }, { "high", 5.0f }, { "highat", 4.0f }, { "width", 70.0f }, { "drive", 35.0f }, { "level", -3.4f } }, P::character },
        { e, "Percussion: Skin and Stick", { { "model", 1.0f }, { "low", 3.0f }, { "lowat", 6.0f }, { "mid", 4.0f }, { "midat", 7.0f }, { "high", 2.0f }, { "highat", 5.0f }, { "drive", 20.0f }, { "highpass", 2.0f }, { "level", -3.2f } }, P::fit },
        { e, "Bass: Finger, Round at the Bottom", { { "low", 6.0f }, { "lowat", 4.0f }, { "lowcut", 5.0f }, { "high", -3.0f }, { "highat", 2.0f }, { "drive", 35.0f }, { "level", -2.6f } }, P::character },
        { e, "Bass: Pick, Console Growl", { { "model", 1.0f }, { "low", 4.0f }, { "lowat", 5.0f }, { "mid", 5.0f }, { "midat", 3.0f }, { "high", 2.0f }, { "highat", 2.0f }, { "drive", 65.0f }, { "level", -3.0f } }, P::character },
        { e, "Bass: Synth, Sub in Order", { { "low", 5.0f }, { "lowat", 1.0f }, { "lowcut", 4.0f }, { "mid", -2.0f }, { "midat", 1.0f }, { "highcut", 4.0f }, { "highcutat", 1.0f }, { "drive", 20.0f } }, P::fix },
        { e, "Hip-Hop: 808, More Tone for Small Speakers", { { "model", 1.0f }, { "low", 2.0f }, { "lowat", 3.0f }, { "mid", 4.0f }, { "midat", 3.0f }, { "drive", 75.0f }, { "level", -1.1f } }, P::fit },
        { e, "Vocal: Pop, Forward on a Console", { { "model", 1.0f }, { "low", -3.0f }, { "lowat", 5.0f }, { "mid", 4.0f }, { "midat", 8.0f }, { "high", 4.0f }, { "highat", 5.0f }, { "drive", 25.0f }, { "highpass", 2.0f }, { "level", -1.8f } }, P::fit },
        { e, "Vocal: Rap, Weight and Words", { { "model", 1.0f }, { "low", 3.0f }, { "lowat", 5.0f }, { "mid", 4.0f }, { "midat", 7.0f }, { "width", 35.0f }, { "drive", 35.0f }, { "highpass", 2.0f }, { "level", -2.5f } }, P::fit },
        { e, "Vocal: Ballad, Close and Round", { { "low", 3.0f }, { "lowat", 4.0f }, { "lowcut", 2.0f }, { "mid", -1.0f }, { "midat", 3.0f }, { "high", 3.0f }, { "highat", 5.0f }, { "width", 100.0f }, { "drive", 30.0f }, { "level", -1.4f } }, P::character },
        { e, "Vocal: Nasal Take, Made Kinder", { { "model", 1.0f }, { "mid", -5.0f }, { "midat", 4.0f }, { "width", 35.0f }, { "high", 2.0f }, { "highat", 5.0f }, { "highpass", 2.0f }, { "level", 0.4f } }, P::fix },
        { e, "Vocal: Boomy Take, Cleaned", { { "model", 1.0f }, { "low", -5.0f }, { "lowat", 6.0f }, { "mid", 1.0f }, { "midat", 7.0f }, { "high", 2.0f }, { "highat", 5.0f }, { "highpass", 2.0f }, { "level", 0.8f } }, P::fix },
        { e, "Vocal: Backing, Behind the Lead", { { "model", 1.0f }, { "low", -6.0f }, { "lowat", 6.0f }, { "mid", -2.0f }, { "midat", 7.0f }, { "high", 3.0f }, { "highat", 5.0f }, { "drive", 10.0f }, { "highpass", 3.0f }, { "level", 2.0f } }, P::fit },
        { e, "Vocal: Ethereal, Only Light", { { "low", -4.0f }, { "lowat", 6.0f }, { "high", 4.5f }, { "highat", 6.0f }, { "width", 100.0f }, { "drive", 20.0f }, { "highpass", 2.0f }, { "level", 2.5f } }, P::character },
        { e, "Voice: Podcast, Radio Weight", { { "low", 4.0f }, { "lowat", 4.0f }, { "lowcut", 3.0f }, { "mid", 2.0f }, { "midat", 7.0f }, { "width", 80.0f }, { "drive", 25.0f }, { "level", -1.8f } }, P::fit },
        { e, "Guitar: Acoustic, Wood and Strings", { { "model", 1.0f }, { "low", -3.0f }, { "lowat", 5.0f }, { "mid", -2.0f }, { "midat", 1.0f }, { "high", 4.0f }, { "highat", 5.0f }, { "drive", 10.0f }, { "highpass", 2.0f }, { "level", 0.4f } }, P::fit },
        { e, "Guitar: Electric, Biting Middle", { { "model", 1.0f }, { "mid", 6.0f }, { "midat", 5.0f }, { "high", -2.0f }, { "highat", 4.0f }, { "drive", 50.0f }, { "highpass", 2.0f }, { "level", -4.0f } }, P::character },
        { e, "Guitar: Clean, Glass Tubes", { { "low", 2.0f }, { "lowat", 4.0f }, { "lowcut", 3.0f }, { "high", 5.0f }, { "highat", 2.0f }, { "highcut", 3.0f }, { "highcutat", 2.0f }, { "width", 80.0f }, { "drive", 30.0f }, { "level", -1.6f } }, P::character },
        { e, "Keys: Electric Piano, Soft Bark", { { "low", 3.0f }, { "lowat", 4.0f }, { "mid", 4.0f }, { "midat", 4.0f }, { "high", -2.0f }, { "highat", 4.0f }, { "drive", 60.0f }, { "level", -6.5f } }, P::character },
        { e, "Keys: Piano, Clear in a Full Mix", { { "model", 1.0f }, { "low", -4.0f }, { "lowat", 6.0f }, { "mid", 3.0f }, { "midat", 7.0f }, { "high", 3.0f }, { "highat", 5.0f }, { "highpass", 2.0f }, { "level", 1.2f } }, P::fit },
        { e, "Synth: Lead, Tamed Top", { { "mid", 2.0f }, { "midat", 4.0f }, { "high", -5.0f }, { "highat", 3.0f }, { "highcut", 4.0f }, { "highcutat", 1.0f }, { "drive", 40.0f }, { "level", -2.6f } }, P::fix },
        { e, "Synth: Pad, Wide Warm Bed", { { "low", 4.0f }, { "lowat", 4.0f }, { "lowcut", 3.0f }, { "mid", -3.0f }, { "midat", 3.0f }, { "high", 4.0f }, { "highat", 5.0f }, { "width", 100.0f }, { "drive", 35.0f } }, P::character },
        { e, "Strings: Old Film Score", { { "low", 3.0f }, { "lowat", 4.0f }, { "mid", 2.0f }, { "midat", 3.0f }, { "high", -2.0f }, { "highat", 3.0f }, { "highcut", 5.0f }, { "highcutat", 1.0f }, { "drive", 45.0f }, { "level", -5.3f } }, P::character },
        { e, "Brass & Winds: Bright but Not Sharp", { { "low", 2.0f }, { "lowat", 6.0f }, { "mid", -3.0f }, { "midat", 6.0f }, { "high", 4.0f }, { "highat", 4.0f }, { "width", 90.0f }, { "drive", 25.0f }, { "level", -2.2f } }, P::fit },
        { e, "Mix Bus: The Old Low Trick, Gently", { { "low", 5.0f }, { "lowat", 3.0f }, { "lowcut", 4.0f }, { "drive", 10.0f }, { "level", -0.4f } }, P::fit },
        { e, "Mix Bus: Console Finish", { { "model", 1.0f }, { "low", 2.0f }, { "lowat", 3.0f }, { "mid", -1.0f }, { "midat", 2.0f }, { "high", 2.0f }, { "highat", 5.0f }, { "drive", 25.0f }, { "level", -1.9f } }, P::fit },
        { e, "Master: Tubes and a Little Sky", { { "low", 2.0f }, { "lowat", 1.0f }, { "lowcut", 1.5f }, { "high", 2.0f }, { "highat", 6.0f }, { "width", 100.0f }, { "drive", 12.0f }, { "level", -0.6f } }, P::fit },
        { e, "Drums: Muddy Loop, Aired Out", { { "model", 1.0f }, { "low", -2.0f }, { "lowat", 6.0f }, { "mid", -6.0f }, { "midat", 1.0f }, { "high", 4.0f }, { "highat", 4.0f }, { "width", 65.0f }, { "highpass", 1.0f }, { "level", -0.7f } }, P::fix },
        { e, "Lo-Fi: Kitchen Radio", { { "low", -6.0f }, { "lowat", 6.0f }, { "mid", 5.0f }, { "midat", 4.0f }, { "highcut", 12.0f }, { "highcutat", 0.0f }, { "drive", 65.0f }, { "highpass", 3.0f }, { "level", 1.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
