#include "Presets.h"

namespace afax
{

/** Tuiske: starting points, voices, and the rooms, strings and cymbals that the trick works on as well. Level
    brings back the loudness of what went in where Crush or Body change it. */
const std::vector<FactoryPreset>& getTuiskePresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::tuiske;
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Vocal, Expensive Air", { { "air", 65.0f }, { "presence", 25.0f } }, P::fit },
        { e, "Start Here: Vocal, Close Enough to Hear Breathing", { { "air", 60.0f }, { "presence", 50.0f }, { "body", 45.0f }, { "guard", 80.0f }, { "level", -0.9f } }, P::character },
        { e, "Start Here: Vocal, Just a Little Shine", { { "air", 32.0f }, { "presence", 8.0f }, { "guard", 70.0f } }, P::fit },
        { e, "Start Here: Vocal, Lost in the Blizzard", { { "air", 100.0f }, { "presence", 70.0f }, { "crush", 55.0f }, { "guard", 85.0f } }, P::transform },
        { e, "Start Here: Room Mic, Crushed Flat", { { "air", 20.0f }, { "presence", 25.0f }, { "crush", 85.0f }, { "guard", 0.0f }, { "recovery", 60.0f }, { "level", 0.3f } }, P::transform },
        { e, "Start Here: Guitar, Strings You Can Touch", { { "air", 60.0f }, { "presence", 40.0f }, { "guard", 0.0f }, { "level", -0.5f } }, P::character },
        { e, "Start Here: Vocal, Soft Words Come Forward", { { "air", 30.0f }, { "presence", 35.0f }, { "body", 75.0f }, { "guard", 80.0f }, { "recovery", 120.0f }, { "level", -1.6f } }, P::fit },
        { e, "Start Here: Drums, Cymbals That Hang in the Air", { { "air", 65.0f }, { "presence", 35.0f }, { "guard", 0.0f }, { "recovery", 45.0f }, { "level", -1.1f } }, P::character },
        { e, "Start Here: Mix, Open the Window", { { "air", 38.0f }, { "presence", 8.0f }, { "guard", 40.0f }, { "airfreq", 10000.0f }, { "recovery", 140.0f } }, P::fit },

        { e, "Vocal: The Two Upper Bands", { { "air", 66.0f }, { "presence", 83.0f }, { "guard", 0.0f }, { "reach", -36.0f }, { "follow", 0.0f }, { "floor", -100.0f } }, P::character },
        { e, "Vocal: Pop Lead, Above the Synths", { { "air", 75.0f }, { "presence", 35.0f }, { "guard", 75.0f }, { "reach", -29.0f } }, P::fit },
        { e, "Vocal: Ballad, Every Breath", { { "air", 70.0f }, { "presence", 35.0f }, { "body", 30.0f }, { "guard", 75.0f }, { "reach", -36.0f }, { "recovery", 140.0f }, { "level", -0.4f } }, P::character },
        { e, "Vocal: Rap, Clear Word Endings", { { "air", 40.0f }, { "presence", 55.0f }, { "body", 20.0f }, { "guard", 80.0f }, { "recovery", 45.0f }, { "level", -0.3f } }, P::fit },
        { e, "Vocal: Dark Microphone, Opened Up", { { "air", 90.0f }, { "presence", 45.0f }, { "guard", 70.0f }, { "reach", -26.0f }, { "airfreq", 7500.0f }, { "level", -0.5f } }, P::fix },
        { e, "Vocal: Bright Microphone, Air Only", { { "air", 55.0f }, { "presence", 0.0f }, { "guard", 95.0f }, { "airfreq", 12000.0f } }, P::fit },
        { e, "Vocal: Doubles, Only the Breath", { { "air", 95.0f }, { "presence", 45.0f }, { "guard", 100.0f }, { "reach", -40.0f } }, P::fit },
        { e, "Vocal: Backing Choir in Fresh Snow", { { "air", 80.0f }, { "presence", 30.0f }, { "guard", 90.0f }, { "recovery", 180.0f } }, P::character },
        { e, "Vocal: Whisper at the Front", { { "air", 45.0f }, { "presence", 50.0f }, { "body", 70.0f }, { "crush", 45.0f }, { "guard", 85.0f }, { "level", -0.7f } }, P::character },
        { e, "Vocal: Ethereal, Into the Reverb", { { "air", 100.0f }, { "presence", 55.0f }, { "guard", 100.0f }, { "airfreq", 8000.0f }, { "recovery", 220.0f } }, P::character },
        { e, "Vocal: Ad-Libs, Pressed and Bright", { { "air", 50.0f }, { "presence", 50.0f }, { "crush", 70.0f }, { "guard", 80.0f } }, P::character },
        { e, "Voice: Podcast, Closer to the Microphone", { { "air", 25.0f }, { "presence", 30.0f }, { "body", 55.0f }, { "guard", 80.0f }, { "floor", -58.0f }, { "level", -1.1f } }, P::fit },
        { e, "Voice: Quiet Talker, Every Word", { { "air", 20.0f }, { "presence", 45.0f }, { "body", 80.0f }, { "crush", 35.0f }, { "guard", 85.0f }, { "floor", -56.0f }, { "level", -1.2f } }, P::fix },

