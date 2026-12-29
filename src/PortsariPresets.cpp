#include "Presets.h"

namespace afax
{

/** Portsari. In Mode, 1 is Duck and 2 is Expand. In Listen For, 1 is Kick, 2 Snare, 3 Toms, 4 Hi-Hat, 5 Vocal and
    6 Guitar. The thresholds are for a track at the level that Set Level gives; Find Threshold puts them right for
    any other. Staccato and Hard Gated Bass listen to the pluck of a note (Low Limit), because its body never pauses. */
const std::vector<FactoryPreset>& getPortsariPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::portsari;
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Drums, Less Room", { { "mode", 2.0f }, { "threshold", -14.0f }, { "range", 12.0f }, { "ratio", 2.0f }, { "hold", 20.0f }, { "release", 160.0f }, { "tail", 40.0f } }, P::fit },
        { e, "Start Here: Drums, Tight and Dry", { { "threshold", -13.0f }, { "range", 30.0f }, { "hold", 35.0f }, { "release", 70.0f }, { "tail", 30.0f } }, P::character },
        { e, "Start Here: Kick, Only the Kick", { { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 60.0f }, { "hold", 90.0f }, { "release", 140.0f }, { "tail", 50.0f } }, P::fix },
        { e, "Start Here: Snare, Keep the Hi-Hat Out", { { "listenfor", 2.0f }, { "threshold", -22.0f }, { "range", 40.0f }, { "hold", 80.0f }, { "release", 160.0f }, { "tail", 60.0f } }, P::fix },
        { e, "Start Here: Drums, 80s Stadium Stop", { { "listenfor", 2.0f }, { "threshold", -20.0f }, { "range", 60.0f }, { "hold", 230.0f }, { "release", 35.0f }, { "attack", 0.1f } }, P::transform },
        { e, "Start Here: Vocal, Quiet Between the Lines", { { "mode", 2.0f }, { "listenfor", 5.0f }, { "threshold", -30.0f }, { "range", 14.0f }, { "ratio", 2.0f }, { "hold", 200.0f }, { "release", 400.0f }, { "attack", 3.0f }, { "lookahead", 8.0f } }, P::fix },
        { e, "Start Here: Vocal, Shut the Room Out", { { "listenfor", 5.0f }, { "threshold", -28.0f }, { "range", 30.0f }, { "hold", 250.0f }, { "release", 350.0f }, { "attack", 3.0f }, { "lookahead", 8.0f }, { "tail", 40.0f }, { "hysteresis", 8.0f } }, P::fit },
        { e, "Start Here: Guitar, Silent When You Stop", { { "listenfor", 6.0f }, { "threshold", -34.0f }, { "range", 80.0f }, { "hold", 60.0f }, { "release", 180.0f }, { "hysteresis", 8.0f } }, P::fix },
        { e, "Start Here: Drums, Muffled Behind the Door", { { "threshold", -10.0f }, { "range", 24.0f }, { "hold", 25.0f }, { "release", 700.0f }, { "tail", 100.0f } }, P::transform },
        { e, "Start Here: Bass, Notes That Stop on Time", { { "threshold", -17.0f }, { "range", 50.0f }, { "hold", 40.0f }, { "release", 60.0f }, { "attack", 3.0f }, { "lookahead", 5.0f }, { "tail", 20.0f } }, P::character },

        { e, "Fix: Amp Hum and Hiss", { { "mode", 2.0f }, { "listenfor", 6.0f }, { "threshold", -38.0f }, { "range", 30.0f }, { "ratio", 3.0f }, { "hold", 120.0f }, { "release", 500.0f }, { "attack", 2.0f }, { "lookahead", 5.0f } }, P::fix },
        { e, "Fix: Noisy Old Synth", { { "threshold", -38.0f }, { "range", 24.0f }, { "hold", 300.0f }, { "release", 900.0f }, { "attack", 2.0f }, { "lookahead", 5.0f }, { "tail", 60.0f }, { "hysteresis", 8.0f } }, P::fix },
        { e, "Fix: Headphone Bleed on a Vocal", { { "listenfor", 5.0f }, { "low", 180.0f }, { "high", 3500.0f }, { "threshold", -26.0f }, { "range", 22.0f }, { "hold", 180.0f }, { "release", 280.0f }, { "attack", 2.0f }, { "lookahead", 10.0f }, { "tail", 80.0f } }, P::fix },
        { e, "Fix: Fan Noise Under Speech", { { "mode", 2.0f }, { "listenfor", 5.0f }, { "low", 200.0f }, { "threshold", -32.0f }, { "range", 10.0f }, { "ratio", 1.6f }, { "hold", 300.0f }, { "release", 800.0f }, { "attack", 5.0f }, { "lookahead", 10.0f } }, P::fix },

