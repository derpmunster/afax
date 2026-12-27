#include "Movement.h"
#include "Presets.h"

namespace afax
{

/** Viritys (v1.3.0). None of them sets a key: that belongs to the song, so it stays as it is when another preset is
    loaded (keptByFactoryPresets). In Harmony, 1 and 2 are an octave below and above, 3 and 4 a third below and above,
    5 a fifth above, 6 a third and a fifth, 7 both octaves. */
const std::vector<FactoryPreset>& getViritysPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::viritys;
    auto to = [] (const char* control) { return (float) Movement::targetFor (control); };
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Vocal, Nobody Will Notice", { { "speed", 70.0f }, { "correct", 85.0f }, { "humanize", 55.0f }, { "tolerance", 8.0f }, { "trills", 20.0f } }, P::fix },
        { e, "Start Here: Vocal, In Tune", { { "speed", 35.0f }, { "humanize", 40.0f }, { "trills", 25.0f } }, P::fix },
        { e, "Start Here: Vocal, Radio Tight", { { "speed", 12.0f }, { "humanize", 20.0f }, { "trills", 25.0f } }, P::fit },
        { e, "Start Here: Vocal, Tuned Hard", { { "speed", 0.0f }, { "trills", 35.0f } }, P::character },
        { e, "Start Here: Vocal, Mumble Rap", { { "speed", 0.0f }, { "trills", 45.0f }, { "mumble", 55.0f }, { "formant", -1.0f } }, P::transform },
        { e, "Start Here: Vocal, Mumble Rap With an Octave Below", { { "speed", 0.0f }, { "trills", 45.0f }, { "mumble", 70.0f }, { "formant", -1.5f }, { "harmony", 1.0f }, { "harmonylevel", -9.0f } }, P::transform },
        { e, "Start Here: Vocal, Third Above in Key", { { "speed", 20.0f }, { "humanize", 25.0f }, { "harmony", 4.0f }, { "harmonylevel", -9.0f } }, P::fit },
        { e, "Start Here: Vocal, Choir of Three", { { "speed", 15.0f }, { "humanize", 20.0f }, { "harmony", 6.0f }, { "harmonylevel", -5.0f } }, P::transform },
        { e, "Start Here: Vocal, Robot on the Line", { { "speed", 0.0f }, { "trills", 0.0f }, { "formant", 2.0f }, { "harmony", 7.0f }, { "harmonylevel", -10.0f } }, P::transform },
        { e, "Start Here: Vocal, Bigger Singer in Tune", { { "speed", 30.0f }, { "humanize", 30.0f }, { "formant", -2.0f } }, P::character },

        { e, "Fix: Only the Really Wrong Notes", { { "speed", 45.0f }, { "tolerance", 25.0f }, { "humanize", 40.0f }, { "trills", 15.0f } }, P::fix },
        { e, "Fix: Long Notes That Sink", { { "speed", 160.0f }, { "tolerance", 5.0f }, { "trills", 10.0f } }, P::fix },
        { e, "Fix: Shaky Notes, Held Still", { { "speed", 8.0f }, { "correct", 80.0f }, { "trills", 0.0f } }, P::fix },
        { e, "Fix: Half of the Way", { { "speed", 30.0f }, { "correct", 50.0f }, { "trills", 20.0f } }, P::fix },

        { e, "Vocal: Lead, Smooth and Certain", { { "speed", 25.0f }, { "correct", 95.0f }, { "humanize", 50.0f }, { "trills", 20.0f } }, P::fit },
        { e, "Vocal: Backing, Locked Together", { { "speed", 6.0f }, { "trills", 10.0f }, { "formant", 0.7f } }, P::fit },
        { e, "Vocal: Backing Singers From One Take", { { "speed", 10.0f }, { "harmony", 6.0f }, { "harmonylevel", -2.0f }, { "formant", 0.5f } }, P::transform },
        { e, "Vocal: Low Third Underneath", { { "speed", 18.0f }, { "humanize", 25.0f }, { "harmony", 3.0f }, { "harmonylevel", -8.0f } }, P::character },
        { e, "Vocal: Ad-Libs That Flutter", { { "speed", 0.0f }, { "trills", 100.0f }, { "formant", 1.5f } }, P::transform },
        { e, "Vocal: Hard Tune, Slow Vibrato", { { "speed", 0.0f }, { "trills", 20.0f }, { "vibrato", 45.0f }, { "vibratorate", 4.6f } }, P::character },
        { e, "Voice: The News, Sung", { { "speed", 0.0f }, { "trills", 15.0f }, { "vibrato", 25.0f }, { "vibratorate", 5.8f } }, P::transform },
        { e, "Voice: Speaking in Chords", { { "speed", 0.0f }, { "trills", 10.0f }, { "harmony", 6.0f }, { "harmonylevel", -1.0f } }, P::transform },

