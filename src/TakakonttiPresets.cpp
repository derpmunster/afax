#include "Presets.h"

namespace afax
{

/** Takakontti (v1.0.0): six starting points and ten genres. Eetu asked for 16 at most, so a new one takes
    the place of an old one. Level brings each back to the loudness of what went in. */
const std::vector<FactoryPreset>& getTakakonttiPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::takakontti;
    static const std::vector<FactoryPreset> presets {
        { e, "Start Here: Bass, Deeper and Even", { { "boost", 4.0f }, { "presence", 20.0f }, { "frequency", 75.0f }, { "even", 45.0f }, { "level", -1.4f } }, P::fit },
        { e, "Start Here: Bass, Heard on a Phone", { { "boost", 1.0f }, { "presence", 80.0f }, { "frequency", 85.0f }, { "even", 30.0f }, { "level", -1.2f } }, P::transform },
        { e, "Start Here: Kick, More Weight", { { "boost", 6.0f }, { "presence", 15.0f }, { "frequency", 55.0f }, { "level", -3.9f } }, P::character },
        { e, "Start Here: Drums, Bigger From Below", { { "boost", 5.0f }, { "presence", 30.0f }, { "frequency", 65.0f }, { "level", -0.6f } }, P::character },
        { e, "Start Here: Mix, Warm Low End", { { "boost", 2.5f }, { "presence", 12.0f }, { "frequency", 70.0f }, { "even", 25.0f }, { "monobass", 1.0f } }, P::fit },
        { e, "Start Here: Bass, Boot Full of Subs", { { "boost", 12.0f }, { "presence", 45.0f }, { "frequency", 50.0f }, { "even", 35.0f }, { "monobass", 1.0f }, { "level", -6.3f } }, P::transform },

        { e, "Pop: Bass Under the Vocal", { { "boost", 3.5f }, { "presence", 35.0f }, { "frequency", 80.0f }, { "even", 60.0f }, { "level", -1.2f } }, P::fit },
        { e, "Hip-Hop: Long 808", { { "boost", 6.0f }, { "presence", 60.0f }, { "frequency", 45.0f }, { "even", 50.0f }, { "monobass", 1.0f }, { "level", -1.2f } }, P::character },
        { e, "R&B: Round and Deep Bass", { { "boost", 6.5f }, { "presence", 8.0f }, { "frequency", 60.0f }, { "even", 40.0f }, { "level", -2.7f } }, P::character },
        { e, "House: Bass That Rolls", { { "boost", 5.0f }, { "presence", 28.0f }, { "frequency", 60.0f }, { "even", 70.0f }, { "monobass", 1.0f }, { "level", -1.6f } }, P::fit },
        { e, "Techno: Kick From the Next Room", { { "boost", 9.0f }, { "presence", 40.0f }, { "frequency", 48.0f }, { "monobass", 1.0f }, { "level", -6.6f } }, P::character },
        { e, "Drum and Bass: Sub With an Edge", { { "boost", 5.0f }, { "presence", 70.0f }, { "frequency", 55.0f }, { "even", 45.0f }, { "monobass", 1.0f }, { "level", -1.5f } }, P::character },
        { e, "Dubstep: Bass That Shakes the Lid", { { "boost", 10.0f }, { "presence", 65.0f }, { "frequency", 45.0f }, { "even", 25.0f }, { "monobass", 1.0f }, { "level", -4.6f } }, P::transform },
        { e, "Rock: Bass Guitar With Body", { { "boost", 4.0f }, { "presence", 45.0f }, { "frequency", 95.0f }, { "even", 55.0f }, { "level", -2.1f } }, P::fit },
        { e, "Metal: Kick Under the Guitars", { { "boost", 5.0f }, { "presence", 50.0f }, { "frequency", 70.0f }, { "level", -3.7f } }, P::fit },
        { e, "Reggae: Bass Carries the Song", { { "boost", 8.0f }, { "presence", 5.0f }, { "frequency", 58.0f }, { "even", 65.0f }, { "level", -4.2f } }, P::character },
    };
    return presets;
}

} // namespace afax
