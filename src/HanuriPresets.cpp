#include "Presets.h"

namespace afax
{

/** Hanuri: width without a chorus, second players, snares that fall down the stairs and echoes that climb. Note counts
    noteDivisionNames(): 3 is a sixteenth, 6 an eighth, 7 a dotted eighth. */
const std::vector<FactoryPreset>& getHanuriPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::hanuri;
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Vocal, Wide Without a Chorus", { { "detune", 9.0f }, { "delay", 17.0f }, { "offset", 9.0f }, { "level", 55.0f }, { "lowcut", 150.0f } }, P::fit },
        { e, "Start Here: Snare, Falls Down the Stairs", { { "detune", 4.0f }, { "pitch", -1.0f }, { "delay", 38.0f }, { "feedback", 72.0f }, { "age", 35.0f }, { "level", 65.0f }, { "lowcut", 120.0f } }, P::transform },
        { e, "Start Here: Guitar, Two Players", { { "detune", 13.0f }, { "delay", 24.0f }, { "offset", 12.0f }, { "age", 20.0f }, { "level", 80.0f } }, P::character },
        { e, "Start Here: Pad, Climbs to the Stars", { { "detune", 6.0f }, { "pitch", 12.0f }, { "delay", 420.0f }, { "feedback", 60.0f }, { "age", 20.0f }, { "level", 45.0f }, { "lowcut", 250.0f }, { "tone", 7000.0f } }, P::transform },
        { e, "Start Here: Vocal, Straight From 1975", { { "detune", 14.0f }, { "delay", 28.0f }, { "feedback", 18.0f }, { "age", 80.0f }, { "level", 65.0f } }, P::character },
        { e, "Start Here: Drums, Tumbling Room", { { "detune", 8.0f }, { "pitch", -2.0f }, { "delay", 55.0f }, { "feedback", 50.0f }, { "age", 45.0f }, { "level", 40.0f }, { "lowcut", 180.0f } }, P::transform },
        { e, "Start Here: Bass, Wide Above, Firm Below", { { "detune", 8.0f }, { "delay", 14.0f }, { "offset", 6.0f }, { "level", 55.0f }, { "lowcut", 350.0f } }, P::fit },
        { e, "Start Here: Synth, Stairs of Fifths", { { "detune", 5.0f }, { "pitch", 7.0f }, { "sync", 1.0f }, { "note", 7.0f }, { "feedback", 60.0f }, { "age", 15.0f }, { "level", 45.0f }, { "lowcut", 250.0f }, { "tone", 7000.0f } }, P::transform },
        { e, "Start Here: Keys, Slightly Apart", { { "detune", 11.0f }, { "delay", 21.0f }, { "offset", 9.0f }, { "age", 20.0f }, { "level", 65.0f }, { "lowcut", 130.0f } }, P::fit },

        { e, "Vocal: Micro Pitch, Nine Cents", { { "detune", 9.0f }, { "delay", 20.0f }, { "age", 0.0f }, { "level", 45.0f }, { "lowcut", 180.0f } }, P::fit },
        { e, "Vocal: Tight Double", { { "detune", 6.0f }, { "delay", 32.0f }, { "offset", 11.0f }, { "age", 15.0f }, { "level", 50.0f }, { "lowcut", 150.0f }, { "tone", 9000.0f } }, P::fit },
        { e, "Vocal: Loose Double, Two Takes", { { "detune", 15.0f }, { "delay", 45.0f }, { "offset", 18.0f }, { "age", 40.0f }, { "level", 60.0f }, { "lowcut", 140.0f } }, P::character },
        { e, "Vocal: Octave Below, in the Shadows", { { "detune", 5.0f }, { "pitch", -12.0f }, { "delay", 12.0f }, { "age", 10.0f }, { "level", 45.0f }, { "tone", 4500.0f } }, P::transform },
        { e, "Vocal: A Fifth Up, Behind You", { { "detune", 6.0f }, { "pitch", 7.0f }, { "delay", 25.0f }, { "offset", 14.0f }, { "age", 15.0f }, { "level", 35.0f }, { "lowcut", 300.0f }, { "tone", 7000.0f } }, P::transform },
        { e, "Vocal: Ethereal, Angels on the Ladder", { { "detune", 7.0f }, { "pitch", 12.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "feedback", 55.0f }, { "age", 15.0f }, { "level", 32.0f }, { "lowcut", 400.0f }, { "tone", 8000.0f } }, P::transform },
        { e, "Vocal: Detuned Slapback", { { "detune", 12.0f }, { "delay", 115.0f }, { "offset", 15.0f }, { "feedback", 12.0f }, { "age", 50.0f }, { "level", 40.0f }, { "lowcut", 200.0f }, { "tone", 6000.0f } }, P::character },
        { e, "Vocal: Backing Choir, Spread to the Walls", { { "detune", 18.0f }, { "delay", 26.0f }, { "offset", 21.0f }, { "age", 15.0f }, { "level", 90.0f }, { "lowcut", 220.0f } }, P::fit },
        { e, "Voice: Broken Intercom", { { "detune", 20.0f }, { "pitch", -1.0f }, { "delay", 14.0f }, { "feedback", 45.0f }, { "age", 100.0f }, { "level", 80.0f }, { "lowcut", 350.0f }, { "tone", 3500.0f } }, P::transform },

