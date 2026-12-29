#include "Presets.h"

namespace afax
{

/** Piu-Pau's Lamp style (D150), and Vibrato. Style 3 is Lamp. The original had no feedback and moved both sides
    together, so where a preset is meant to sound like it, Feedback and Stereo Phase are at 0. */
const std::vector<FactoryPreset>& getLampPresets()
{
    using P = PresetPurpose;
    constexpr auto e = EffectId::feisseri;
    static const std::vector<FactoryPreset> presets {
        { e, "Psychedelic: Slow Lamp, Big Guitar", { { "style", 3.0f }, { "rate", 1.0f }, { "depth", 85.0f }, { "feedback", 0.0f }, { "stereo", 0.0f } }, P::character },
        { e, "Guitar: Lamp Throb, Clean Chords", { { "style", 3.0f }, { "rate", 1.9f }, { "depth", 70.0f }, { "feedback", 0.0f }, { "stereo", 0.0f } }, P::character },
        { e, "Guitar: Fast Lamp, Fake Rotor", { { "style", 3.0f }, { "rate", 5.5f }, { "depth", 90.0f }, { "feedback", 0.0f }, { "stereo", 60.0f } }, P::character },
        { e, "Guitar: Lamp Vibrato", { { "style", 3.0f }, { "rate", 4.8f }, { "depth", 75.0f }, { "feedback", 0.0f }, { "stereo", 0.0f }, { "vibrato", 1.0f } }, P::character },
        { e, "Rock: Lamp Lead, Leaning In", { { "style", 3.0f }, { "rate", 1.3f }, { "depth", 75.0f }, { "feedback", 25.0f }, { "stereo", 0.0f }, { "follow", 20.0f }, { "followfall", 500.0f } }, P::character },
        { e, "Soul: Lamp on the Electric Piano", { { "style", 3.0f }, { "rate", 0.8f }, { "depth", 65.0f }, { "feedback", 0.0f }, { "stereo", 90.0f } }, P::character },
        { e, "Keys: Two Lamps, Wide Organ", { { "style", 3.0f }, { "rate", 2.6f }, { "depth", 80.0f }, { "feedback", 10.0f }, { "stereo", 180.0f } }, P::character },
        { e, "Bass: Lamp Below, Limping", { { "style", 3.0f }, { "sync", 1.0f }, { "note", 9.0f }, { "depth", 70.0f }, { "feedback", 0.0f }, { "stereo", 0.0f }, { "centre", 500.0f }, { "mix", 75.0f } }, P::character },
        { e, "Drums: Lamp Over the Break", { { "style", 3.0f }, { "sync", 1.0f }, { "note", 12.0f }, { "depth", 90.0f }, { "feedback", 20.0f }, { "stereo", 30.0f }, { "centre", 1100.0f }, { "mix", 80.0f } }, P::character },
        { e, "Vocal: Lamp in the Haze", { { "style", 3.0f }, { "rate", 0.7f }, { "depth", 60.0f }, { "feedback", 0.0f }, { "stereo", 70.0f }, { "mix", 65.0f } }, P::character },
        { e, "Ambient: Lamp That Never Hurries", { { "style", 3.0f }, { "rate", 0.09f }, { "depth", 100.0f }, { "feedback", 35.0f }, { "stereo", 120.0f } }, P::transform },
        { e, "Lo-Fi: Warped Lamp Vibrato", { { "style", 3.0f }, { "rate", 2.2f }, { "depth", 100.0f }, { "feedback", 0.0f }, { "stereo", 25.0f }, { "vibrato", 1.0f } }, P::transform },
    };
    return presets;
}

} // namespace afax
