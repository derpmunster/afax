#include "Presets.h"

namespace afax
{

/** Kaivo's Hall 1978 (D130): Space 5. Long tails keep their highs, and Grain stays low where the sound should be open. */
const std::vector<FactoryPreset>& getHallPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::riiverbi;
    static const std::vector<FactoryPreset> presets {
        { e, "Ambient: Hall 1978, Never Quite Ends", { { "mode", 5.0f }, { "size", 100.0f }, { "decay", 12.0f }, { "long", 1.0f }, { "predelay", 50.0f }, { "damping", 16000.0f }, { "level", 20.0f }, { "lowcut", 250.0f }, { "grain", 20.0f }, { "moddepth", 50.0f }, { "bloom", 50.0f }, { "width", 140.0f } }, P::transform },
        { e, "Ambient: Hall 1978, Fifths Far Above", { { "mode", 5.0f }, { "size", 95.0f }, { "decay", 14.0f }, { "predelay", 30.0f }, { "damping", 13000.0f }, { "level", 28.0f }, { "lowcut", 250.0f }, { "grain", 25.0f }, { "moddepth", 45.0f }, { "shimmer", 40.0f }, { "shimmerpitch", 1.0f }, { "bloom", 40.0f }, { "width", 135.0f } }, P::transform },
        { e, "Synth: Hall 1978, Pad Turns Into a Choir", { { "mode", 5.0f }, { "size", 90.0f }, { "decay", 11.0f }, { "predelay", 30.0f }, { "damping", 14000.0f }, { "level", 32.0f }, { "lowcut", 200.0f }, { "grain", 35.0f }, { "moddepth", 80.0f }, { "width", 140.0f } }, P::transform },
        { e, "Synth: Hall 1978, Brass Over the City", { { "mode", 5.0f }, { "size", 80.0f }, { "decay", 8.0f }, { "predelay", 45.0f }, { "damping", 9000.0f }, { "level", 32.0f }, { "lowcut", 150.0f }, { "grain", 50.0f }, { "moddepth", 40.0f }, { "bassmult", 1.3f }, { "bassbelow", 400.0f }, { "width", 125.0f } }, P::character },
        { e, "Vocal: Hall 1978, Halo", { { "mode", 5.0f }, { "size", 80.0f }, { "decay", 7.0f }, { "predelay", 70.0f }, { "damping", 14000.0f }, { "level", 40.0f }, { "lowcut", 300.0f }, { "grain", 30.0f }, { "moddepth", 45.0f }, { "duck", 40.0f }, { "width", 130.0f } }, P::transform },
        { e, "Vocal: Hall 1978, Ballad", { { "mode", 5.0f }, { "size", 60.0f }, { "decay", 3.0f }, { "predelay", 45.0f }, { "damping", 9000.0f }, { "level", 24.0f }, { "lowcut", 220.0f }, { "grain", 40.0f }, { "moddepth", 30.0f } }, P::fit },
        { e, "Keys: Hall 1978, Piano Hangs in the Air", { { "mode", 5.0f }, { "size", 90.0f }, { "decay", 10.0f }, { "predelay", 35.0f }, { "damping", 15000.0f }, { "level", 32.0f }, { "lowcut", 250.0f }, { "grain", 20.0f }, { "moddepth", 35.0f }, { "bloom", 25.0f }, { "width", 125.0f } }, P::transform },
        { e, "Keys: Hall 1978, Soft Electric Piano", { { "mode", 5.0f }, { "size", 60.0f }, { "decay", 3.5f }, { "predelay", 25.0f }, { "damping", 7000.0f }, { "level", 28.0f }, { "lowcut", 200.0f }, { "grain", 60.0f }, { "moddepth", 60.0f } }, P::character },
        { e, "Guitar: Hall 1978, Echoes Over the Lake", { { "mode", 5.0f }, { "size", 90.0f }, { "decay", 9.0f }, { "damping", 12000.0f }, { "level", 28.0f }, { "lowcut", 240.0f }, { "grain", 35.0f }, { "moddepth", 40.0f }, { "echoin", 60.0f }, { "echonote", 4.0f }, { "echorepeats", 50.0f }, { "width", 125.0f } }, P::transform },
        { e, "Guitar: Hall 1978, Swells From Nowhere", { { "mode", 5.0f }, { "size", 95.0f }, { "decay", 10.0f }, { "damping", 11000.0f }, { "level", 36.0f }, { "lowcut", 220.0f }, { "grain", 30.0f }, { "moddepth", 50.0f }, { "bloom", 80.0f }, { "width", 130.0f } }, P::transform },
        { e, "Strings: Hall 1978, Slow Movement", { { "mode", 5.0f }, { "size", 75.0f }, { "decay", 4.5f }, { "predelay", 30.0f }, { "damping", 10000.0f }, { "level", 28.0f }, { "lowcut", 120.0f }, { "grain", 35.0f }, { "moddepth", 30.0f }, { "bassmult", 1.25f } }, P::fit },
        { e, "Drums: Hall 1978, Snare in the Dark", { { "mode", 5.0f }, { "size", 45.0f }, { "decay", 1.8f }, { "predelay", 10.0f }, { "damping", 6000.0f }, { "level", 28.0f }, { "lowcut", 220.0f }, { "grain", 80.0f }, { "moddepth", 20.0f } }, P::character },
        { e, "Cinematic: Hall 1978, Slow Light", { { "mode", 5.0f }, { "size", 100.0f }, { "decay", 14.0f }, { "predelay", 60.0f }, { "damping", 9000.0f }, { "level", 25.0f }, { "lowcut", 60.0f }, { "grain", 40.0f }, { "moddepth", 55.0f }, { "bassmult", 1.7f }, { "bassbelow", 500.0f }, { "bloom", 45.0f }, { "width", 140.0f } }, P::transform },
        { e, "Lo-Fi: Hall 1978, Worn-Out Machine", { { "mode", 5.0f }, { "size", 65.0f }, { "decay", 5.0f }, { "predelay", 20.0f }, { "damping", 6000.0f }, { "level", 38.0f }, { "lowcut", 200.0f }, { "grain", 100.0f }, { "moddepth", 75.0f } }, P::character },
        { e, "Send: Hall 1978, Reverb Only", { { "mode", 5.0f }, { "size", 70.0f }, { "decay", 5.0f }, { "predelay", 30.0f }, { "damping", 11000.0f }, { "level", 100.0f }, { "killdry", 1.0f }, { "lowcut", 200.0f }, { "grain", 35.0f }, { "moddepth", 35.0f } }, P::fit },
    };
    return presets;
}

} // namespace afax