        { e, "Drums: Room Mic, Gated by the Snare", { { "listenfor", 2.0f }, { "threshold", -18.0f }, { "range", 50.0f }, { "hold", 160.0f }, { "release", 90.0f }, { "tail", 20.0f } }, P::character },
        { e, "Drums: Loop, Only the Big Hits", { { "threshold", -7.0f }, { "range", 45.0f }, { "hold", 50.0f }, { "release", 110.0f }, { "tail", 40.0f } }, P::transform },
        { e, "Drums: Loop, Chopped Short", { { "threshold", -11.0f }, { "range", 80.0f }, { "hold", 45.0f }, { "release", 12.0f }, { "hysteresis", 6.0f } }, P::transform },
        { e, "Drums: Toms, Ring Under Control", { { "listenfor", 3.0f }, { "threshold", -20.0f }, { "range", 36.0f }, { "hold", 160.0f }, { "release", 450.0f }, { "tail", 80.0f } }, P::fix },
        { e, "Kick: Short and Punchy", { { "listenfor", 1.0f }, { "threshold", -19.0f }, { "range", 45.0f }, { "hold", 60.0f }, { "release", 80.0f } }, P::character },
        { e, "Kick: Long Boom, Clean End", { { "listenfor", 1.0f }, { "threshold", -26.0f }, { "range", 60.0f }, { "hold", 180.0f }, { "release", 350.0f }, { "tail", 90.0f } }, P::fit },
        { e, "Snare: Ghost Notes Stay", { { "mode", 2.0f }, { "listenfor", 2.0f }, { "threshold", -24.0f }, { "range", 14.0f }, { "ratio", 1.8f }, { "hold", 60.0f }, { "release", 180.0f }, { "tail", 50.0f } }, P::fit },
        { e, "Snare: Crack, No Ring", { { "listenfor", 2.0f }, { "threshold", -18.0f }, { "range", 40.0f }, { "hold", 40.0f }, { "release", 60.0f }, { "tail", 10.0f } }, P::character },
        { e, "Hats: Tight Sixteenths", { { "listenfor", 4.0f }, { "threshold", -20.0f }, { "range", 30.0f }, { "hold", 18.0f }, { "release", 45.0f } }, P::character },
        { e, "Hats: Kick and Snare Out of the Mic", { { "listenfor", 4.0f }, { "threshold", -30.0f }, { "range", 20.0f }, { "hold", 50.0f }, { "release", 120.0f } }, P::fix },
        { e, "Percussion: Dry Hits, No Room", { { "threshold", -13.0f }, { "range", 28.0f }, { "hold", 30.0f }, { "release", 90.0f }, { "tail", 60.0f } }, P::fit },