        { e, "Guitar: Acoustic, Fingers on the Strings", { { "air", 70.0f }, { "presence", 45.0f }, { "body", 20.0f }, { "guard", 0.0f }, { "reach", -34.0f }, { "level", -0.7f } }, P::character },
        { e, "Guitar: Strumming, Silk on Top", { { "air", 45.0f }, { "presence", 10.0f }, { "guard", 0.0f }, { "airfreq", 10000.0f } }, P::fit },
        { e, "Keys: Piano, Felt and Hammers", { { "air", 60.0f }, { "presence", 60.0f }, { "body", 35.0f }, { "guard", 0.0f }, { "recovery", 160.0f }, { "level", -0.6f } }, P::character },
        { e, "Strings: Bow and Rosin", { { "air", 70.0f }, { "presence", 40.0f }, { "guard", 0.0f }, { "recovery", 200.0f } }, P::character },
        { e, "Synth: Pad With Frost on It", { { "air", 90.0f }, { "presence", 45.0f }, { "guard", 0.0f }, { "airfreq", 7000.0f }, { "recovery", 250.0f } }, P::character },
        { e, "Drums: Overheads, Longer Cymbals", { { "air", 50.0f }, { "presence", 25.0f }, { "guard", 0.0f }, { "recovery", 60.0f }, { "level", -2.7f } }, P::fit },
        { e, "Drums: Room Beside the Kit", { { "body", 60.0f }, { "presence", 50.0f }, { "air", 30.0f }, { "lows", 30.0f }, { "crush", 60.0f }, { "guard", 0.0f }, { "recovery", 90.0f }, { "level", 0.3f } }, P::character },
        { e, "Snare: Ghost Notes and Wires", { { "air", 45.0f }, { "presence", 65.0f }, { "body", 45.0f }, { "guard", 0.0f }, { "recovery", 40.0f }, { "level", -1.8f } }, P::character },
        { e, "Hats: Air Between the Strokes", { { "air", 60.0f }, { "presence", 20.0f }, { "guard", 0.0f }, { "recovery", 35.0f }, { "level", -2.4f } }, P::fit },
        { e, "Mix Bus: Winter Morning", { { "air", 50.0f }, { "presence", 18.0f }, { "body", 10.0f }, { "guard", 30.0f }, { "recovery", 180.0f } }, P::fit },
        { e, "Fix: Dull Old Recording", { { "air", 100.0f }, { "presence", 45.0f }, { "guard", 40.0f }, { "reach", -29.0f }, { "airfreq", 6500.0f }, { "floor", -60.0f }, { "level", -1.1f } }, P::fix },
        { e, "Ambient: Snowfall Over Everything", { { "air", 100.0f }, { "presence", 60.0f }, { "body", 40.0f }, { "crush", 70.0f }, { "guard", 0.0f }, { "recovery", 350.0f }, { "level", 0.8f } }, P::transform },
        { e, "Lo-Fi: Bedroom Take, Pressed Close", { { "air", 25.0f }, { "presence", 55.0f }, { "body", 60.0f }, { "crush", 75.0f }, { "guard", 60.0f }, { "airfreq", 7000.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