        { e, "Pop: Sparkling Hook", { { "speed", 5.0f }, { "trills", 30.0f }, { "formant", 1.0f }, { "harmony", 2.0f }, { "harmonylevel", -15.0f } }, P::character },
        { e, "Pop: Verse, Close and Clean", { { "speed", 40.0f }, { "correct", 90.0f }, { "humanize", 60.0f } }, P::fit },
        { e, "Hip-Hop: Melodic Rap, Just Tuned", { { "speed", 3.0f }, { "trills", 40.0f }, { "mumble", 20.0f } }, P::character },
        { e, "Hip-Hop: Mumble, Half Asleep", { { "speed", 0.0f }, { "trills", 30.0f }, { "mumble", 100.0f }, { "formant", -2.0f } }, P::transform },
        { e, "Hip-Hop: Mumble, High and Restless", { { "speed", 0.0f }, { "trills", 85.0f }, { "mumble", 45.0f }, { "formant", 1.5f } }, P::transform },
        { e, "Hip-Hop: Trap Lead, Wide Awake", { { "speed", 0.0f }, { "trills", 50.0f }, { "mumble", 15.0f }, { "formant", -0.5f }, { "vibrato", 18.0f }, { "vibratorate", 5.0f } }, P::character },
        { e, "Hip-Hop: Dark Twin in the Basement", { { "speed", 0.0f }, { "mumble", 60.0f }, { "formant", -4.0f }, { "harmony", 1.0f }, { "harmonylevel", -4.0f } }, P::transform },
        { e, "Hip-Hop: Cloud Rap Haze", { { "speed", 8.0f }, { "trills", 40.0f }, { "mumble", 80.0f }, { "harmony", 5.0f }, { "harmonylevel", -13.0f } }, P::transform },
        { e, "R&B: Runs Stay Fast, Notes Land", { { "speed", 14.0f }, { "humanize", 70.0f }, { "trills", 70.0f } }, P::fit },
        { e, "R&B: Talk Box Without the Tube", { { "speed", 0.0f }, { "trills", 25.0f }, { "formant", -1.0f }, { "vibrato", 30.0f }, { "vibratorate", 5.2f }, { "harmony", 4.0f }, { "harmonylevel", -7.0f } }, P::transform },
        { e, "Soul: Leave the Slides Alone", { { "speed", 110.0f }, { "humanize", 80.0f }, { "tolerance", 12.0f }, { "trills", 30.0f } }, P::fit },
        { e, "Rock: Keeps Its Edge", { { "speed", 85.0f }, { "correct", 75.0f }, { "tolerance", 15.0f }, { "humanize", 40.0f } }, P::fit },
        { e, "Country: Tight Two-Part", { { "speed", 22.0f }, { "humanize", 35.0f }, { "harmony", 4.0f }, { "harmonylevel", -5.0f } }, P::character },
        { e, "Folk: Barely There", { { "speed", 150.0f }, { "correct", 70.0f }, { "humanize", 60.0f }, { "tolerance", 10.0f } }, P::fit },
        { e, "Reggae: Dancehall Shine", { { "speed", 0.0f }, { "trills", 55.0f }, { "formant", 0.5f }, { "harmony", 5.0f }, { "harmonylevel", -14.0f } }, P::character },
        { e, "Electronic: Android Diva", { { "speed", 0.0f }, { "trills", 0.0f }, { "formant", 3.0f }, { "vibrato", 12.0f }, { "vibratorate", 7.0f } }, P::transform },
        { e, "House: Filter-Ready Robot Choir", { { "speed", 0.0f }, { "trills", 0.0f }, { "harmony", 6.0f }, { "harmonylevel", 0.0f }, { "formant", -1.0f } }, P::transform },
        { e, "Trance: Voice Above the Clouds", { { "speed", 10.0f }, { "vibrato", 20.0f }, { "harmony", 2.0f }, { "harmonylevel", -6.0f } }, P::character },
        { e, "Dubstep: Broken Android", { { "speed", 0.0f }, { "trills", 100.0f }, { "transpose", -5.0f }, { "formant", -3.0f }, { "harmony", 1.0f }, { "harmonylevel", -5.0f } }, P::transform },
        { e, "Ambient: Frozen Congregation", { { "speed", 60.0f }, { "mumble", 85.0f }, { "harmony", 7.0f }, { "harmonylevel", -3.0f } }, P::transform },
        { e, "Cinematic: Giant Sings Along", { { "speed", 15.0f }, { "formant", -6.0f }, { "harmony", 1.0f }, { "harmonylevel", -2.0f } }, P::transform },
        { e, "FX: Throat That Opens and Closes",
          { { "speed", 0.0f }, { "trills", 20.0f }, { "motion", 1.0f }, { "motion_target", to ("viritys.formant") }, { "motion_depth", 40.0f }, { "motion_note", 9.0f }, { "motion_shape", 0.0f } }, P::transform },

        { e, "Bass: Slides Find Their Fret", { { "speed", 18.0f }, { "voice", 3.0f }, { "trills", 10.0f } }, P::fix },
        { e, "Guitar: Lead Bends, Landing True", { { "speed", 55.0f }, { "tolerance", 8.0f }, { "trills", 15.0f }, { "voice", 3.0f } }, P::fix },
        { e, "Synth: Lead in Thirds", { { "speed", 0.0f }, { "voice", 3.0f }, { "harmony", 4.0f }, { "harmonylevel", -4.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
