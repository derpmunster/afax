#include "Presets.h"

namespace afax
{

/** Kaikuu's two machines with a motor (D130). Modes: 3 Three-Head Tape, 4 Drum Echo. Heads: 0 All, 1 to 4 alone,
    5 is 1+2, 6 1+3, 8 2+3, 9 2+4, 10 3+4, 12 1+2+4, 13 1+3+4. Notes: 6 1/8, 7 1/8D, 9 1/4, 10 1/4D, 12 1/2, 13 1/2D. */
const std::vector<FactoryPreset>& getEchoMachinePresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::diilei;
    static const std::vector<FactoryPreset> presets {
        // Three-Head Tape
        { e, "Reggae: Three Heads, Heavy Motor", { { "mode", 3.0f }, { "note", 10.0f }, { "feedback", 78.0f }, { "level", 46.0f }, { "tone", 3200.0f }, { "lowcut", 260.0f }, { "drive", 55.0f }, { "mod", 18.0f }, { "motor", 1500.0f } }, P::character },
        { e, "Reggae: Snare Into Space", { { "mode", 3.0f }, { "note", 7.0f }, { "heads", 8.0f }, { "feedback", 85.0f }, { "level", 45.0f }, { "tone", 2600.0f }, { "lowcut", 400.0f }, { "drive", 65.0f }, { "duck", 25.0f }, { "motor", 900.0f } }, P::character },
        { e, "Techno: Dub Chord, Three Heads", { { "mode", 3.0f }, { "note", 10.0f }, { "feedback", 82.0f }, { "level", 45.0f }, { "tone", 3000.0f }, { "lowcut", 220.0f }, { "drive", 40.0f }, { "mod", 25.0f }, { "smear", 20.0f }, { "motor", 2000.0f } }, P::character },
        { e, "Vocal: Three Heads Behind the Line", { { "mode", 3.0f }, { "note", 9.0f }, { "heads", 6.0f }, { "feedback", 30.0f }, { "level", 32.0f }, { "tone", 4500.0f }, { "lowcut", 250.0f }, { "drive", 25.0f }, { "duck", 50.0f } }, P::fit },
        { e, "Vocal: Two Quick Heads, Old Record", { { "mode", 3.0f }, { "sync", 0.0f }, { "time", 260.0f }, { "heads", 5.0f }, { "feedback", 15.0f }, { "level", 38.0f }, { "tone", 5000.0f }, { "lowcut", 180.0f }, { "drive", 35.0f }, { "mod", 12.0f } }, P::character },
        { e, "Guitar: Surf Tape, All Heads", { { "mode", 3.0f }, { "sync", 0.0f }, { "time", 330.0f }, { "feedback", 35.0f }, { "level", 42.0f }, { "tone", 6000.0f }, { "lowcut", 150.0f }, { "drive", 30.0f }, { "mod", 20.0f } }, P::character },
        { e, "Ambient: Slow Tape, Long Shadows", { { "mode", 3.0f }, { "note", 13.0f }, { "feedback", 86.0f }, { "level", 48.0f }, { "tone", 6500.0f }, { "lowcut", 220.0f }, { "drive", 12.0f }, { "mod", 30.0f }, { "smear", 65.0f }, { "motor", 3000.0f }, { "spread", 6.0f } }, P::transform },
        { e, "FX: Tape Sings by Itself", { { "mode", 3.0f }, { "note", 7.0f }, { "feedback", 104.0f }, { "level", 32.0f }, { "tone", 3500.0f }, { "lowcut", 300.0f }, { "drive", 70.0f }, { "mod", 35.0f }, { "motor", 1200.0f } }, P::transform },
        { e, "Send: Three Heads, Echo Only", { { "mode", 3.0f }, { "note", 10.0f }, { "feedback", 60.0f }, { "level", 100.0f }, { "tone", 4000.0f }, { "lowcut", 250.0f }, { "drive", 35.0f }, { "mod", 10.0f }, { "motor", 800.0f }, { "killdry", 1.0f } }, P::fit },
        // Drum Echo
        { e, "Psychedelic: Drum Echo, Slow Guitar", { { "mode", 4.0f }, { "sync", 0.0f }, { "time", 440.0f }, { "heads", 10.0f }, { "feedback", 55.0f }, { "level", 48.0f }, { "tone", 6500.0f }, { "lowcut", 130.0f }, { "drive", 40.0f }, { "mod", 10.0f } }, P::character },
        { e, "Guitar: Drum Echo, Galloping Riff", { { "mode", 4.0f }, { "note", 9.0f }, { "heads", 10.0f }, { "feedback", 25.0f }, { "level", 36.0f }, { "tone", 7000.0f }, { "lowcut", 150.0f }, { "drive", 25.0f } }, P::character },
        { e, "Vocal: Drum Echo, Warm Halo", { { "mode", 4.0f }, { "sync", 0.0f }, { "time", 300.0f }, { "heads", 0.0f }, { "feedback", 35.0f }, { "level", 30.0f }, { "tone", 5000.0f }, { "lowcut", 220.0f }, { "drive", 30.0f }, { "duck", 35.0f }, { "spread", 4.0f } }, P::fit },
        { e, "Keys: Drum Echo, Tubes and Steel", { { "mode", 4.0f }, { "note", 7.0f }, { "heads", 9.0f }, { "feedback", 45.0f }, { "level", 40.0f }, { "tone", 5000.0f }, { "lowcut", 160.0f }, { "drive", 50.0f }, { "mod", 15.0f } }, P::character },
        { e, "Synth: Motorik, Four Heads", { { "mode", 4.0f }, { "note", 9.0f }, { "feedback", 50.0f }, { "level", 48.0f }, { "tone", 7000.0f }, { "lowcut", 200.0f }, { "drive", 20.0f }, { "pingpong", 1.0f } }, P::character },
        { e, "Drums: Drum Echo, Busy Hands", { { "mode", 4.0f }, { "note", 9.0f }, { "heads", 13.0f }, { "feedback", 22.0f }, { "level", 30.0f }, { "tone", 5500.0f }, { "lowcut", 300.0f }, { "drive", 35.0f }, { "duck", 20.0f } }, P::character },
    };
    return presets;
}

} // namespace afax
