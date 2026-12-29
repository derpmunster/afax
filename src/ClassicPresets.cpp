#include "Presets.h"

namespace afax
{

/** PaineKompura's six models of studio classics (D118). Characters: 5 Tube Opto, 6 All Buttons, 7 Tube Bus,
    8 Diode Bridge, 9 Console Bus, 10 Talkback Smash. Gain brings each back to the loudness of what went in. */
const std::vector<FactoryPreset>& getClassicPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::presoori;
    static const std::vector<FactoryPreset> presets {
        { e, "Vocal: Tube Opto Leveler", { { "character", 5.0f }, { "threshold", -28.0f } }, P::fit },
        { e, "Vocal: Tube Opto, Held Close", { { "character", 5.0f }, { "threshold", -29.0f }, { "ratio", 20.0f }, { "saturation", 12.0f }, { "punch", -40.0f }, { "makeup", 0.6f } }, P::character },
        { e, "Vocal: All Buttons, In Your Face", { { "character", 6.0f }, { "threshold", -26.0f }, { "attack", 0.8f }, { "release", 160.0f }, { "schp", 100.0f }, { "mix", 60.0f }, { "makeup", -0.5f } }, P::character },
        { e, "Vocal: Diode Bridge, Radio Host", { { "character", 8.0f }, { "threshold", -30.0f }, { "ratio", 4.0f }, { "autorelease", 1.0f }, { "schp", 80.0f }, { "makeup", 0.7f } }, P::fit },
        { e, "Bass: Tube Opto, Round and Even", { { "character", 5.0f }, { "threshold", -28.0f }, { "makeup", -1.1f } }, P::fit },
        { e, "Bass: All Buttons, Growl", { { "character", 6.0f }, { "threshold", -26.0f }, { "attack", 0.1f }, { "release", 50.0f }, { "mix", 65.0f }, { "makeup", 0.1f } }, P::character },
        { e, "Guitar: Diode Bridge, Thick and Steady", { { "character", 8.0f }, { "threshold", -28.0f }, { "ratio", 3.0f }, { "release", 400.0f }, { "makeup", 1.8f } }, P::character },
        { e, "Keys: Tube Bus, Smooth Piano", { { "character", 7.0f }, { "threshold", -34.0f }, { "tubetime", 1.0f }, { "makeup", 1.0f } }, P::fit },
        { e, "Strings: Tube Bus, One Long Breath", { { "character", 7.0f }, { "threshold", -34.0f }, { "tubetime", 4.0f }, { "makeup", 2.7f } }, P::fit },
        { e, "Drums: All Buttons, Room Explodes", { { "character", 6.0f }, { "threshold", -36.0f }, { "attack", 0.4f }, { "release", 50.0f }, { "makeup", 0.3f } }, P::transform },
        { e, "Drums: All Buttons Underneath", { { "character", 6.0f }, { "threshold", -34.0f }, { "attack", 0.8f }, { "release", 90.0f }, { "mix", 35.0f }, { "makeup", 2.3f } }, P::character },
        { e, "Drums: Diode Bridge, Thick Kit", { { "character", 8.0f }, { "threshold", -26.0f }, { "ratio", 4.0f }, { "release", 100.0f }, { "makeup", -1.2f } }, P::character },
        { e, "Drums: Console Bus Snap", { { "character", 9.0f }, { "threshold", -20.0f }, { "ratio", 4.0f }, { "attack", 10.0f }, { "release", 100.0f }, { "makeup", -1.3f } }, P::character },
        { e, "Drums: Talkback Mic Left Open", { { "character", 10.0f }, { "threshold", -33.0f }, { "makeup", -1.1f } }, P::transform },
        { e, "Rock: Talkback Smash Underneath", { { "character", 10.0f }, { "threshold", -38.0f }, { "mix", 30.0f }, { "makeup", 2.7f } }, P::character },
        { e, "House: Console Bus Pump", { { "character", 9.0f }, { "threshold", -28.0f }, { "ratio", 10.0f }, { "attack", 1.0f }, { "release", 300.0f }, { "makeup", 4.6f } }, P::character },
        { e, "Mix Bus: Console Bus Glue", { { "character", 9.0f }, { "threshold", -20.0f }, { "ratio", 4.0f }, { "attack", 30.0f }, { "autorelease", 1.0f } }, P::fit },
        { e, "Mix Bus: Tube Bus and Iron", { { "character", 7.0f }, { "threshold", -26.0f }, { "tubetime", 5.0f }, { "makeup", -0.7f } }, P::fit },
        { e, "Mix Bus: Tube Bus, Middle and Sides", { { "character", 7.0f }, { "threshold", -30.0f }, { "tubetime", 2.0f }, { "midside", 1.0f }, { "makeup", -1.1f } }, P::character },
    };
    return presets;
}

} // namespace afax
