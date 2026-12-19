#include "Presets.h"
#include "PluginProcessor.h"

namespace afax
{

namespace
{
    juce::String keyOf (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }
} // namespace

// Starting points, named by source. Choice values are item indices; switches are 0/1.
const std::vector<FactoryPreset>& getFactoryPresets()
{
    using E = EffectId;
    static const std::vector<FactoryPreset> presets {
        // Iikuu (Parametric EQ). Bands: 1 Low Cut, 2 Low shelf, 3 Low Mid, 4 High Mid, 5 High shelf, 6 High Cut.
        // Types: 0 Bell, 1 Low Shelf, 2 High Shelf, 3 Low Cut, 4 High Cut, 5 Notch. Slopes: 0-3 = 12-48 dB. Routes: 0 Stereo, 1 Mid, 2 Side.
        // Iikuu: vocals
        { E::iikuu, "Vocal: Clean and Present", { { "b1freq", 90.0f }, { "b3freq", 300.0f }, { "b3gain", -2.5f }, { "b3q", 1.2f },
                                                  { "b4freq", 3200.0f }, { "b4gain", 2.0f }, { "b4q", 0.9f }, { "b5freq", 10000.0f }, { "b5gain", 2.5f } } },
        { E::iikuu, "Vocal: Tame Mud (Dynamic)", { { "b1freq", 80.0f }, { "b3freq", 450.0f }, { "b3q", 1.4f }, { "b3dynthr", -30.0f }, { "b3dynrange", -5.0f },
                                                   { "b4freq", 5000.0f }, { "b4gain", 1.5f } } },
        { E::iikuu, "Vocal: Airy Pop",
          { { "b1freq", 100.0f }, { "b3freq", 350.0f }, { "b3gain", -2.0f }, { "b4freq", 4500.0f }, { "b4gain", 1.5f },
            { "b4q", 0.8f }, { "b5freq", 12000.0f }, { "b5gain", 4.0f } } },
        { E::iikuu, "Vocal: Warm and Close",
          { { "b1freq", 70.0f }, { "b2freq", 180.0f }, { "b2gain", 2.0f }, { "b3freq", 500.0f }, { "b3gain", -1.5f },
            { "b4freq", 3000.0f }, { "b4gain", 1.0f }, { "b5freq", 10000.0f }, { "b5gain", -1.0f } } },
        { E::iikuu, "Vocal: Rap Upfront",
          { { "b1freq", 85.0f }, { "b3freq", 280.0f }, { "b3gain", -3.0f }, { "b3q", 1.2f }, { "b4freq", 2500.0f },
            { "b4gain", 3.0f }, { "b4q", 0.9f }, { "b5freq", 9000.0f }, { "b5gain", 2.0f } } },
        { E::iikuu, "Vocal: Soften Harshness (Dynamic)",
          { { "b1freq", 80.0f }, { "b4freq", 3500.0f }, { "b4q", 1.6f }, { "b4dynthr", -32.0f }, { "b4dynrange", -5.0f },
            { "b5freq", 11000.0f }, { "b5gain", 1.5f } } },
        { E::iikuu, "Vocal: Tame Sibilance (Dynamic)",
          { { "b1freq", 80.0f }, { "b4freq", 7000.0f }, { "b4q", 2.0f }, { "b4dynthr", -36.0f }, { "b4dynrange", -7.0f } } },
        { E::iikuu, "Vocal: Backing, Sit Behind",
          { { "b1freq", 160.0f }, { "b1slope", 1.0f }, { "b3freq", 400.0f }, { "b3gain", -3.0f }, { "b4freq", 3000.0f },
            { "b4gain", -2.5f }, { "b4q", 0.7f }, { "b5freq", 10000.0f }, { "b5gain", 2.0f } } },
        { E::iikuu, "Vocal: Nasal Fix",
          { { "b1freq", 80.0f }, { "b3freq", 1000.0f }, { "b3gain", -4.0f }, { "b3q", 2.0f }, { "b4freq", 4000.0f },
            { "b4gain", 1.5f } } },
        // Iikuu: drums
        { E::iikuu, "Drums: Kick Punch", { { "b1freq", 30.0f }, { "b2freq", 60.0f }, { "b2gain", 3.0f }, { "b3freq", 350.0f }, { "b3gain", -4.0f },
                                           { "b3q", 1.5f }, { "b4freq", 4000.0f }, { "b4gain", 3.0f } } },
        { E::iikuu, "Drums: Kick, Deep 808",
          { { "b2freq", 50.0f }, { "b2gain", 3.0f }, { "b3freq", 200.0f }, { "b3gain", -3.0f }, { "b3q", 1.0f },
            { "b6freq", 9000.0f }, { "b6slope", 0.0f } } },
        { E::iikuu, "Drums: Kick, Click and Thump",
          { { "b1freq", 28.0f }, { "b2type", 0.0f }, { "b2freq", 65.0f }, { "b2gain", 3.5f }, { "b2q", 1.2f },
            { "b3freq", 400.0f }, { "b3gain", -5.0f }, { "b3q", 1.2f }, { "b4freq", 5500.0f }, { "b4gain", 4.0f },
            { "b4q", 1.2f } } },
        { E::iikuu, "Drums: Snare, Body and Crack",
          { { "b1freq", 90.0f }, { "b2type", 0.0f }, { "b2freq", 200.0f }, { "b2gain", 3.0f }, { "b2q", 1.2f },
            { "b3freq", 600.0f }, { "b3gain", -2.5f }, { "b3q", 1.5f }, { "b4freq", 4000.0f }, { "b4gain", 3.0f },
            { "b5freq", 10000.0f }, { "b5gain", 1.5f } } },
        { E::iikuu, "Drums: Snare, Remove Ring",
          { { "b1freq", 90.0f }, { "b3freq", 850.0f }, { "b3gain", -8.0f }, { "b3q", 8.0f }, { "b4freq", 5000.0f },
            { "b4gain", 1.5f } } },
        { E::iikuu, "Drums: Toms, Big and Clear",
          { { "b1freq", 50.0f }, { "b2freq", 100.0f }, { "b2gain", 3.0f }, { "b3freq", 450.0f }, { "b3gain", -5.0f },
            { "b3q", 1.0f }, { "b4freq", 4500.0f }, { "b4gain", 3.0f } } },
        { E::iikuu, "Drums: Hi-Hats, Clean Sparkle",
          { { "b1freq", 350.0f }, { "b1slope", 1.0f }, { "b3freq", 900.0f }, { "b3gain", -2.0f }, { "b4freq", 3500.0f },
            { "b4gain", -1.5f }, { "b5freq", 11000.0f }, { "b5gain", 2.5f } } },
        { E::iikuu, "Drums: Overheads, Smooth",
          { { "b1freq", 200.0f }, { "b3freq", 500.0f }, { "b3gain", -2.0f }, { "b4freq", 4000.0f }, { "b4gain", -2.0f },
            { "b4q", 1.0f }, { "b5freq", 12000.0f }, { "b5gain", 2.0f } } },
        { E::iikuu, "Drums: Bus Polish",
          { { "b1freq", 28.0f }, { "b2freq", 80.0f }, { "b2gain", 1.5f }, { "b3freq", 400.0f }, { "b3gain", -2.0f },
            { "b3q", 0.8f }, { "b4freq", 4000.0f }, { "b4gain", 1.0f }, { "b5freq", 10000.0f }, { "b5gain", 1.5f } } },
        { E::iikuu, "Drums: Loop, Make Room for Kick",
          { { "b1freq", 150.0f }, { "b1slope", 2.0f }, { "b3freq", 400.0f }, { "b3gain", -2.0f }, { "b5freq", 9000.0f },
            { "b5gain", 2.0f } } },
        // Iikuu: bass
        { E::iikuu, "Bass: Tight Low End", { { "b1freq", 35.0f }, { "b2freq", 80.0f }, { "b2gain", 2.0f }, { "b3freq", 250.0f }, { "b3gain", -3.0f },
                                             { "b4freq", 900.0f }, { "b4gain", 1.5f }, { "b6freq", 8000.0f } } },
        { E::iikuu, "Bass: 808 Audible on Phones",
          { { "b1freq", 25.0f }, { "b3freq", 250.0f }, { "b3gain", -1.5f }, { "b4freq", 800.0f }, { "b4gain", 3.5f },
            { "b4q", 0.8f } } },
        { E::iikuu, "Bass: Sub Only",
          { { "b6freq", 110.0f }, { "b6slope", 3.0f }, { "b1freq", 25.0f } } },
        { E::iikuu, "Bass: Make Room for Kick (Dynamic)",
          { { "b1freq", 30.0f }, { "b2type", 0.0f }, { "b2freq", 60.0f }, { "b2q", 1.4f }, { "b2dynthr", -30.0f },
            { "b2dynrange", -4.0f }, { "b4freq", 900.0f }, { "b4gain", 1.5f } } },
        { E::iikuu, "Bass: Electric, Finger Definition",
          { { "b1freq", 38.0f }, { "b2freq", 90.0f }, { "b2gain", 1.5f }, { "b3freq", 220.0f }, { "b3gain", -2.5f },
            { "b4freq", 1400.0f }, { "b4gain", 3.0f }, { "b4q", 1.0f }, { "b6freq", 9000.0f }, { "b6slope", 0.0f } } },
        // Iikuu: guitars, keys and synths
        { E::iikuu, "Guitar: Acoustic, Strum Sparkle",
          { { "b1freq", 100.0f }, { "b3freq", 220.0f }, { "b3gain", -3.0f }, { "b3q", 1.0f }, { "b4freq", 5000.0f },
            { "b4gain", 1.5f }, { "b5freq", 11000.0f }, { "b5gain", 3.0f } } },
        { E::iikuu, "Guitar: Electric, Cut Through",
          { { "b1freq", 100.0f }, { "b3freq", 350.0f }, { "b3gain", -2.0f }, { "b4freq", 2200.0f }, { "b4gain", 2.5f },
            { "b4q", 1.0f }, { "b6freq", 11000.0f }, { "b6slope", 0.0f } } },
        { E::iikuu, "Guitar: Heavy, Tight Rhythm",
          { { "b1freq", 90.0f }, { "b1slope", 2.0f }, { "b3freq", 300.0f }, { "b3gain", -2.0f }, { "b4freq", 3800.0f },
            { "b4gain", -2.5f }, { "b4q", 2.5f }, { "b6freq", 10500.0f } } },
        { E::iikuu, "Keys: Piano, Clear",
          { { "b1freq", 40.0f }, { "b3freq", 300.0f }, { "b3gain", -2.5f }, { "b3q", 0.9f }, { "b4freq", 3000.0f },
            { "b4gain", 1.5f }, { "b5freq", 10000.0f }, { "b5gain", 2.0f } } },
        { E::iikuu, "Keys: Piano, Lo-Fi Felt",
          { { "b1freq", 120.0f }, { "b1slope", 0.0f }, { "b2freq", 250.0f }, { "b2gain", 2.0f }, { "b4freq", 2500.0f },
            { "b4gain", -3.0f }, { "b4q", 0.7f }, { "b6freq", 5000.0f }, { "b6slope", 0.0f } } },
        { E::iikuu, "Synth: Lead, Forward",
          { { "b1freq", 150.0f }, { "b3freq", 400.0f }, { "b3gain", -2.0f }, { "b4freq", 2800.0f }, { "b4gain", 3.0f },
            { "b4q", 0.9f }, { "b5freq", 10000.0f }, { "b5gain", 1.0f } } },
        { E::iikuu, "Synth: Pad, Leave Room for Vocals",
          { { "b1freq", 180.0f }, { "b3freq", 350.0f }, { "b3gain", -1.5f }, { "b4freq", 2500.0f }, { "b4gain", -4.0f },
            { "b4q", 0.6f }, { "b4route", 1.0f }, { "b5freq", 10000.0f }, { "b5gain", 2.0f }, { "b5route", 2.0f } } },
        { E::iikuu, "Synth: Supersaw, De-Fizz",
          { { "b1freq", 150.0f }, { "b3freq", 350.0f }, { "b3gain", -2.0f }, { "b4freq", 7500.0f }, { "b4q", 1.0f },
            { "b4dynthr", -38.0f }, { "b4dynrange", -5.0f }, { "b6freq", 17000.0f }, { "b6slope", 0.0f } } },
        { E::iikuu, "Strings: Silky",
          { { "b1freq", 60.0f }, { "b3freq", 450.0f }, { "b3gain", -1.5f }, { "b4freq", 2800.0f }, { "b4gain", -2.0f },
            { "b4q", 1.0f }, { "b5freq", 10000.0f }, { "b5gain", 2.5f } } },
        // Iikuu: mix bus and master
        { E::iikuu, "Mix Bus: Gentle Smile", { { "b2freq", 60.0f }, { "b2gain", 1.5f }, { "b3freq", 400.0f }, { "b3gain", -1.0f }, { "b3q", 0.7f },
                                               { "b5freq", 12000.0f }, { "b5gain", 1.5f } } },
        { E::iikuu, "Mix Bus: Wider Highs (Mid/Side)",
          { { "b1type", 1.0f }, { "b1freq", 120.0f }, { "b1gain", -6.0f }, { "b1route", 2.0f }, { "b4freq", 3000.0f },
            { "b4gain", 0.7f }, { "b4q", 0.6f }, { "b4route", 1.0f }, { "b5freq", 9000.0f }, { "b5gain", 2.5f },
            { "b5route", 2.0f } } },
        { E::iikuu, "Mix Bus: Low Mud Cleanup",
          { { "b1freq", 24.0f }, { "b3freq", 280.0f }, { "b3gain", -2.0f }, { "b3q", 0.8f }, { "b4freq", 500.0f },
            { "b4gain", -1.0f }, { "b4q", 0.8f } } },
        { E::iikuu, "Mix Bus: Vintage Warm",
          { { "b2freq", 100.0f }, { "b2gain", 2.0f }, { "b4freq", 3500.0f }, { "b4gain", -0.8f }, { "b4q", 0.6f },
            { "b5freq", 9000.0f }, { "b5gain", -1.5f }, { "b6freq", 18000.0f }, { "b6slope", 0.0f } } },
        { E::iikuu, "Master: Final Air",
          { { "b1freq", 22.0f }, { "b5freq", 14000.0f }, { "b5gain", 2.0f } } },
        { E::iikuu, "Master: Mono Low End",
          { { "b1freq", 120.0f }, { "b1slope", 1.0f }, { "b1route", 2.0f } } },
        // Iikuu: repair
        { E::iikuu, "Fix: Mains Hum 50 Hz (Europe)",
          { { "b1freq", 30.0f }, { "b2type", 5.0f }, { "b2freq", 50.0f }, { "b2q", 12.0f }, { "b3type", 5.0f },
            { "b3freq", 100.0f }, { "b3q", 14.0f }, { "b4type", 5.0f }, { "b4freq", 150.0f }, { "b4q", 16.0f },
            { "b5type", 5.0f }, { "b5freq", 250.0f }, { "b5q", 18.0f } } },
        { E::iikuu, "Fix: Mains Hum 60 Hz (US)",
          { { "b1freq", 35.0f }, { "b2type", 5.0f }, { "b2freq", 60.0f }, { "b2q", 12.0f }, { "b3type", 5.0f },
            { "b3freq", 120.0f }, { "b3q", 14.0f }, { "b4type", 5.0f }, { "b4freq", 180.0f }, { "b4q", 16.0f },
            { "b5type", 5.0f }, { "b5freq", 300.0f }, { "b5q", 18.0f } } },
        { E::iikuu, "Fix: Rumble and Hiss",
          { { "b1freq", 60.0f }, { "b1slope", 2.0f }, { "b6freq", 13000.0f } } },
        // Iikuu: effects
        { E::iikuu, "FX: Telephone",
          { { "b1freq", 400.0f }, { "b1slope", 2.0f }, { "b4freq", 1600.0f }, { "b4gain", 5.0f }, { "b4q", 1.0f },
            { "b6freq", 3200.0f }, { "b6slope", 2.0f } } },
        { E::iikuu, "FX: Old Radio",
          { { "b1freq", 250.0f }, { "b1slope", 1.0f }, { "b3freq", 900.0f }, { "b3gain", 4.0f }, { "b3q", 1.2f },
            { "b4freq", 2500.0f }, { "b4gain", 2.0f }, { "b6freq", 5000.0f }, { "b6slope", 1.0f } } },
        { E::iikuu, "FX: Next Room",
          { { "b2freq", 120.0f }, { "b2gain", 2.0f }, { "b4freq", 2000.0f }, { "b4gain", -4.0f }, { "b4q", 0.6f },
            { "b6freq", 700.0f }, { "b6slope", 1.0f } } },

        // MultiKompro (Multiband Compressor)
        // A band at 0 % Amount is left alone; 100 % is 8:1. Speed 0 = 30/400 ms, 100 = 1/40 ms (attack/release).
        // MultiKompro: vocals
        { E::moltibandi, "Vocal: Smooth", { { "lowamount", 20.0f }, { "midamount", 40.0f }, { "highamount", 50.0f }, { "speed", 60.0f }, { "highx", 5000.0f } } },
        { E::moltibandi, "Vocal: Upfront Pop",
          { { "lowamount", 35.0f }, { "midamount", 45.0f }, { "highamount", 35.0f }, { "speed", 65.0f },
            { "lowx", 180.0f }, { "highx", 4500.0f }, { "midthr", -28.0f }, { "midgain", 2.5f }, { "highgain", 2.0f } } },
        { E::moltibandi, "Vocal: De-Ess Only",
          { { "lowamount", 0.0f }, { "midamount", 0.0f }, { "highamount", 70.0f }, { "speed", 90.0f },
            { "highx", 5500.0f }, { "highthr", -34.0f } } },
        { E::moltibandi, "Vocal: Tame Boomy Lows",
          { { "lowamount", 60.0f }, { "midamount", 10.0f }, { "highamount", 0.0f }, { "speed", 45.0f },
            { "lowx", 250.0f }, { "lowthr", -30.0f } } },
        { E::moltibandi, "Vocal: Rap, In Your Face",
          { { "lowamount", 45.0f }, { "midamount", 60.0f }, { "highamount", 50.0f }, { "speed", 75.0f },
            { "upward", 25.0f }, { "lowx", 160.0f }, { "highx", 5000.0f }, { "midthr", -28.0f }, { "midgain", 3.0f },
            { "highgain", 2.0f } } },
        { E::moltibandi, "Vocal: Breathy Detail",
          { { "lowamount", 15.0f }, { "midamount", 25.0f }, { "highamount", 30.0f }, { "speed", 55.0f },
            { "upward", 60.0f }, { "highx", 6000.0f }, { "highthr", -32.0f } } },
        { E::moltibandi, "Vocal: Podcast Voice",
          { { "lowamount", 45.0f }, { "midamount", 40.0f }, { "highamount", 45.0f }, { "speed", 50.0f },
            { "lowx", 150.0f }, { "highx", 5000.0f }, { "lowthr", -28.0f }, { "midthr", -26.0f }, { "highthr", -30.0f },
            { "midgain", 2.0f } } },
        // MultiKompro: drums
        { E::moltibandi, "Drums: Punchy Bus", { { "lowamount", 45.0f }, { "midamount", 30.0f }, { "highamount", 25.0f }, { "speed", 70.0f }, { "lowthr", -20.0f } } },
        { E::moltibandi, "Drums: Glue, Keep the Snap",
          { { "lowamount", 20.0f }, { "midamount", 20.0f }, { "highamount", 10.0f }, { "speed", 25.0f },
            { "lowgain", 1.0f }, { "highgain", 0.5f } } },
        { E::moltibandi, "Drums: Kick, Tight Sub",
          { { "lowamount", 55.0f }, { "midamount", 15.0f }, { "highamount", 0.0f }, { "speed", 45.0f },
            { "lowx", 90.0f }, { "lowthr", -20.0f }, { "lowgain", 2.0f } } },
        { E::moltibandi, "Drums: Snare, More Body",
          { { "lowamount", 10.0f }, { "midamount", 45.0f }, { "highamount", 20.0f }, { "speed", 35.0f },
            { "lowx", 150.0f }, { "highx", 4000.0f }, { "midgain", 3.0f }, { "highgain", 1.0f } } },
        { E::moltibandi, "Drums: Tame Cymbals",
          { { "lowamount", 0.0f }, { "midamount", 10.0f }, { "highamount", 60.0f }, { "speed", 70.0f },
            { "highx", 6000.0f }, { "highthr", -34.0f } } },
        { E::moltibandi, "Drums: Room Explosion",
          { { "lowamount", 50.0f }, { "midamount", 85.0f }, { "highamount", 70.0f }, { "speed", 85.0f },
            { "upward", 70.0f }, { "midthr", -32.0f }, { "highthr", -34.0f }, { "lowgain", 1.0f } } },
        { E::moltibandi, "Drums: Parallel Crush",
          { { "lowamount", 80.0f }, { "midamount", 90.0f }, { "highamount", 80.0f }, { "speed", 90.0f },
            { "upward", 40.0f }, { "lowthr", -34.0f }, { "midthr", -34.0f }, { "highthr", -36.0f }, { "lowgain", 5.0f },
            { "midgain", 5.0f }, { "highgain", 5.0f }, { "mix", 35.0f } } },
        { E::moltibandi, "Drums: Loop, Lo-Fi Squash",
          { { "lowamount", 70.0f }, { "midamount", 80.0f }, { "highamount", 60.0f }, { "speed", 60.0f },
            { "midthr", -32.0f }, { "midgain", 3.0f }, { "highgain", -4.0f } } },
        // MultiKompro: bass
        { E::moltibandi, "Bass: Even Out", { { "lowamount", 60.0f }, { "midamount", 35.0f }, { "highamount", 10.0f }, { "lowx", 120.0f } } },
        { E::moltibandi, "Bass: Sub Locked in Place",
          { { "lowamount", 85.0f }, { "midamount", 25.0f }, { "highamount", 10.0f }, { "speed", 35.0f },
            { "lowx", 100.0f }, { "lowthr", -28.0f }, { "lowgain", 3.0f } } },
        { E::moltibandi, "Bass: 808 Sustain",
          { { "lowamount", 65.0f }, { "midamount", 45.0f }, { "highamount", 20.0f }, { "speed", 60.0f },
            { "upward", 40.0f }, { "lowx", 110.0f }, { "lowthr", -22.0f }, { "midgain", 2.0f } } },
        { E::moltibandi, "Bass: Slap, Catch the Pops",
          { { "lowamount", 35.0f }, { "midamount", 40.0f }, { "highamount", 75.0f }, { "speed", 85.0f },
            { "lowx", 150.0f }, { "highx", 2500.0f }, { "highthr", -32.0f } } },
        { E::moltibandi, "Bass: Growl Forward",
          { { "lowamount", 45.0f }, { "midamount", 60.0f }, { "highamount", 35.0f }, { "speed", 65.0f },
            { "upward", 35.0f }, { "lowx", 130.0f }, { "highx", 2500.0f }, { "midthr", -28.0f }, { "midgain", 3.0f } } },
        // MultiKompro: guitars, keys and synths
        { E::moltibandi, "Guitar: Palm Mute Control",
          { { "lowamount", 70.0f }, { "midamount", 15.0f }, { "highamount", 10.0f }, { "speed", 75.0f },
            { "lowx", 220.0f }, { "highx", 4000.0f }, { "lowthr", -30.0f } } },
        { E::moltibandi, "Guitar: Acoustic, Even Strum",
          { { "lowamount", 40.0f }, { "midamount", 30.0f }, { "highamount", 35.0f }, { "speed", 50.0f },
            { "lowx", 180.0f }, { "highx", 5000.0f }, { "highgain", 1.5f } } },
        { E::moltibandi, "Keys: Piano, Balanced",
          { { "lowamount", 30.0f }, { "midamount", 25.0f }, { "highamount", 25.0f }, { "speed", 35.0f },
            { "lowx", 180.0f }, { "highx", 3500.0f }, { "midgain", 1.0f }, { "highgain", 1.0f } } },
        { E::moltibandi, "Synth: Supersaw, Dense",
          { { "lowamount", 30.0f }, { "midamount", 55.0f }, { "highamount", 60.0f }, { "speed", 70.0f },
            { "upward", 45.0f }, { "lowx", 180.0f }, { "highx", 4500.0f }, { "highgain", 1.0f } } },
        { E::moltibandi, "Synth: Pluck, Bright and Tight",
          { { "lowamount", 40.0f }, { "midamount", 35.0f }, { "highamount", 20.0f }, { "speed", 80.0f },
            { "highx", 4000.0f }, { "highgain", 2.5f } } },
        { E::moltibandi, "Synth: Pad, Steady Bed",
          { { "lowamount", 40.0f }, { "midamount", 45.0f }, { "highamount", 40.0f }, { "speed", 15.0f },
            { "upward", 25.0f } } },
        // MultiKompro: upward and extreme
        { E::moltibandi, "Upward: Bring Up Details", { { "lowamount", 15.0f }, { "midamount", 15.0f }, { "highamount", 15.0f }, { "upward", 40.0f } } },
        { E::moltibandi, "Upward: Everything Louder",
          { { "lowamount", 60.0f }, { "midamount", 60.0f }, { "highamount", 60.0f }, { "speed", 70.0f },
            { "upward", 70.0f }, { "lowthr", -28.0f }, { "midthr", -30.0f }, { "highthr", -32.0f } } },
        { E::moltibandi, "Extreme: Over the Top",
          { { "lowamount", 100.0f }, { "midamount", 100.0f }, { "highamount", 100.0f }, { "speed", 85.0f },
            { "upward", 100.0f }, { "lowx", 120.0f }, { "highx", 2500.0f }, { "lowthr", -28.0f }, { "midthr", -30.0f },
            { "highthr", -32.0f }, { "lowgain", 3.0f }, { "midgain", 2.0f }, { "highgain", 3.0f } } },
        { E::moltibandi, "Extreme: Over the Top, Half Strength",
          { { "lowamount", 100.0f }, { "midamount", 100.0f }, { "highamount", 100.0f }, { "speed", 85.0f },
            { "upward", 100.0f }, { "lowx", 120.0f }, { "highx", 2500.0f }, { "lowthr", -28.0f }, { "midthr", -30.0f },
            { "highthr", -32.0f }, { "lowgain", 3.0f }, { "midgain", 2.0f }, { "highgain", 3.0f }, { "mix", 45.0f } } },
        { E::moltibandi, "Extreme: Pumping Lows",
          { { "lowamount", 100.0f }, { "midamount", 20.0f }, { "highamount", 10.0f }, { "speed", 20.0f },
            { "lowx", 160.0f }, { "lowthr", -36.0f }, { "lowgain", 5.0f } } },
        { E::moltibandi, "Extreme: Sizzle",
          { { "lowamount", 20.0f }, { "midamount", 40.0f }, { "highamount", 100.0f }, { "speed", 95.0f },
            { "upward", 90.0f }, { "highx", 5000.0f }, { "highthr", -36.0f }, { "highgain", 3.0f } } },
        // MultiKompro: mix bus and master
        { E::moltibandi, "Mix Bus: Glue", { { "lowamount", 25.0f }, { "midamount", 20.0f }, { "highamount", 20.0f }, { "speed", 40.0f } } },
        { E::moltibandi, "Mix Bus: Slow and Invisible",
          { { "lowamount", 12.0f }, { "midamount", 10.0f }, { "highamount", 10.0f }, { "speed", 15.0f },
            { "lowthr", -20.0f }, { "midthr", -20.0f }, { "highthr", -22.0f } } },
        { E::moltibandi, "Mix Bus: Control the Low End",
          { { "lowamount", 45.0f }, { "midamount", 8.0f }, { "highamount", 8.0f }, { "speed", 35.0f },
            { "lowx", 130.0f }, { "lowthr", -22.0f }, { "lowgain", 1.0f } } },
        { E::moltibandi, "Mix Bus: Soften Harsh Mids",
          { { "lowamount", 5.0f }, { "midamount", 10.0f }, { "highamount", 40.0f }, { "speed", 60.0f },
            { "highx", 2500.0f }, { "highthr", -28.0f } } },
        { E::moltibandi, "Mix Bus: Dance Energy",
          { { "lowamount", 45.0f }, { "midamount", 25.0f }, { "highamount", 30.0f }, { "speed", 55.0f },
            { "upward", 15.0f }, { "lowx", 120.0f }, { "highx", 5000.0f }, { "lowgain", 1.5f }, { "highgain", 1.5f } } },
        { E::moltibandi, "Master: Gentle Polish",
          { { "lowamount", 15.0f }, { "midamount", 10.0f }, { "highamount", 12.0f }, { "speed", 30.0f },
            { "lowx", 120.0f }, { "highx", 5000.0f }, { "lowthr", -18.0f }, { "midthr", -18.0f }, { "highthr", -20.0f } } },
        { E::moltibandi, "Master: Even Tone",
          { { "lowamount", 25.0f }, { "midamount", 18.0f }, { "highamount", 25.0f }, { "speed", 40.0f },
            { "lowx", 150.0f }, { "highx", 4500.0f }, { "lowthr", -20.0f }, { "midthr", -20.0f }, { "highthr", -24.0f },
            { "midgain", 0.5f }, { "highgain", 0.5f } } },
        { E::moltibandi, "Master: Loud and Dense",
          { { "lowamount", 40.0f }, { "midamount", 35.0f }, { "highamount", 35.0f }, { "speed", 60.0f },
            { "upward", 20.0f }, { "lowx", 120.0f }, { "highx", 4500.0f }, { "lowgain", 1.5f }, { "midgain", 1.5f },
            { "highgain", 1.5f } } },

        // Maisteri (Mastering Suite). Targets: 0 Off, 1 Streaming -14, 2 Apple -16, 3 Podcast -16, 4 CD -9, 5 Club -8.
        { E::masteri, "Streaming: Balanced", { { "loudness", 4.0f }, { "intensity", 55.0f }, { "glue", 30.0f }, { "target", 1.0f } } },
        { E::masteri, "Club: Loud and Wide", { { "loudness", 9.0f }, { "intensity", 75.0f }, { "glue", 45.0f }, { "width", 110.0f },
                                               { "target", 5.0f }, { "ceiling", -0.8f } } },
        { E::masteri, "Acoustic: Gentle", { { "loudness", 2.0f }, { "intensity", 35.0f }, { "glue", 15.0f }, { "tone", 10.0f },
                                            { "warmth", 10.0f }, { "target", 2.0f } } },
        { E::masteri, "Analog: Warm", { { "loudness", 4.0f }, { "intensity", 55.0f }, { "tone", -15.0f }, { "glue", 40.0f },
                                        { "warmth", 45.0f }, { "bass", 1.0f } } },
        { E::masteri, "Podcast: Voice", { { "loudness", 6.0f }, { "intensity", 60.0f }, { "glue", 35.0f }, { "width", 80.0f },
                                          { "target", 3.0f }, { "monobass", 200.0f } } },
        // Genres. Loudness is a push into the limiter, so it assumes a mix with a few dB of headroom.
        // Maisteri: Electronic
        { E::masteri, "Electronic: House",
          { { "loudness", 7.0f }, { "intensity", 65.0f }, { "tone", 5.0f }, { "glue", 40.0f }, { "width", 110.0f },
            { "bass", 1.0f }, { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 130.0f }, { "release", 70.0f },
            { "target", 5.0f } } },
        { E::masteri, "Electronic: Deep House",
          { { "loudness", 5.5f }, { "intensity", 60.0f }, { "tone", -10.0f }, { "glue", 40.0f }, { "width", 110.0f },
            { "bass", 1.5f }, { "warmth", 30.0f }, { "monobass", 120.0f }, { "release", 110.0f }, { "target", 4.0f } } },
        { E::masteri, "Electronic: Techno",
          { { "loudness", 8.0f }, { "intensity", 70.0f }, { "tone", -5.0f }, { "glue", 45.0f }, { "width", 105.0f },
            { "bass", 1.5f }, { "warmth", 30.0f }, { "monobass", 150.0f }, { "release", 60.0f }, { "target", 5.0f } } },
        { E::masteri, "Electronic: Trance",
          { { "loudness", 7.5f }, { "intensity", 65.0f }, { "tone", 10.0f }, { "glue", 35.0f }, { "width", 125.0f },
            { "air", 1.5f }, { "warmth", 10.0f }, { "monobass", 140.0f }, { "release", 70.0f }, { "target", 5.0f } } },
        { E::masteri, "Electronic: Drum and Bass",
          { { "loudness", 8.5f }, { "intensity", 70.0f }, { "tone", 5.0f }, { "glue", 35.0f }, { "width", 110.0f },
            { "bass", 1.5f }, { "air", 1.0f }, { "warmth", 15.0f }, { "monobass", 150.0f }, { "release", 35.0f },
            { "ceiling", -0.8f }, { "target", 5.0f } } },
        { E::masteri, "Electronic: Dubstep",
          { { "loudness", 9.0f }, { "intensity", 75.0f }, { "tone", 5.0f }, { "glue", 40.0f }, { "width", 115.0f },
            { "bass", 2.0f }, { "air", 1.0f }, { "warmth", 25.0f }, { "monobass", 150.0f }, { "release", 40.0f },
            { "ceiling", -0.8f }, { "target", 5.0f } } },
        { E::masteri, "Electronic: Hardstyle",
          { { "loudness", 10.0f }, { "intensity", 80.0f }, { "tone", 10.0f }, { "glue", 45.0f }, { "width", 110.0f },
            { "bass", 1.0f }, { "air", 1.0f }, { "warmth", 35.0f }, { "monobass", 160.0f }, { "release", 35.0f },
            { "ceiling", -0.6f }, { "target", 5.0f } } },
        { E::masteri, "Electronic: Future Bass",
          { { "loudness", 7.5f }, { "intensity", 65.0f }, { "tone", 10.0f }, { "glue", 35.0f }, { "width", 130.0f },
            { "bass", 1.0f }, { "air", 2.0f }, { "warmth", 15.0f }, { "monobass", 140.0f }, { "release", 60.0f },
            { "target", 4.0f } } },
        { E::masteri, "Electronic: Synthwave",
          { { "loudness", 5.5f }, { "intensity", 60.0f }, { "tone", -5.0f }, { "glue", 40.0f }, { "width", 120.0f },
            { "bass", 1.0f }, { "air", 0.5f }, { "warmth", 40.0f }, { "monobass", 110.0f }, { "release", 100.0f },
            { "target", 4.0f } } },
        { E::masteri, "Electronic: Ambient",
          { { "loudness", 2.0f }, { "intensity", 40.0f }, { "tone", -5.0f }, { "glue", 10.0f }, { "width", 130.0f },
            { "air", 0.5f }, { "warmth", 15.0f }, { "monobass", 60.0f }, { "release", 300.0f }, { "target", 1.0f } } },
        // Maisteri: Hip-hop and R&B
        { E::masteri, "Hip-Hop: Trap",
          { { "loudness", 8.0f }, { "intensity", 70.0f }, { "tone", 5.0f }, { "glue", 30.0f }, { "width", 110.0f },
            { "bass", 2.0f }, { "air", 1.5f }, { "warmth", 25.0f }, { "monobass", 140.0f }, { "release", 50.0f },
            { "target", 4.0f } } },
        { E::masteri, "Hip-Hop: Boom Bap",
          { { "loudness", 5.5f }, { "intensity", 60.0f }, { "tone", -15.0f }, { "glue", 45.0f }, { "width", 95.0f },
            { "bass", 1.5f }, { "warmth", 45.0f }, { "monobass", 120.0f }, { "release", 90.0f }, { "target", 4.0f } } },
        { E::masteri, "Hip-Hop: Drill",
          { { "loudness", 8.0f }, { "intensity", 70.0f }, { "glue", 30.0f }, { "width", 105.0f }, { "bass", 2.5f },
            { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 150.0f }, { "release", 45.0f }, { "target", 4.0f } } },
        { E::masteri, "Hip-Hop: Lo-Fi Beats",
          { { "loudness", 3.0f }, { "intensity", 60.0f }, { "tone", -35.0f }, { "glue", 45.0f }, { "width", 90.0f },
            { "bass", 1.0f }, { "air", -2.0f }, { "warmth", 60.0f }, { "monobass", 100.0f }, { "release", 150.0f },
            { "target", 1.0f } } },
        { E::masteri, "Hip-Hop: Phonk",
          { { "loudness", 9.5f }, { "intensity", 80.0f }, { "glue", 50.0f }, { "width", 105.0f }, { "bass", 2.5f },
            { "warmth", 65.0f }, { "monobass", 160.0f }, { "release", 40.0f }, { "ceiling", -0.8f }, { "target", 5.0f } } },
        { E::masteri, "R&B: Modern Smooth",
          { { "loudness", 5.0f }, { "intensity", 55.0f }, { "tone", 5.0f }, { "glue", 30.0f }, { "width", 110.0f },
            { "bass", 1.5f }, { "air", 1.5f }, { "warmth", 20.0f }, { "monobass", 110.0f }, { "release", 110.0f },
            { "target", 1.0f } } },
        { E::masteri, "R&B: Neo Soul",
          { { "loudness", 4.0f }, { "intensity", 55.0f }, { "tone", -10.0f }, { "glue", 35.0f }, { "width", 105.0f },
            { "bass", 1.0f }, { "air", 0.5f }, { "warmth", 40.0f }, { "monobass", 90.0f }, { "release", 140.0f },
            { "target", 1.0f } } },
        // Maisteri: Pop
        { E::masteri, "Pop: Modern Radio",
          { { "loudness", 7.0f }, { "intensity", 65.0f }, { "tone", 10.0f }, { "glue", 35.0f }, { "width", 110.0f },
            { "bass", 0.5f }, { "air", 1.5f }, { "warmth", 15.0f }, { "monobass", 120.0f }, { "release", 70.0f },
            { "target", 4.0f } } },
        { E::masteri, "Pop: Ballad",
          { { "loudness", 4.0f }, { "intensity", 50.0f }, { "tone", 5.0f }, { "glue", 25.0f }, { "width", 110.0f },
            { "air", 1.0f }, { "warmth", 15.0f }, { "monobass", 90.0f }, { "release", 160.0f }, { "target", 1.0f } } },
        { E::masteri, "Pop: Dance Pop",
          { { "loudness", 7.5f }, { "intensity", 70.0f }, { "tone", 10.0f }, { "glue", 40.0f }, { "width", 115.0f },
            { "bass", 1.0f }, { "air", 1.5f }, { "warmth", 15.0f }, { "monobass", 130.0f }, { "release", 60.0f },
            { "target", 4.0f } } },
        { E::masteri, "Pop: Indie",
          { { "loudness", 4.5f }, { "intensity", 55.0f }, { "tone", -5.0f }, { "glue", 35.0f }, { "width", 105.0f },
            { "warmth", 30.0f }, { "monobass", 90.0f }, { "release", 110.0f }, { "target", 1.0f } } },
        { E::masteri, "Pop: Hyperpop",
          { { "loudness", 11.0f }, { "intensity", 85.0f }, { "tone", 20.0f }, { "glue", 45.0f }, { "width", 130.0f },
            { "bass", 1.5f }, { "air", 2.0f }, { "warmth", 45.0f }, { "monobass", 150.0f }, { "release", 25.0f },
            { "ceiling", -0.5f }, { "target", 5.0f } } },
        { E::masteri, "Pop: Iskelm\xc3\xa4",
          { { "loudness", 5.5f }, { "intensity", 60.0f }, { "tone", 5.0f }, { "glue", 35.0f }, { "width", 105.0f },
            { "bass", 0.5f }, { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 110.0f }, { "release", 100.0f },
            { "target", 4.0f } } },
        // Maisteri: Rock and metal
        { E::masteri, "Rock: Modern",
          { { "loudness", 6.5f }, { "intensity", 65.0f }, { "tone", 5.0f }, { "glue", 40.0f }, { "width", 110.0f },
            { "bass", 0.5f }, { "air", 1.0f }, { "warmth", 25.0f }, { "monobass", 110.0f }, { "release", 70.0f },
            { "target", 4.0f } } },
        { E::masteri, "Rock: Classic",
          { { "loudness", 4.0f }, { "intensity", 55.0f }, { "tone", -5.0f }, { "glue", 40.0f }, { "width", 100.0f },
            { "bass", 0.5f }, { "warmth", 40.0f }, { "monobass", 80.0f }, { "release", 120.0f }, { "target", 1.0f } } },
        { E::masteri, "Rock: Punk",
          { { "loudness", 7.5f }, { "intensity", 70.0f }, { "tone", 10.0f }, { "glue", 50.0f }, { "width", 100.0f },
            { "warmth", 35.0f }, { "monobass", 100.0f }, { "release", 45.0f }, { "target", 4.0f } } },
        { E::masteri, "Metal: Modern Heavy",
          { { "loudness", 8.0f }, { "intensity", 70.0f }, { "tone", 5.0f }, { "glue", 35.0f }, { "width", 115.0f },
            { "bass", 1.0f }, { "air", 0.5f }, { "warmth", 15.0f }, { "monobass", 140.0f }, { "release", 45.0f },
            { "target", 4.0f } } },
        { E::masteri, "Metal: Melodic and Symphonic",
          { { "loudness", 6.0f }, { "intensity", 60.0f }, { "tone", 5.0f }, { "glue", 30.0f }, { "width", 120.0f },
            { "bass", 0.5f }, { "air", 1.0f }, { "warmth", 10.0f }, { "monobass", 120.0f }, { "release", 80.0f },
            { "target", 4.0f } } },
        { E::masteri, "Metal: Doom and Stoner",
          { { "loudness", 5.5f }, { "intensity", 65.0f }, { "tone", -20.0f }, { "glue", 45.0f }, { "width", 110.0f },
            { "bass", 1.5f }, { "warmth", 55.0f }, { "monobass", 110.0f }, { "release", 150.0f }, { "target", 4.0f } } },
        // Maisteri: Acoustic, groove and other
        { E::masteri, "Acoustic: Folk and Songwriter",
          { { "loudness", 2.5f }, { "intensity", 45.0f }, { "tone", 5.0f }, { "glue", 20.0f }, { "width", 100.0f },
            { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 70.0f }, { "release", 180.0f }, { "target", 1.0f } } },
        { E::masteri, "Acoustic: Country",
          { { "loudness", 5.0f }, { "intensity", 55.0f }, { "tone", 10.0f }, { "glue", 30.0f }, { "width", 105.0f },
            { "bass", 0.5f }, { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 90.0f }, { "release", 100.0f },
            { "target", 1.0f } } },
        { E::masteri, "Acoustic: Jazz",
          { { "loudness", 1.5f }, { "intensity", 35.0f }, { "glue", 10.0f }, { "width", 100.0f }, { "air", 0.5f },
            { "warmth", 15.0f }, { "monobass", 40.0f }, { "release", 250.0f }, { "target", 2.0f } } },
        { E::masteri, "Acoustic: Classical",
          { { "loudness", 1.0f }, { "intensity", 25.0f }, { "glue", 0.0f }, { "width", 100.0f }, { "warmth", 0.0f },
            { "monobass", 20.0f }, { "release", 400.0f }, { "target", 2.0f } } },
        { E::masteri, "Groove: Funk and Disco",
          { { "loudness", 5.0f }, { "intensity", 60.0f }, { "tone", 5.0f }, { "glue", 40.0f }, { "width", 110.0f },
            { "bass", 1.0f }, { "air", 1.0f }, { "warmth", 30.0f }, { "monobass", 100.0f }, { "release", 80.0f },
            { "target", 1.0f } } },
        { E::masteri, "Groove: Reggae and Dub",
          { { "loudness", 4.5f }, { "intensity", 60.0f }, { "tone", -20.0f }, { "glue", 40.0f }, { "width", 110.0f },
            { "bass", 2.5f }, { "air", -0.5f }, { "warmth", 35.0f }, { "monobass", 120.0f }, { "release", 140.0f },
            { "target", 1.0f } } },
        { E::masteri, "Groove: Reggaeton",
          { { "loudness", 7.5f }, { "intensity", 65.0f }, { "tone", 5.0f }, { "glue", 35.0f }, { "width", 110.0f },
            { "bass", 1.5f }, { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 140.0f }, { "release", 55.0f },
            { "target", 4.0f } } },
        { E::masteri, "Groove: Afrobeats",
          { { "loudness", 6.0f }, { "intensity", 60.0f }, { "tone", 5.0f }, { "glue", 30.0f }, { "width", 115.0f },
            { "bass", 1.5f }, { "air", 1.0f }, { "warmth", 20.0f }, { "monobass", 120.0f }, { "release", 75.0f },
            { "target", 4.0f } } },
        { E::masteri, "Cinematic: Film and Game Score",
          { { "loudness", 2.0f }, { "intensity", 40.0f }, { "glue", 15.0f }, { "width", 120.0f }, { "bass", 1.0f },
            { "air", 0.5f }, { "warmth", 10.0f }, { "monobass", 60.0f }, { "release", 300.0f }, { "target", 2.0f } } },

        // PaineKompura (Compressor). Characters: 0 Clean, 1 Opto, 2 FET, 3 VCA, 4 Vari-Mu.
        // Vocals
        { E::presoori, "Vocal: Leveler", { { "character", 1.0f }, { "threshold", -24.0f }, { "ratio", 3.0f }, { "attack", 15.0f },
                                           { "release", 120.0f }, { "autorelease", 1.0f }, { "knee", 8.0f } } },
        { E::presoori, "Vocal: Upfront Pop",
          { { "character", 2.0f }, { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 6.0f }, { "release", 70.0f },
            { "knee", 4.0f }, { "saturation", 10.0f } } },
        { E::presoori, "Vocal: Rap, Locked In",
          { { "character", 2.0f }, { "threshold", -28.0f }, { "ratio", 6.0f }, { "attack", 3.0f }, { "release", 50.0f },
            { "knee", 3.0f }, { "saturation", 20.0f }, { "schp", 100.0f } } },
        { E::presoori, "Vocal: Gentle and Natural",
          { { "character", 1.0f }, { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 20.0f },
            { "release", 200.0f }, { "knee", 12.0f } } },
        { E::presoori, "Vocal: Catch the Peaks",
          { { "character", 2.0f }, { "threshold", -14.0f }, { "ratio", 8.0f }, { "attack", 1.0f }, { "release", 40.0f },
            { "knee", 2.0f } } },
        { E::presoori, "Vocal: Podcast and Voice-Over",
          { { "character", 1.0f }, { "threshold", -26.0f }, { "ratio", 3.5f }, { "attack", 10.0f },
            { "release", 180.0f }, { "knee", 10.0f }, { "autorelease", 1.0f }, { "schp", 90.0f } } },
        // Drums
        { E::presoori, "Drums: Bus Glue", { { "character", 3.0f }, { "threshold", -18.0f }, { "ratio", 2.0f }, { "attack", 30.0f }, { "release", 100.0f } } },
        { E::presoori, "Drums: Parallel Smash", { { "character", 2.0f }, { "threshold", -35.0f }, { "ratio", 12.0f }, { "attack", 1.0f },
                                                  { "release", 60.0f }, { "saturation", 30.0f }, { "mix", 35.0f } } },
        { E::presoori, "Drums: Kick, More Click",
          { { "character", 3.0f }, { "threshold", -20.0f }, { "ratio", 4.0f }, { "attack", 30.0f }, { "release", 70.0f },
            { "knee", 3.0f } } },
        { E::presoori, "Drums: Snare Crack",
          { { "character", 2.0f }, { "threshold", -22.0f }, { "ratio", 5.0f }, { "attack", 25.0f }, { "release", 80.0f },
            { "knee", 2.0f }, { "saturation", 15.0f } } },
        { E::presoori, "Drums: Snare, Fat Tail",
          { { "character", 2.0f }, { "threshold", -28.0f }, { "ratio", 6.0f }, { "attack", 2.0f }, { "release", 45.0f },
            { "saturation", 20.0f } } },
        { E::presoori, "Drums: Toms, Big Boom",
          { { "character", 3.0f }, { "threshold", -22.0f }, { "ratio", 4.0f }, { "attack", 25.0f }, { "release", 160.0f } } },
        { E::presoori, "Drums: Room Pump",
          { { "character", 2.0f }, { "threshold", -36.0f }, { "ratio", 15.0f }, { "attack", 0.5f },
            { "release", 110.0f }, { "knee", 0.0f }, { "saturation", 35.0f } } },
        { E::presoori, "Drums: Break, Crunchy",
          { { "character", 2.0f }, { "threshold", -26.0f }, { "ratio", 8.0f }, { "attack", 5.0f }, { "release", 35.0f },
            { "saturation", 50.0f } } },
        // Bass
        { E::presoori, "Bass: Even Notes", { { "character", 1.0f }, { "threshold", -22.0f }, { "ratio", 4.0f }, { "attack", 20.0f }, { "release", 150.0f } } },
        { E::presoori, "Bass: 808 Control",
          { { "character", 0.0f }, { "threshold", -18.0f }, { "ratio", 4.0f }, { "attack", 15.0f },
            { "release", 180.0f }, { "knee", 6.0f }, { "saturation", 20.0f } } },
        { E::presoori, "Bass: Synth, Solid Wall",
          { { "character", 3.0f }, { "threshold", -24.0f }, { "ratio", 6.0f }, { "attack", 5.0f }, { "release", 90.0f },
            { "knee", 3.0f }, { "rms", 60.0f } } },
        { E::presoori, "Bass: Electric, Driven",
          { { "character", 2.0f }, { "threshold", -24.0f }, { "ratio", 5.0f }, { "attack", 12.0f },
            { "release", 110.0f }, { "saturation", 45.0f } } },
        // Guitars and keys
        { E::presoori, "Guitar: Acoustic, Smooth Strum",
          { { "character", 1.0f }, { "threshold", -22.0f }, { "ratio", 3.0f }, { "attack", 15.0f }, { "release", 150.0f } } },
        { E::presoori, "Guitar: Clean Funk Snap",
          { { "character", 2.0f }, { "threshold", -26.0f }, { "ratio", 5.0f }, { "attack", 18.0f }, { "release", 60.0f },
            { "knee", 2.0f } } },
        { E::presoori, "Guitar: Long Sustain",
          { { "character", 1.0f }, { "threshold", -34.0f }, { "ratio", 8.0f }, { "attack", 8.0f }, { "release", 400.0f },
            { "saturation", 15.0f } } },
        { E::presoori, "Keys: Piano, Gentle",
          { { "character", 4.0f }, { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 20.0f }, { "release", 250.0f } } },
        { E::presoori, "Synth: Pluck Snap",
          { { "character", 3.0f }, { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 22.0f }, { "release", 50.0f },
            { "knee", 2.0f } } },
        // Electronic
        { E::presoori, "Electronic: Trance Drive",
          { { "character", 3.0f }, { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 12.0f },
            { "release", 110.0f }, { "knee", 4.0f }, { "schp", 110.0f }, { "saturation", 35.0f } } },
        { E::presoori, "Electronic: Trance Lead Lift",
          { { "character", 2.0f }, { "threshold", -26.0f }, { "ratio", 4.0f }, { "attack", 10.0f }, { "release", 90.0f },
            { "schp", 200.0f }, { "saturation", 20.0f }, { "mix", 70.0f } } },
        { E::presoori, "Electronic: House Groove",
          { { "character", 3.0f }, { "threshold", -20.0f }, { "ratio", 3.0f }, { "attack", 25.0f },
            { "release", 130.0f }, { "knee", 6.0f }, { "schp", 80.0f }, { "saturation", 10.0f } } },
        { E::presoori, "Electronic: French House Pump",
          { { "character", 3.0f }, { "threshold", -32.0f }, { "ratio", 8.0f }, { "attack", 8.0f }, { "release", 220.0f },
            { "knee", 2.0f }, { "saturation", 25.0f } } },
        { E::presoori, "Electronic: Techno Rumble",
          { { "character", 2.0f }, { "threshold", -28.0f }, { "ratio", 6.0f }, { "attack", 10.0f },
            { "release", 160.0f }, { "saturation", 50.0f } } },
        { E::presoori, "Electronic: Drum and Bass Snap",
          { { "character", 2.0f }, { "threshold", -22.0f }, { "ratio", 5.0f }, { "attack", 15.0f }, { "release", 35.0f },
            { "knee", 2.0f }, { "schp", 120.0f }, { "saturation", 20.0f } } },
        { E::presoori, "Electronic: Dubstep Weight",
          { { "character", 3.0f }, { "threshold", -24.0f }, { "ratio", 6.0f }, { "attack", 8.0f }, { "release", 60.0f },
            { "rms", 70.0f }, { "saturation", 40.0f } } },
        { E::presoori, "Electronic: Hardstyle Punch",
          { { "character", 2.0f }, { "threshold", -26.0f }, { "ratio", 10.0f }, { "attack", 8.0f }, { "release", 45.0f },
            { "knee", 0.0f }, { "saturation", 60.0f } } },
        { E::presoori, "Electronic: Synthwave Sheen",
          { { "character", 4.0f }, { "threshold", -22.0f }, { "ratio", 3.0f }, { "attack", 10.0f },
            { "release", 200.0f }, { "saturation", 30.0f } } },
        // Hip-hop
        { E::presoori, "Hip-Hop: Trap Bounce",
          { { "character", 2.0f }, { "threshold", -20.0f }, { "ratio", 4.0f }, { "attack", 20.0f }, { "release", 45.0f },
            { "schp", 120.0f }, { "saturation", 15.0f } } },
        { E::presoori, "Hip-Hop: Boom Bap Knock",
          { { "character", 3.0f }, { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 28.0f },
            { "release", 100.0f }, { "knee", 3.0f }, { "saturation", 40.0f } } },
        { E::presoori, "Hip-Hop: Lo-Fi Squash",
          { { "character", 4.0f }, { "threshold", -34.0f }, { "ratio", 6.0f }, { "attack", 5.0f }, { "release", 180.0f },
            { "saturation", 60.0f } } },
        { E::presoori, "Hip-Hop: Phonk Crush",
          { { "character", 2.0f }, { "threshold", -36.0f }, { "ratio", 14.0f }, { "attack", 1.0f }, { "release", 50.0f },
            { "knee", 0.0f }, { "saturation", 90.0f } } },
        // Band genres
        { E::presoori, "Rock: Drum Room Attitude",
          { { "character", 2.0f }, { "threshold", -30.0f }, { "ratio", 12.0f }, { "attack", 4.0f }, { "release", 70.0f },
            { "saturation", 40.0f }, { "mix", 50.0f } } },
        { E::presoori, "Rock: Wall of Guitars",
          { { "character", 3.0f }, { "threshold", -20.0f }, { "ratio", 2.5f }, { "attack", 25.0f },
            { "release", 120.0f }, { "knee", 8.0f }, { "link", 50.0f } } },
        { E::presoori, "Metal: Tight and Aggressive",
          { { "character", 2.0f }, { "threshold", -22.0f }, { "ratio", 6.0f }, { "attack", 14.0f }, { "release", 40.0f },
            { "knee", 2.0f }, { "schp", 90.0f }, { "saturation", 20.0f } } },
        { E::presoori, "Pop: Shiny and Tight",
          { { "character", 0.0f }, { "threshold", -18.0f }, { "ratio", 2.5f }, { "attack", 12.0f }, { "release", 80.0f },
            { "knee", 6.0f }, { "lookahead", 1.0f }, { "schp", 90.0f } } },
        { E::presoori, "Funk: Pocket",
          { { "character", 3.0f }, { "threshold", -22.0f }, { "ratio", 3.5f }, { "attack", 20.0f }, { "release", 90.0f },
            { "knee", 4.0f }, { "saturation", 15.0f } } },
        { E::presoori, "Jazz: Barely There",
          { { "character", 4.0f }, { "threshold", -18.0f }, { "ratio", 1.5f }, { "attack", 30.0f },
            { "release", 350.0f }, { "knee", 18.0f } } },
        // Mix bus and sidechain
        { E::presoori, "Mix Bus: Vari-Mu Warmth", { { "character", 4.0f }, { "threshold", -16.0f }, { "ratio", 1.8f }, { "attack", 25.0f },
                                                    { "release", 300.0f }, { "saturation", 15.0f } } },
        { E::presoori, "Mix Bus: Classic Glue",
          { { "character", 3.0f }, { "threshold", -16.0f }, { "ratio", 2.0f }, { "attack", 30.0f },
            { "release", 150.0f }, { "autorelease", 1.0f }, { "knee", 4.0f }, { "schp", 60.0f } } },
        { E::presoori, "Mix Bus: Transparent Control",
          { { "character", 0.0f }, { "threshold", -14.0f }, { "ratio", 1.5f }, { "attack", 40.0f },
            { "release", 200.0f }, { "autorelease", 1.0f }, { "knee", 12.0f }, { "rms", 80.0f } } },
        { E::presoori, "Mix Bus: Parallel Density",
          { { "character", 4.0f }, { "threshold", -32.0f }, { "ratio", 5.0f }, { "attack", 5.0f }, { "release", 150.0f },
            { "saturation", 20.0f }, { "mix", 30.0f } } },
        { E::presoori, "Sidechain: Ducking (needs key input)", { { "scsource", 1.0f }, { "threshold", -30.0f }, { "ratio", 8.0f }, { "attack", 1.0f },
                                                                 { "release", 150.0f }, { "automakeup", 0.0f } } },
        { E::presoori, "Sidechain: Trance Pump (needs key input)",
          { { "scsource", 1.0f }, { "threshold", -36.0f }, { "ratio", 14.0f }, { "attack", 0.5f }, { "release", 260.0f },
            { "knee", 0.0f }, { "automakeup", 0.0f } } },
        { E::presoori, "Sidechain: Tight Kick Gap (needs key input)",
          { { "scsource", 1.0f }, { "threshold", -30.0f }, { "ratio", 10.0f }, { "attack", 0.3f }, { "release", 70.0f },
            { "knee", 2.0f }, { "automakeup", 0.0f } } },
        { E::presoori, "Sidechain: Music Under Voice (needs key input)",
          { { "scsource", 1.0f }, { "threshold", -34.0f }, { "ratio", 3.0f }, { "attack", 25.0f }, { "release", 500.0f },
            { "knee", 10.0f }, { "automakeup", 0.0f } } },

        // Kaikuu (Delay). Notes: 6 = 1/8, 7 = 1/8D, 9 = 1/4, 12 = 1/2. Modes: 0 Digital, 1 Tape, 2 BBD.
        // Kaikuu: lead vocals
        { E::diilei, "Vocal: Slapback", { { "sync", 0.0f }, { "time", 110.0f }, { "feedback", 10.0f }, { "level", 35.0f }, { "tone", 5000.0f } } },
        { E::diilei, "Vocal: Dotted Eighth Throw", { { "note", 7.0f }, { "feedback", 35.0f }, { "level", 40.0f }, { "duck", 60.0f } } },
        { E::diilei, "Vocal: Quarter Note, Tucked In",
          { { "note", 9.0f }, { "feedback", 25.0f }, { "level", 28.0f }, { "tone", 4500.0f }, { "duck", 70.0f },
            { "lowcut", 250.0f } } },
        { E::diilei, "Vocal: Wide Doubler",
          { { "mode", 0.0f }, { "sync", 0.0f }, { "time", 24.0f }, { "feedback", 0.0f }, { "level", 45.0f },
            { "tone", 12000.0f }, { "mod", 60.0f }, { "spread", 45.0f }, { "lowcut", 150.0f }, { "drive", 0.0f } } },
        { E::diilei, "Vocal: Big Chorus, Half Note",
          { { "note", 12.0f }, { "feedback", 30.0f }, { "level", 32.0f }, { "tone", 5500.0f }, { "duck", 65.0f },
            { "lowcut", 300.0f }, { "spread", 5.0f } } },
        { E::diilei, "Vocal: Intimate Whisper",
          { { "mode", 1.0f }, { "sync", 0.0f }, { "time", 75.0f }, { "feedback", 8.0f }, { "level", 22.0f },
            { "tone", 3500.0f }, { "lowcut", 250.0f }, { "width", 60.0f } } },
        { E::diilei, "Vocal: Breathy Ping-Pong",
          { { "note", 6.0f }, { "pingpong", 1.0f }, { "feedback", 30.0f }, { "level", 25.0f }, { "tone", 9000.0f },
            { "duck", 55.0f }, { "lowcut", 500.0f }, { "mode", 0.0f } } },
        { E::diilei, "Vocal: Clear Between the Lines",
          { { "note", 9.0f }, { "feedback", 40.0f }, { "level", 45.0f }, { "tone", 6000.0f }, { "duck", 95.0f },
            { "lowcut", 250.0f } } },
        { E::diilei, "Vocal: Ballad, Long and Soft",
          { { "note", 12.0f }, { "feedback", 35.0f }, { "level", 25.0f }, { "tone", 3500.0f }, { "duck", 50.0f },
            { "lowcut", 250.0f }, { "mod", 25.0f } } },
        { E::diilei, "Vocal: Falsetto Shimmer",
          { { "note", 7.0f }, { "feedback", 45.0f }, { "level", 30.0f }, { "tone", 12000.0f }, { "duck", 50.0f },
            { "lowcut", 600.0f }, { "mode", 0.0f }, { "mod", 40.0f }, { "spread", 8.0f } } },
        // Kaikuu: rap, backing and special vocals
        { E::diilei, "Vocal: Rap, Tight Slap",
          { { "mode", 0.0f }, { "sync", 0.0f }, { "time", 90.0f }, { "feedback", 5.0f }, { "level", 25.0f },
            { "tone", 4000.0f }, { "lowcut", 300.0f }, { "width", 50.0f } } },
        { E::diilei, "Vocal: Rap Ad-Libs, Side to Side",
          { { "note", 6.0f }, { "pingpong", 1.0f }, { "feedback", 45.0f }, { "level", 45.0f }, { "tone", 4000.0f },
            { "lowcut", 400.0f }, { "duck", 30.0f } } },
        { E::diilei, "Vocal: Trap, Triplet Echo",
          { { "note", 5.0f }, { "feedback", 40.0f }, { "level", 30.0f }, { "tone", 5000.0f }, { "lowcut", 350.0f },
            { "duck", 60.0f }, { "mode", 0.0f } } },
        { E::diilei, "Vocal: Autotune Melodic Rap",
          { { "note", 7.0f }, { "pingpong", 1.0f }, { "feedback", 40.0f }, { "level", 35.0f }, { "tone", 6500.0f },
            { "lowcut", 350.0f }, { "duck", 65.0f }, { "mod", 20.0f } } },
        { E::diilei, "Vocal: Backing, Wide and Dark",
          { { "note", 6.0f }, { "feedback", 25.0f }, { "level", 35.0f }, { "tone", 2800.0f }, { "lowcut", 250.0f },
            { "spread", 12.0f }, { "mod", 30.0f } } },
        { E::diilei, "Vocal: Megaphone Throw",
          { { "note", 9.0f }, { "feedback", 55.0f }, { "level", 50.0f }, { "tone", 2200.0f }, { "lowcut", 900.0f },
            { "drive", 85.0f }, { "duck", 60.0f }, { "mode", 2.0f } } },
        { E::diilei, "Vocal: Spoken Word, Distant",
          { { "note", 10.0f }, { "feedback", 45.0f }, { "level", 28.0f }, { "tone", 2500.0f }, { "lowcut", 400.0f },
            { "duck", 80.0f } } },
        { E::diilei, "Vocal: Chopped Stutter",
          { { "mode", 0.0f }, { "note", 3.0f }, { "feedback", 60.0f }, { "level", 45.0f }, { "tone", 8000.0f },
            { "lowcut", 300.0f }, { "duck", 40.0f }, { "mod", 0.0f } } },
        // Kaikuu: electronic
        { E::diilei, "Electronic: Trance Lead",
          { { "note", 7.0f }, { "pingpong", 1.0f }, { "feedback", 50.0f }, { "level", 38.0f }, { "tone", 9000.0f },
            { "lowcut", 300.0f }, { "duck", 40.0f }, { "mode", 0.0f } } },
        { E::diilei, "Electronic: Trance Pluck Cascade",
          { { "note", 4.0f }, { "pingpong", 1.0f }, { "feedback", 60.0f }, { "level", 42.0f }, { "tone", 8000.0f },
            { "lowcut", 350.0f }, { "mode", 0.0f } } },
        { E::diilei, "Electronic: Uplifting Trance Vocal",
          { { "note", 9.0f }, { "feedback", 50.0f }, { "level", 35.0f }, { "tone", 7000.0f }, { "lowcut", 350.0f },
            { "duck", 75.0f }, { "spread", 4.0f } } },
        { E::diilei, "Electronic: House Vocal Chop",
          { { "note", 7.0f }, { "feedback", 35.0f }, { "level", 35.0f }, { "tone", 5500.0f }, { "lowcut", 300.0f },
            { "duck", 45.0f } } },
        { E::diilei, "Electronic: Deep House Chords",
          { { "note", 7.0f }, { "feedback", 55.0f }, { "level", 35.0f }, { "tone", 2500.0f }, { "lowcut", 250.0f },
            { "mod", 35.0f }, { "mode", 2.0f } } },
        { E::diilei, "Electronic: Techno Stab",
          { { "note", 4.0f }, { "feedback", 65.0f }, { "level", 45.0f }, { "tone", 3000.0f }, { "lowcut", 250.0f },
            { "drive", 60.0f } } },
        { E::diilei, "Electronic: Dub Techno Haze",
          { { "note", 7.0f }, { "feedback", 82.0f }, { "level", 45.0f }, { "tone", 1800.0f }, { "lowcut", 300.0f },
            { "drive", 45.0f }, { "mod", 45.0f }, { "mode", 2.0f } } },
        { E::diilei, "Electronic: Drum and Bass Vocal",
          { { "note", 9.0f }, { "pingpong", 1.0f }, { "feedback", 35.0f }, { "level", 32.0f }, { "tone", 5500.0f },
            { "lowcut", 400.0f }, { "duck", 80.0f } } },
        { E::diilei, "Electronic: Dubstep Fill",
          { { "note", 5.0f }, { "feedback", 55.0f }, { "level", 45.0f }, { "tone", 4500.0f }, { "lowcut", 350.0f },
            { "drive", 65.0f }, { "duck", 50.0f } } },
        { E::diilei, "Electronic: Future Bass Sparkle",
          { { "note", 3.0f }, { "pingpong", 1.0f }, { "feedback", 45.0f }, { "level", 30.0f }, { "tone", 13000.0f },
            { "lowcut", 600.0f }, { "mode", 0.0f }, { "mod", 35.0f } } },
        { E::diilei, "Electronic: Synthwave Nights",
          { { "note", 7.0f }, { "feedback", 45.0f }, { "level", 38.0f }, { "tone", 3800.0f }, { "lowcut", 200.0f },
            { "mod", 45.0f }, { "mode", 2.0f }, { "spread", 6.0f } } },
        // Kaikuu: hip-hop, pop and R&B
        { E::diilei, "Hip-Hop: Boom Bap Tape",
          { { "note", 9.0f }, { "feedback", 30.0f }, { "level", 30.0f }, { "tone", 2500.0f }, { "lowcut", 250.0f },
            { "drive", 55.0f }, { "mod", 30.0f } } },
        { E::diilei, "Hip-Hop: Lo-Fi Wobble",
          { { "note", 6.0f }, { "feedback", 40.0f }, { "level", 35.0f }, { "tone", 1800.0f }, { "lowcut", 300.0f },
            { "drive", 60.0f }, { "mod", 85.0f } } },
        { E::diilei, "Hip-Hop: Cloud Rap Float",
          { { "note", 10.0f }, { "pingpong", 1.0f }, { "feedback", 60.0f }, { "level", 38.0f }, { "tone", 4000.0f },
            { "lowcut", 350.0f }, { "duck", 55.0f }, { "mod", 50.0f } } },
        { E::diilei, "Pop: Radio Lead Vocal",
          { { "note", 6.0f }, { "feedback", 20.0f }, { "level", 24.0f }, { "tone", 5000.0f }, { "lowcut", 300.0f },
            { "duck", 70.0f }, { "mode", 0.0f } } },
        { E::diilei, "Pop: Hook Throw",
          { { "note", 9.0f }, { "pingpong", 1.0f }, { "feedback", 55.0f }, { "level", 45.0f }, { "tone", 7000.0f },
            { "lowcut", 350.0f }, { "duck", 85.0f } } },
        { E::diilei, "Pop: 80s Power Ballad",
          { { "note", 10.0f }, { "feedback", 35.0f }, { "level", 32.0f }, { "tone", 6000.0f }, { "lowcut", 250.0f },
            { "mode", 0.0f }, { "mod", 50.0f }, { "spread", 5.0f } } },
        { E::diilei, "R&B: Silky Lead",
          { { "note", 7.0f }, { "feedback", 30.0f }, { "level", 26.0f }, { "tone", 3800.0f }, { "lowcut", 250.0f },
            { "duck", 65.0f }, { "mod", 25.0f } } },
        // Kaikuu: band genres
        { E::diilei, "Rock: Vocal Slap and Grit",
          { { "sync", 0.0f }, { "time", 130.0f }, { "feedback", 18.0f }, { "level", 32.0f }, { "tone", 3500.0f },
            { "lowcut", 250.0f }, { "drive", 65.0f } } },
        { E::diilei, "Rock: Arena Guitar",
          { { "note", 7.0f }, { "feedback", 45.0f }, { "level", 40.0f }, { "tone", 5000.0f }, { "lowcut", 200.0f },
            { "mod", 25.0f }, { "spread", 4.0f } } },
        { E::diilei, "Rock: Rockabilly Slapback",
          { { "sync", 0.0f }, { "time", 140.0f }, { "feedback", 5.0f }, { "level", 50.0f }, { "tone", 4000.0f },
            { "drive", 45.0f }, { "width", 30.0f } } },
        { E::diilei, "Metal: Solo Soar",
          { { "note", 9.0f }, { "pingpong", 1.0f }, { "feedback", 40.0f }, { "level", 32.0f }, { "tone", 4500.0f },
            { "lowcut", 300.0f }, { "duck", 45.0f }, { "mode", 0.0f } } },
        { E::diilei, "Shoegaze: Blurred Wall",
          { { "note", 6.0f }, { "feedback", 75.0f }, { "level", 60.0f }, { "tone", 3000.0f }, { "lowcut", 250.0f },
            { "drive", 55.0f }, { "mod", 90.0f }, { "mode", 2.0f }, { "spread", 15.0f } } },
        { E::diilei, "Reggae: Classic Dub Throw",
          { { "note", 10.0f }, { "feedback", 75.0f }, { "level", 55.0f }, { "tone", 2200.0f }, { "lowcut", 450.0f },
            { "drive", 70.0f }, { "duck", 30.0f } } },
        { E::diilei, "Country: Telecaster Twang",
          { { "sync", 0.0f }, { "time", 105.0f }, { "feedback", 12.0f }, { "level", 38.0f }, { "tone", 6500.0f },
            { "lowcut", 200.0f }, { "drive", 25.0f } } },
        { E::diilei, "Guitar: Analog Ping-Pong", { { "mode", 2.0f }, { "note", 9.0f }, { "pingpong", 1.0f }, { "feedback", 45.0f },
                                                   { "level", 40.0f }, { "tone", 3500.0f }, { "mod", 30.0f } } },
        // Kaikuu: synths, ambience and effects
        { E::diilei, "Synth: Dub Space", { { "note", 9.0f }, { "feedback", 70.0f }, { "drive", 50.0f }, { "tone", 2500.0f },
                                           { "lowcut", 300.0f }, { "level", 45.0f } } },
        { E::diilei, "Synth: Arp, Stereo Bounce",
          { { "note", 4.0f }, { "pingpong", 1.0f }, { "feedback", 45.0f }, { "level", 38.0f }, { "tone", 8000.0f },
            { "lowcut", 250.0f }, { "mode", 0.0f } } },
        { E::diilei, "Ambient: Long Wash", { { "note", 12.0f }, { "feedback", 80.0f }, { "mod", 50.0f }, { "level", 40.0f }, { "spread", 20.0f } } },
        { E::diilei, "Ambient: Frozen Lake",
          { { "note", 10.0f }, { "pingpong", 1.0f }, { "feedback", 88.0f }, { "level", 45.0f }, { "tone", 5000.0f },
            { "lowcut", 400.0f }, { "mod", 60.0f }, { "spread", 10.0f } } },
        { E::diilei, "FX: Robot Comb",
          { { "mode", 0.0f }, { "sync", 0.0f }, { "time", 8.0f }, { "feedback", 85.0f }, { "level", 55.0f },
            { "tone", 9000.0f }, { "lowcut", 60.0f }, { "mod", 0.0f }, { "drive", 10.0f } } },
        { E::diilei, "FX: Runaway Echo",
          { { "note", 6.0f }, { "feedback", 102.0f }, { "level", 35.0f }, { "tone", 3000.0f }, { "lowcut", 350.0f },
            { "drive", 75.0f }, { "mod", 40.0f } } },
        { E::diilei, "Send: Vocal Delay, Echo Only",
          { { "killdry", 1.0f }, { "note", 9.0f }, { "feedback", 35.0f }, { "level", 100.0f }, { "tone", 5000.0f },
            { "lowcut", 300.0f } } },

        // Kaivo (Reverb). Spaces: 0 Room, 1 Hall, 2 Plate, 3 Chamber, 4 Arena.
        // Early/Late: 0 = all early reflections, 100 = mostly tail.
        // Kaivo: vocals
        { E::riiverbi, "Vocal: Plate", { { "mode", 2.0f }, { "size", 50.0f }, { "decay", 1.8f }, { "predelay", 30.0f },
                                         { "damping", 8000.0f }, { "level", 25.0f }, { "lowcut", 200.0f } } },
        { E::riiverbi, "Vocal: Pop Plate, Out of the Way",
          { { "mode", 2.0f }, { "size", 45.0f }, { "decay", 1.6f }, { "predelay", 45.0f }, { "damping", 9000.0f },
            { "level", 24.0f }, { "lowcut", 300.0f }, { "duck", 45.0f } } },
        { E::riiverbi, "Vocal: Intimate Room",
          { { "mode", 0.0f }, { "size", 25.0f }, { "decay", 0.5f }, { "predelay", 8.0f }, { "damping", 6000.0f },
            { "level", 18.0f }, { "lowcut", 200.0f } } },
        { E::riiverbi, "Vocal: Ballad Hall",
          { { "mode", 1.0f }, { "size", 70.0f }, { "decay", 3.2f }, { "predelay", 60.0f }, { "damping", 6000.0f },
            { "level", 26.0f }, { "lowcut", 250.0f }, { "duck", 30.0f } } },
        { E::riiverbi, "Vocal: Rap, Barely There",
          { { "mode", 0.0f }, { "size", 15.0f }, { "decay", 0.35f }, { "predelay", 5.0f }, { "damping", 4500.0f },
            { "level", 15.0f }, { "lowcut", 300.0f }, { "width", 70.0f } } },
        { E::riiverbi, "Vocal: Backing Choir",
          { { "mode", 1.0f }, { "size", 60.0f }, { "decay", 2.6f }, { "predelay", 20.0f }, { "damping", 5000.0f },
            { "level", 38.0f }, { "lowcut", 300.0f }, { "early", 70.0f }, { "width", 130.0f } } },
        { E::riiverbi, "Vocal: Dark Chamber",
          { { "mode", 3.0f }, { "size", 50.0f }, { "decay", 1.9f }, { "predelay", 35.0f }, { "damping", 3000.0f },
            { "level", 28.0f }, { "lowcut", 200.0f } } },
        // Kaivo: drums and percussion
        { E::riiverbi, "Drums: Tight Room", { { "mode", 0.0f }, { "size", 30.0f }, { "decay", 0.7f }, { "predelay", 5.0f },
                                              { "level", 20.0f }, { "early", 65.0f } } },
        { E::riiverbi, "Drums: Snare Plate",
          { { "mode", 2.0f }, { "size", 35.0f }, { "decay", 1.1f }, { "predelay", 12.0f }, { "damping", 9000.0f },
            { "level", 28.0f }, { "lowcut", 300.0f } } },
        { E::riiverbi, "Drums: 80s Big Snare",
          { { "mode", 4.0f }, { "size", 40.0f }, { "decay", 1.3f }, { "predelay", 0.0f }, { "damping", 9000.0f },
            { "level", 45.0f }, { "lowcut", 250.0f }, { "early", 30.0f }, { "diffusion", 90.0f } } },
        { E::riiverbi, "Drums: Live Kit Room",
          { { "mode", 0.0f }, { "size", 70.0f }, { "decay", 1.0f }, { "predelay", 4.0f }, { "damping", 8000.0f },
            { "level", 26.0f }, { "lowcut", 120.0f }, { "early", 25.0f } } },
        { E::riiverbi, "Drums: Toms, Thunder",
          { { "mode", 4.0f }, { "size", 60.0f }, { "decay", 2.2f }, { "predelay", 15.0f }, { "damping", 4500.0f },
            { "level", 30.0f }, { "lowcut", 90.0f }, { "bassmult", 1.4f } } },
        { E::riiverbi, "Drums: Claps, Bright Splash",
          { { "mode", 2.0f }, { "size", 30.0f }, { "decay", 0.9f }, { "predelay", 10.0f }, { "damping", 14000.0f },
            { "level", 32.0f }, { "lowcut", 500.0f }, { "width", 130.0f } } },
        { E::riiverbi, "Drums: Percussion, Wooden Room",
          { { "mode", 0.0f }, { "size", 45.0f }, { "decay", 0.6f }, { "predelay", 6.0f }, { "damping", 4500.0f },
            { "level", 24.0f }, { "lowcut", 200.0f }, { "early", 20.0f } } },
        // Kaivo: guitars, keys and bass
        { E::riiverbi, "Guitar: Acoustic, Natural Room",
          { { "mode", 0.0f }, { "size", 50.0f }, { "decay", 0.9f }, { "predelay", 10.0f }, { "damping", 7000.0f },
            { "level", 20.0f }, { "lowcut", 200.0f }, { "early", 30.0f } } },
        { E::riiverbi, "Guitar: Clean Electric, Plate Glow",
          { { "mode", 2.0f }, { "size", 55.0f }, { "decay", 2.0f }, { "predelay", 20.0f }, { "damping", 7000.0f },
            { "level", 28.0f }, { "lowcut", 200.0f }, { "moddepth", 45.0f } } },
        { E::riiverbi, "Guitar: Surf Splash",
          { { "mode", 2.0f }, { "size", 20.0f }, { "decay", 2.4f }, { "predelay", 0.0f }, { "damping", 5500.0f },
            { "level", 42.0f }, { "lowcut", 350.0f }, { "diffusion", 35.0f }, { "moddepth", 10.0f } } },
        { E::riiverbi, "Guitar: Solo in the Arena",
          { { "mode", 4.0f }, { "size", 70.0f }, { "decay", 3.0f }, { "predelay", 70.0f }, { "damping", 5500.0f },
            { "level", 26.0f }, { "lowcut", 250.0f }, { "duck", 35.0f } } },
        { E::riiverbi, "Keys: Grand Piano Hall",
          { { "mode", 1.0f }, { "size", 65.0f }, { "decay", 2.4f }, { "predelay", 25.0f }, { "damping", 7500.0f },
            { "level", 22.0f }, { "lowcut", 150.0f } } },
        { E::riiverbi, "Keys: Felt Piano, Close and Soft",
          { { "mode", 3.0f }, { "size", 35.0f }, { "decay", 1.6f }, { "predelay", 12.0f }, { "damping", 3000.0f },
            { "level", 28.0f }, { "lowcut", 180.0f } } },
        { E::riiverbi, "Keys: Electric Piano, Lush",
          { { "mode", 2.0f }, { "size", 60.0f }, { "decay", 2.2f }, { "predelay", 15.0f }, { "damping", 6000.0f },
            { "level", 28.0f }, { "lowcut", 250.0f }, { "moddepth", 65.0f }, { "width", 125.0f } } },
        { E::riiverbi, "Keys: Church Organ",
          { { "mode", 1.0f }, { "size", 100.0f }, { "decay", 6.0f }, { "predelay", 40.0f }, { "damping", 5000.0f },
            { "level", 30.0f }, { "lowcut", 100.0f }, { "bassmult", 1.3f } } },
        { E::riiverbi, "Bass: Touch of Air",
          { { "mode", 0.0f }, { "size", 25.0f }, { "decay", 0.5f }, { "predelay", 5.0f }, { "damping", 5000.0f },
            { "level", 14.0f }, { "lowcut", 450.0f }, { "width", 80.0f } } },
        // Kaivo: strings, winds and synths
        { E::riiverbi, "Strings: Big Hall", { { "mode", 1.0f }, { "size", 75.0f }, { "decay", 3.5f }, { "predelay", 40.0f }, { "level", 30.0f } } },
        { E::riiverbi, "Strings: Solo Violin",
          { { "mode", 1.0f }, { "size", 55.0f }, { "decay", 2.2f }, { "predelay", 30.0f }, { "damping", 5500.0f },
            { "level", 26.0f }, { "lowcut", 250.0f } } },
        { E::riiverbi, "Strings: Chamber Quartet",
          { { "mode", 3.0f }, { "size", 60.0f }, { "decay", 1.7f }, { "predelay", 18.0f }, { "damping", 6500.0f },
            { "level", 26.0f }, { "lowcut", 120.0f }, { "early", 25.0f } } },
        { E::riiverbi, "Brass: Stage Section",
          { { "mode", 1.0f }, { "size", 50.0f }, { "decay", 1.8f }, { "predelay", 25.0f }, { "damping", 5500.0f },
            { "level", 24.0f }, { "lowcut", 200.0f }, { "early", 25.0f } } },
        { E::riiverbi, "Saxophone: Late Night",
          { { "mode", 3.0f }, { "size", 55.0f }, { "decay", 2.3f }, { "predelay", 40.0f }, { "damping", 3500.0f },
            { "level", 30.0f }, { "lowcut", 250.0f } } },
        { E::riiverbi, "Flute: Forest Clearing",
          { { "mode", 1.0f }, { "size", 80.0f }, { "decay", 3.6f }, { "predelay", 45.0f }, { "damping", 4500.0f },
            { "level", 32.0f }, { "lowcut", 400.0f }, { "moddepth", 40.0f } } },
        { E::riiverbi, "Kantele: Frozen Morning",
          { { "mode", 1.0f }, { "size", 75.0f }, { "decay", 4.2f }, { "predelay", 20.0f }, { "damping", 11000.0f },
            { "level", 32.0f }, { "lowcut", 250.0f }, { "moddepth", 35.0f }, { "width", 120.0f } } },
        { E::riiverbi, "Synth: Lead, Wide Trail",
          { { "mode", 1.0f }, { "size", 60.0f }, { "decay", 2.6f }, { "predelay", 40.0f }, { "damping", 9000.0f },
            { "level", 26.0f }, { "lowcut", 350.0f }, { "duck", 45.0f }, { "width", 130.0f } } },
        { E::riiverbi, "Synth: Pad, Endless",
          { { "mode", 1.0f }, { "size", 90.0f }, { "decay", 8.0f }, { "predelay", 0.0f }, { "damping", 6000.0f },
            { "level", 35.0f }, { "lowcut", 250.0f }, { "early", 85.0f }, { "moddepth", 70.0f }, { "width", 140.0f } } },
        { E::riiverbi, "Synth: Pluck Sparkle",
          { { "mode", 2.0f }, { "size", 50.0f }, { "decay", 1.8f }, { "predelay", 15.0f }, { "damping", 14000.0f },
            { "level", 30.0f }, { "lowcut", 450.0f }, { "width", 125.0f } } },
        // Kaivo: electronic genres
        { E::riiverbi, "Electronic: Trance Breakdown",
          { { "mode", 1.0f }, { "size", 85.0f }, { "decay", 5.5f }, { "predelay", 35.0f }, { "damping", 10000.0f },
            { "level", 34.0f }, { "lowcut", 350.0f }, { "early", 75.0f }, { "width", 130.0f }, { "duck", 35.0f } } },
        { E::riiverbi, "Electronic: Trance Lead Space",
          { { "mode", 1.0f }, { "size", 65.0f }, { "decay", 3.0f }, { "predelay", 45.0f }, { "damping", 9000.0f },
            { "level", 26.0f }, { "lowcut", 400.0f }, { "duck", 55.0f }, { "width", 125.0f } } },
        { E::riiverbi, "Electronic: House Clap Room",
          { { "mode", 0.0f }, { "size", 55.0f }, { "decay", 0.8f }, { "predelay", 8.0f }, { "damping", 8500.0f },
            { "level", 28.0f }, { "lowcut", 400.0f } } },
        { E::riiverbi, "Electronic: Deep House Chords",
          { { "mode", 3.0f }, { "size", 60.0f }, { "decay", 2.0f }, { "predelay", 15.0f }, { "damping", 3500.0f },
            { "level", 30.0f }, { "lowcut", 300.0f }, { "moddepth", 45.0f } } },
        { E::riiverbi, "Electronic: Techno Warehouse",
          { { "mode", 4.0f }, { "size", 75.0f }, { "decay", 3.4f }, { "predelay", 20.0f }, { "damping", 3000.0f },
            { "level", 32.0f }, { "lowcut", 200.0f }, { "early", 25.0f }, { "bassmult", 0.8f } } },
        { E::riiverbi, "Electronic: Drum and Bass Air",
          { { "mode", 2.0f }, { "size", 35.0f }, { "decay", 1.2f }, { "predelay", 20.0f }, { "damping", 11000.0f },
            { "level", 22.0f }, { "lowcut", 500.0f }, { "duck", 50.0f } } },
        { E::riiverbi, "Electronic: Dubstep Impact",
          { { "mode", 4.0f }, { "size", 80.0f }, { "decay", 2.8f }, { "predelay", 10.0f }, { "damping", 6000.0f },
            { "level", 34.0f }, { "lowcut", 300.0f }, { "duck", 40.0f } } },
        { E::riiverbi, "Electronic: Ambient Drift",
          { { "mode", 1.0f }, { "size", 100.0f }, { "decay", 12.0f }, { "predelay", 60.0f }, { "damping", 4500.0f },
            { "level", 38.0f }, { "lowcut", 300.0f }, { "early", 90.0f }, { "moddepth", 80.0f }, { "width", 150.0f } } },
        { E::riiverbi, "Electronic: Synthwave Plate",
          { { "mode", 2.0f }, { "size", 65.0f }, { "decay", 2.6f }, { "predelay", 10.0f }, { "damping", 8000.0f },
            { "level", 34.0f }, { "lowcut", 250.0f }, { "moddepth", 55.0f } } },
        // Kaivo: other genres
        { E::riiverbi, "Hip-Hop: Trap Vocal Space",
          { { "mode", 2.0f }, { "size", 55.0f }, { "decay", 2.0f }, { "predelay", 50.0f }, { "damping", 6500.0f },
            { "level", 22.0f }, { "lowcut", 400.0f }, { "duck", 60.0f } } },
        { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom",
          { { "mode", 0.0f }, { "size", 35.0f }, { "decay", 0.7f }, { "predelay", 0.0f }, { "damping", 2200.0f },
            { "level", 30.0f }, { "lowcut", 250.0f }, { "highcut", 5000.0f }, { "moddepth", 60.0f } } },
        { E::riiverbi, "R&B: Velvet Plate",
          { { "mode", 2.0f }, { "size", 60.0f }, { "decay", 2.2f }, { "predelay", 40.0f }, { "damping", 5000.0f },
            { "level", 26.0f }, { "lowcut", 300.0f }, { "duck", 40.0f } } },
        { E::riiverbi, "Rock: Garage",
          { { "mode", 0.0f }, { "size", 60.0f }, { "decay", 0.7f }, { "predelay", 0.0f }, { "damping", 5000.0f },
            { "level", 28.0f }, { "lowcut", 150.0f }, { "early", 10.0f }, { "diffusion", 40.0f } } },
        { E::riiverbi, "Rock: Stadium",
          { { "mode", 4.0f }, { "size", 85.0f }, { "decay", 3.5f }, { "predelay", 50.0f }, { "damping", 6000.0f },
            { "level", 26.0f }, { "lowcut", 200.0f } } },
        { E::riiverbi, "Metal: Tight and Huge",
          { { "mode", 4.0f }, { "size", 35.0f }, { "decay", 1.4f }, { "predelay", 25.0f }, { "damping", 7000.0f },
            { "level", 20.0f }, { "lowcut", 350.0f }, { "bassmult", 0.7f } } },
        { E::riiverbi, "Shoegaze: Wash",
          { { "mode", 1.0f }, { "size", 90.0f }, { "decay", 6.0f }, { "predelay", 0.0f }, { "damping", 4000.0f },
            { "level", 50.0f }, { "lowcut", 250.0f }, { "early", 85.0f }, { "moddepth", 85.0f }, { "width", 140.0f } } },
        { E::riiverbi, "Jazz: Small Club",
          { { "mode", 0.0f }, { "size", 55.0f }, { "decay", 0.8f }, { "predelay", 10.0f }, { "damping", 4500.0f },
            { "level", 20.0f }, { "lowcut", 120.0f }, { "early", 30.0f } } },
        { E::riiverbi, "Classical: Concert Hall",
          { { "mode", 1.0f }, { "size", 80.0f }, { "decay", 2.4f }, { "predelay", 28.0f }, { "damping", 6500.0f },
            { "level", 26.0f }, { "lowcut", 60.0f }, { "early", 35.0f }, { "moddepth", 10.0f } } },
        { E::riiverbi, "Reggae: Dub Chamber",
          { { "mode", 3.0f }, { "size", 70.0f }, { "decay", 2.8f }, { "predelay", 30.0f }, { "damping", 2800.0f },
            { "level", 40.0f }, { "lowcut", 400.0f } } },
        { E::riiverbi, "Folk: Wooden Cabin",
          { { "mode", 0.0f }, { "size", 40.0f }, { "decay", 0.6f }, { "predelay", 6.0f }, { "damping", 4000.0f },
            { "level", 22.0f }, { "lowcut", 150.0f }, { "early", 25.0f } } },
        { E::riiverbi, "Cinematic: Vast Landscape",
          { { "mode", 4.0f }, { "size", 100.0f }, { "decay", 9.0f }, { "predelay", 80.0f }, { "damping", 5000.0f },
            { "level", 34.0f }, { "lowcut", 120.0f }, { "early", 70.0f }, { "moddepth", 40.0f }, { "width", 140.0f } } },
        // Kaivo: spaces and sends
        { E::riiverbi, "Arena: Goal Horn", { { "mode", 4.0f }, { "size", 90.0f }, { "decay", 6.0f }, { "predelay", 60.0f }, { "level", 35.0f } } },
        { E::riiverbi, "Chamber: Warm", { { "mode", 3.0f }, { "size", 45.0f }, { "decay", 1.4f }, { "damping", 5000.0f }, { "level", 25.0f } } },
        { E::riiverbi, "Space: Deep Well",
          { { "mode", 3.0f }, { "size", 85.0f }, { "decay", 5.0f }, { "predelay", 25.0f }, { "damping", 2500.0f },
            { "level", 45.0f }, { "lowcut", 60.0f }, { "bassmult", 1.6f }, { "diffusion", 45.0f }, { "width", 60.0f } } },
        { E::riiverbi, "Space: Cathedral",
          { { "mode", 1.0f }, { "size", 100.0f }, { "decay", 7.5f }, { "predelay", 70.0f }, { "damping", 5000.0f },
            { "level", 32.0f }, { "lowcut", 120.0f }, { "bassmult", 1.3f } } },
        { E::riiverbi, "Send: Vocal Plate, Reverb Only",
          { { "killdry", 1.0f }, { "mode", 2.0f }, { "size", 50.0f }, { "decay", 1.8f }, { "predelay", 35.0f },
            { "damping", 8000.0f }, { "level", 100.0f }, { "lowcut", 250.0f } } },

        // Fläinsäri (Retro Flanger). Styles: 0 Jet, 1 Tape, 2 Studio 70s, 3 Through-Zero.
        { E::flainsari, "Classic Jet", { { "style", 0.0f }, { "rate", 0.15f }, { "depth", 80.0f }, { "feedback", 70.0f }, { "manual", 2.0f } } },
        { E::flainsari, "Tape: Through-Zero", { { "style", 3.0f }, { "rate", 0.1f }, { "depth", 90.0f }, { "feedback", 30.0f } } },
        { E::flainsari, "Studio 70s: Wide Shimmer", { { "style", 2.0f }, { "rate", 0.6f }, { "depth", 30.0f }, { "feedback", 10.0f },
                                                      { "manual", 5.0f }, { "stereo", 180.0f } } },
        { E::flainsari, "Drums: Synced Swoosh", { { "sync", 1.0f }, { "note", 14.0f }, { "depth", 75.0f }, { "feedback", 60.0f } } },

        // Feisseri (Phaser). Stages: 0 = 2, 1 = 4, 2 = 6, 3 = 8, 4 = 12, 5 = 16, 6 = 24. Styles: 0 Vintage, 1 Modern, 2 Endless.
        { E::feisseri, "Vintage 4-Stage", { { "stages", 1.0f }, { "style", 0.0f }, { "rate", 0.4f }, { "feedback", 40.0f } } },
        { E::feisseri, "Keys: Slow Swirl", { { "stages", 3.0f }, { "rate", 0.15f }, { "depth", 80.0f }, { "feedback", 55.0f }, { "centre", 1000.0f } } },
        { E::feisseri, "Endless Rise", { { "style", 2.0f }, { "stages", 4.0f }, { "rate", 0.1f }, { "depth", 100.0f }, { "feedback", 30.0f } } },
        { E::feisseri, "Guitar: Synced Quarter", { { "sync", 1.0f }, { "note", 9.0f }, { "stages", 2.0f }, { "feedback", 50.0f } } },

        // Dissari (Distortion). Characters: 0 Warm Tube, 1 Tape, 2 Crunch, 3 Fuzz, 4 Rectify, 5 Fold.
        { E::dissari, "Vocal: Warm Tube Edge", { { "character", 0.0f }, { "drive", 8.0f }, { "tone", 10.0f }, { "mix", 60.0f } } },
        { E::dissari, "Bass: Grit", { { "character", 2.0f }, { "drive", 18.0f }, { "prehp", 30.0f }, { "postlp", 6000.0f }, { "mix", 50.0f } } },
        { E::dissari, "Drums: Tape Crush", { { "character", 1.0f }, { "drive", 20.0f }, { "tone", -10.0f }, { "dynamics", 30.0f } } },
        { E::dissari, "Synth: Fuzz Wall", { { "character", 3.0f }, { "drive", 30.0f }, { "tone", 20.0f }, { "postlp", 9000.0f } } },
        { E::dissari, "Lo-fi: Wavefolder", { { "character", 5.0f }, { "drive", 24.0f }, { "bias", 20.0f } } },

        // Bittikrässäri (Bitcrusher). Quantizers: 0 Linear, 1 Mu-law, 2 Console.
        { E::bittikrassari, "Retro Console 8-bit", { { "bits", 8.0f }, { "rate", 16000.0f }, { "quantizer", 2.0f } } },
        { E::bittikrassari, "Phone Line", { { "bits", 8.0f }, { "rate", 8000.0f }, { "quantizer", 1.0f }, { "smooth", 1.0f }, { "noise", 10.0f } } },
        { E::bittikrassari, "Gentle Grit (12-bit)", { { "bits", 12.0f }, { "rate", 26040.0f }, { "antialias", 1.0f }, { "smooth", 1.0f } } },
        { E::bittikrassari, "Broken VHS", { { "bits", 10.0f }, { "wobble", 40.0f }, { "wobblerate", 0.7f }, { "noise", 20.0f }, { "jitter", 30.0f } } },

        // Nakkimuki (Fattener). Sources: 0 Drums, 1 Bass, 2 Vocal, 3 Synth, 4 Mix Bus.
        { E::nakkimuki, "Drums: Thick Kit", { { "source", 0.0f }, { "fat", 50.0f }, { "grease", 30.0f } } },
        { E::nakkimuki, "Bass: Sausage Fat", { { "source", 1.0f }, { "fat", 60.0f }, { "grease", 25.0f }, { "sub", 140.0f } } },
        { E::nakkimuki, "Vocal: Upfront", { { "source", 2.0f }, { "fat", 35.0f }, { "grease", 20.0f }, { "high", 120.0f } } },
        { E::nakkimuki, "Synth: Wide and Heavy", { { "source", 3.0f }, { "fat", 45.0f }, { "grease", 35.0f } } },
        { E::nakkimuki, "Mix Bus: Little Extra", { { "source", 4.0f }, { "fat", 20.0f }, { "grease", 10.0f }, { "squash", 60.0f } } },

        // Limitteri (Hard Limiter). Styles: 0 Transparent, 1 Punchy, 2 Loud, 3 Safe. Dither: 0 Off, 1 16-bit, 2 24-bit.
        { E::limitteri, "Streaming: Safe -1 dBTP", { { "gain", 4.0f }, { "ceiling", -1.0f }, { "style", 0.0f }, { "target", 1.0f } } },
        { E::limitteri, "Loud and Punchy", { { "gain", 8.0f }, { "ceiling", -0.8f }, { "style", 1.0f }, { "release", 50.0f }, { "target", 5.0f } } },
        { E::limitteri, "CD Master (16-bit Dither)", { { "gain", 6.0f }, { "ceiling", -0.3f }, { "style", 2.0f }, { "target", 4.0f }, { "dither", 1.0f } } },
        { E::limitteri, "Podcast: Broadcast Safe", { { "gain", 5.0f }, { "ceiling", -2.0f }, { "style", 3.0f }, { "target", 3.0f } } },

        // Diiässäri (De-Esser). Modes: 0 Split-band, 1 Wideband. Detection: 0 Relative, 1 Absolute.
        { E::diiassari, "Vocal: Bright Voice", { { "freq", 7500.0f }, { "threshold", -16.0f }, { "range", 8.0f } } },
        { E::diiassari, "Vocal: Deep Voice", { { "freq", 5500.0f }, { "threshold", -16.0f }, { "range", 8.0f } } },
        { E::diiassari, "Cymbal Tamer", { { "freq", 9000.0f }, { "threshold", -20.0f }, { "range", 6.0f }, { "tracking", 0.0f }, { "detection", 1.0f } } },
        { E::diiassari, "Gentle Wideband", { { "mode", 1.0f }, { "freq", 6500.0f }, { "threshold", -12.0f }, { "range", 4.0f } } },
    };
    return presets;
}

//==============================================================================
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, UndoHistory& u)
    : state (s),
      undo (u),
      userRoot (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AfAX").getChildFile ("Presets"))
{
}

juce::File PresetManager::getUserFolder (EffectId id) const
{
    return userRoot.getChildFile (keyOf (id));
}

juce::String PresetManager::getCurrentName() const
{
    const juce::ScopedLock sl (nameLock);
    return currentName;
}

void PresetManager::setCurrentName (const juce::String& n)
{
    const juce::ScopedLock sl (nameLock);
    currentName = n;
}

std::vector<PresetManager::Entry> PresetManager::getEntries (EffectId id) const
{
    std::vector<Entry> entries;
    entries.push_back ({ defaultName, Entry::Kind::init, -1, {} });

    const auto& factory = getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
        if (factory[(size_t) i].effect == id)
            entries.push_back ({ juce::String::fromUTF8 (factory[(size_t) i].name), Entry::Kind::factory, i, {} });

    auto files = getUserFolder (id).findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    for (const auto& f : files)
    {
        juce::String name = f.getFileNameWithoutExtension();
        if (auto xml = juce::XmlDocument::parse (f))
            name = xml->getStringAttribute ("name", name);
        entries.push_back ({ name, Entry::Kind::user, -1, f });
    }
    return entries;
}

bool PresetManager::load (const Entry& e)
{
    auto* effectParam = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::effect));
    EffectId id = static_cast<EffectId> (effectParam->getIndex());
    Values values;

    if (e.kind == Entry::Kind::factory)
    {
        const auto& preset = getFactoryPresets()[(size_t) e.factoryIndex];
        id = preset.effect;
        const auto prefix = keyOf (id) + ".";
        for (const auto& [name, value] : preset.values)
        {
            const juce::String n (name);
            values.push_back ({ n == ParamIDs::mix ? n : prefix + n, value });
        }
    }
    else if (e.kind == Entry::Kind::user)
    {
        auto xml = juce::XmlDocument::parse (e.file);
        if (xml == nullptr || ! xml->hasTagName ("AfaxPreset"))
            return false;
        const auto key = xml->getStringAttribute ("effect");
        bool found = false;
        for (const auto& info : getAllEffects())
            if (keyOf (info.id) == key)
            {
                id = info.id;
                found = true;
            }
        if (! found)
            return false;
        for (auto* p : xml->getChildWithTagNameIterator ("Param"))
            values.push_back ({ p->getStringAttribute ("id"), (float) p->getDoubleAttribute ("value") });
    }

    apply (id, values, e.name);
    return true;
}