        { e, "Snare: Berlin, Falling on Every Hit", { { "detune", 0.0f }, { "pitch", -1.0f }, { "delay", 22.0f }, { "feedback", 80.0f }, { "age", 55.0f }, { "level", 62.0f }, { "lowcut", 100.0f } }, P::transform },
        { e, "Snare: Dives With the Hit", { { "detune", 5.0f }, { "pitch", -5.0f }, { "delay", 18.0f }, { "feedback", 45.0f }, { "follow", 100.0f }, { "age", 30.0f }, { "level", 65.0f }, { "lowcut", 120.0f } }, P::transform },
        { e, "Snare: Fat, a Little Lower", { { "detune", 6.0f }, { "pitch", -3.0f }, { "delay", 6.0f }, { "age", 20.0f }, { "level", 55.0f }, { "tone", 7000.0f } }, P::character },
        { e, "Snare: Rises Like a Question", { { "detune", 4.0f }, { "pitch", 2.0f }, { "delay", 45.0f }, { "feedback", 62.0f }, { "age", 30.0f }, { "level", 50.0f }, { "lowcut", 200.0f } }, P::transform },
        { e, "Drums: Toms Down a Well", { { "detune", 5.0f }, { "pitch", -2.0f }, { "delay", 70.0f }, { "feedback", 60.0f }, { "age", 30.0f }, { "level", 50.0f }, { "tone", 6000.0f } }, P::transform },
        { e, "Hats: Shimmer to the Sides", { { "detune", 16.0f }, { "delay", 11.0f }, { "offset", 7.0f }, { "age", 5.0f }, { "level", 50.0f }, { "lowcut", 600.0f } }, P::fit },
        { e, "Percussion: Bouncing Coins", { { "detune", 6.0f }, { "pitch", 3.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "feedback", 55.0f }, { "age", 20.0f }, { "level", 45.0f }, { "lowcut", 250.0f } }, P::transform },

        { e, "Guitar: Eighties Solo, Wide and Wet", { { "detune", 12.0f }, { "delay", 30.0f }, { "offset", 20.0f }, { "feedback", 15.0f }, { "age", 10.0f }, { "level", 75.0f }, { "lowcut", 120.0f } }, P::character },
        { e, "Guitar: Rhythm From Both Sides", { { "detune", 10.0f }, { "delay", 16.0f }, { "offset", 12.0f }, { "age", 10.0f }, { "level", 100.0f }, { "lowcut", 130.0f } }, P::fit },
        { e, "Guitar: Stairs of Fourths", { { "detune", 4.0f }, { "pitch", 5.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "feedback", 58.0f }, { "age", 15.0f }, { "level", 50.0f }, { "lowcut", 150.0f }, { "tone", 7000.0f } }, P::transform },
        { e, "Guitar: Twelve Strings", { { "detune", 7.0f }, { "pitch", 12.0f }, { "delay", 9.0f }, { "age", 5.0f }, { "level", 38.0f }, { "lowcut", 200.0f } }, P::character },
        { e, "Bass: Second Bass in Octaves", { { "detune", 6.0f }, { "pitch", 12.0f }, { "delay", 6.0f }, { "age", 15.0f }, { "level", 40.0f }, { "lowcut", 200.0f }, { "tone", 5000.0f } }, P::character },
        { e, "Keys: Electric Piano, Old and Warm", { { "detune", 10.0f }, { "delay", 22.0f }, { "offset", 8.0f }, { "age", 45.0f }, { "level", 60.0f }, { "lowcut", 120.0f }, { "tone", 7000.0f } }, P::character },
        { e, "Keys: Barroom Piano", { { "detune", 26.0f }, { "delay", 3.0f }, { "age", 25.0f }, { "level", 75.0f } }, P::character },
        { e, "Synth: Lead, Three of Them", { { "detune", 17.0f }, { "delay", 12.0f }, { "offset", 9.0f }, { "age", 10.0f }, { "level", 90.0f }, { "lowcut", 150.0f } }, P::fit },
        { e, "Synth: Pad, Slow Descent", { { "detune", 9.0f }, { "pitch", -5.0f }, { "delay", 650.0f }, { "feedback", 55.0f }, { "age", 35.0f }, { "level", 45.0f }, { "tone", 6000.0f } }, P::transform },
        { e, "Strings: A Bigger Section", { { "detune", 14.0f }, { "delay", 36.0f }, { "offset", 17.0f }, { "age", 15.0f }, { "level", 85.0f }, { "lowcut", 120.0f } }, P::fit },
        { e, "Brass & Winds: Second Horn", { { "detune", 8.0f }, { "delay", 28.0f }, { "offset", 10.0f }, { "age", 20.0f }, { "level", 70.0f }, { "tone", 8000.0f } }, P::fit },