        { e, "Vocal: Rap, Tight Pauses", { { "listenfor", 5.0f }, { "threshold", -23.0f }, { "range", 45.0f }, { "hold", 110.0f }, { "release", 120.0f }, { "attack", 1.5f }, { "lookahead", 8.0f }, { "hysteresis", 6.0f } }, P::character },
        { e, "Vocal: Softer Breaths", { { "mode", 2.0f }, { "listenfor", 5.0f }, { "high", 2500.0f }, { "threshold", -24.0f }, { "range", 9.0f }, { "ratio", 2.0f }, { "hold", 60.0f }, { "release", 160.0f }, { "attack", 5.0f }, { "lookahead", 10.0f } }, P::fit },
        { e, "Vocal: Backing Stack, Clean Ends", { { "listenfor", 5.0f }, { "threshold", -26.0f }, { "range", 60.0f }, { "hold", 150.0f }, { "release", 600.0f }, { "attack", 4.0f }, { "lookahead", 8.0f }, { "tail", 70.0f } }, P::fit },
        { e, "Voice: Podcast, Quiet Room", { { "mode", 2.0f }, { "listenfor", 5.0f }, { "threshold", -32.0f }, { "range", 12.0f }, { "ratio", 1.7f }, { "hold", 350.0f }, { "release", 700.0f }, { "attack", 4.0f }, { "lookahead", 10.0f } }, P::fit },
        { e, "Guitar: Metal Stops on a Dime", { { "listenfor", 6.0f }, { "threshold", -24.0f }, { "range", 80.0f }, { "hold", 25.0f }, { "release", 30.0f }, { "attack", 0.3f }, { "hysteresis", 8.0f } }, P::character },
        { e, "Guitar: Clean, Pickup Noise Down", { { "mode", 2.0f }, { "listenfor", 6.0f }, { "threshold", -34.0f }, { "range", 16.0f }, { "ratio", 2.0f }, { "hold", 200.0f }, { "release", 900.0f }, { "attack", 2.0f }, { "tail", 60.0f } }, P::fit },
        { e, "Bass: Staccato", { { "low", 500.0f }, { "threshold", -30.0f }, { "range", 80.0f }, { "hold", 70.0f }, { "release", 35.0f }, { "attack", 2.0f }, { "lookahead", 4.0f } }, P::transform },
        { e, "Keys: Short Stabs", { { "threshold", -9.0f }, { "range", 60.0f }, { "hold", 90.0f }, { "release", 60.0f }, { "attack", 1.0f } }, P::transform },
        { e, "Synth: Pluck Out of a Pad", { { "threshold", -8.0f }, { "range", 40.0f }, { "hold", 60.0f }, { "release", 400.0f }, { "attack", 1.0f }, { "tail", 100.0f } }, P::transform },

        { e, "Sidechain: Pad Chopped by the Hi-Hat (needs key input)", { { "scsource", 1.0f }, { "listenfor", 4.0f }, { "threshold", -20.0f }, { "range", 80.0f }, { "hold", 30.0f }, { "release", 90.0f }, { "attack", 1.0f }, { "hysteresis", 2.0f } }, P::transform },
        { e, "Sidechain: Sub Tone Under the Kick (needs key input)", { { "scsource", 1.0f }, { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 80.0f }, { "hold", 100.0f }, { "release", 200.0f }, { "attack", 2.0f } }, P::character },
        { e, "Sidechain: Bass Locked to the Kick (needs key input)", { { "scsource", 1.0f }, { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 18.0f }, { "hold", 120.0f }, { "release", 180.0f }, { "attack", 2.0f } }, P::fit },
        { e, "Sidechain: Reverb That Stops, 80s Snare (needs key input)", { { "scsource", 1.0f }, { "listenfor", 2.0f }, { "threshold", -20.0f }, { "range", 80.0f }, { "hold", 280.0f }, { "release", 40.0f } }, P::transform },
        { e, "Sidechain: Bass Steps Aside for the Kick (needs key input)", { { "mode", 1.0f }, { "scsource", 1.0f }, { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 9.0f }, { "hold", 50.0f }, { "release", 160.0f }, { "attack", 2.0f } }, P::fit },
        { e, "Sidechain: Music Under a Voice (needs key input)", { { "mode", 1.0f }, { "scsource", 1.0f }, { "listenfor", 5.0f }, { "threshold", -32.0f }, { "range", 10.0f }, { "hold", 500.0f }, { "release", 900.0f }, { "attack", 40.0f } }, P::fit },
        { e, "Sidechain: Dance Pump (needs key input)", { { "mode", 1.0f }, { "scsource", 1.0f }, { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 24.0f }, { "hold", 20.0f }, { "release", 280.0f }, { "attack", 1.0f } }, P::character },
        { e, "FX: Drums Turned Inside Out", { { "mode", 1.0f }, { "threshold", -13.0f }, { "range", 30.0f }, { "hold", 30.0f }, { "release", 90.0f }, { "attack", 0.3f } }, P::transform },
        { e, "House: Hats Without the Kick", { { "mode", 1.0f }, { "listenfor", 1.0f }, { "threshold", -20.0f }, { "range", 40.0f }, { "hold", 60.0f }, { "release", 60.0f }, { "attack", 0.5f }, { "lookahead", 4.0f } }, P::transform },
        { e, "Dubstep: Hard Gated Bass", { { "low", 500.0f }, { "threshold", -28.0f }, { "range", 80.0f }, { "hold", 120.0f }, { "release", 8.0f }, { "attack", 1.0f }, { "lookahead", 3.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