void PresetManager::apply (EffectId id, const Values& values, const juce::String& name)
{
    const UndoHistory::ScopedGroup group (undo, "Preset: " + name);
    auto set = [] (juce::AudioProcessorParameter& p, float normalised)
    {
        if (std::abs (p.getValue() - normalised) > 1.0e-7f)
            UndoHistory::setAsGesture (p, normalised);
    };

    auto* effectParam = state.getParameter (ParamIDs::effect);
    set (*effectParam, effectParam->convertTo0to1 ((float) id));

    const auto prefix = keyOf (id) + ".";
    auto plainFor = [&values] (const juce::String& pid, juce::RangedAudioParameter& p)
    {
        for (const auto& [vid, v] : values)
            if (vid == pid)
                return p.convertTo0to1 (v);
        return p.getDefaultValue();
    };

    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID().startsWith (prefix))
                set (*ranged, plainFor (ranged->getParameterID(), *ranged));

    if (auto* mix = state.getParameter (ParamIDs::mix))
        set (*mix, plainFor (ParamIDs::mix, *mix));

    setCurrentName (name);
}

bool PresetManager::saveUser (EffectId id, const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty())
        return false;

    juce::XmlElement xml ("AfaxPreset");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("effect", keyOf (id));
    xml.setAttribute ("name", name);

    const auto prefix = keyOf (id) + ".";
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID().startsWith (prefix) || ranged->getParameterID() == ParamIDs::mix)
            {
                auto* e = xml.createNewChildElement ("Param");
                e->setAttribute ("id", ranged->getParameterID());
                e->setAttribute ("value", ranged->convertFrom0to1 (ranged->getValue()));
            }

    const auto folder = getUserFolder (id);
    if (! folder.createDirectory().wasOk())
        return false;
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name) + fileExtension);
    if (! xml.writeTo (file))
        return false;
    setCurrentName (name);
    return true;
}

} // namespace afax