        { e, "Send: Micro Pitch, Voices Only", { { "detune", 10.0f }, { "delay", 18.0f }, { "offset", 10.0f }, { "age", 5.0f }, { "width", 85.0f }, { "level", 90.0f }, { "lowcut", 200.0f }, { "killdry", 1.0f } }, P::fit },
        { e, "Send: Climbing Echo, Voices Only", { { "detune", 6.0f }, { "pitch", 7.0f }, { "sync", 1.0f }, { "note", 6.0f }, { "feedback", 60.0f }, { "age", 15.0f }, { "level", 90.0f }, { "lowcut", 300.0f }, { "tone", 7000.0f }, { "killdry", 1.0f } }, P::transform },
        { e, "FX: The Clock Is Broken", { { "detune", 30.0f }, { "pitch", 1.0f }, { "delay", 90.0f }, { "feedback", 70.0f }, { "age", 100.0f }, { "splice", 14.0f }, { "level", 62.0f } }, P::transform },
        { e, "FX: Falls Forever", { { "detune", 3.0f }, { "pitch", -1.0f }, { "delay", 120.0f }, { "feedback", 94.0f }, { "age", 25.0f }, { "level", 45.0f }, { "lowcut", 60.0f } }, P::transform },
        { e, "FX: Rocket, Up and Away", { { "detune", 5.0f }, { "pitch", 1.0f }, { "delay", 60.0f }, { "feedback", 92.0f }, { "age", 20.0f }, { "level", 42.0f }, { "lowcut", 200.0f } }, P::transform },
        { e, "FX: Metal Tube", { { "detune", 0.0f }, { "pitch", 0.0f }, { "fine", 35.0f }, { "delay", 7.0f }, { "feedback", 78.0f }, { "age", 40.0f }, { "level", 45.0f } }, P::transform },
        { e, "Rhythmic: Sixteenths That Climb", { { "detune", 5.0f }, { "pitch", 2.0f }, { "sync", 1.0f }, { "note", 3.0f }, { "feedback", 65.0f }, { "age", 15.0f }, { "level", 48.0f }, { "lowcut", 200.0f } }, P::transform },
        { e, "Reggae: Dub Echo, a Shade Flatter Each Time", { { "detune", 4.0f }, { "fine", -30.0f }, { "sync", 1.0f }, { "note", 7.0f }, { "feedback", 66.0f }, { "age", 55.0f }, { "level", 50.0f }, { "lowcut", 250.0f }, { "tone", 3500.0f } }, P::character },
        { e, "Ambient: Ethereal, Dance Hall Under the Lake", { { "detune", 12.0f }, { "pitch", 12.0f }, { "delay", 780.0f }, { "feedback", 72.0f }, { "age", 45.0f }, { "level", 48.0f }, { "lowcut", 300.0f }, { "tone", 4500.0f } }, P::transform },
        { e, "Ambient: Every Echo a Fifth Above", { { "detune", 12.0f }, { "pitch", 7.0f }, { "climb", 0.0f }, { "delay", 500.0f }, { "feedback", 65.0f }, { "age", 20.0f }, { "level", 40.0f }, { "lowcut", 220.0f }, { "tone", 6000.0f } }, P::transform },
        { e, "Lo-Fi: Worn-Out Harmonies", { { "detune", 22.0f }, { "delay", 19.0f }, { "feedback", 10.0f }, { "age", 90.0f }, { "level", 70.0f }, { "tone", 6500.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
